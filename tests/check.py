"""Run from the merged folder using the archived reference traces in lab/legacy."""
from pathlib import Path
from PIL import Image
import numpy as np
import sys

root=Path(__file__).resolve().parents[1]
lab=root/'lab'
def read(d):
    return (d/'run.log').read_text(errors='ignore').splitlines()
def track(d,keys):
    return [s for s in read(d) if s.startswith(keys)]
def diff(a,b):
    x,y=(np.asarray(Image.open(p).convert('RGB')) for p in (a,b))
    return np.count_nonzero((x!=y).any(axis=-1))
for mode in ['normal','far','mirror','right']:
    new=lab/'genjuro'/('live_'+mode)
    old=root/'lab/legacy/Ukyo-MidFade/lab/genjuro'/('G4_'+mode)
    keys=('[fx]','[trail]','[watch]')
    events=track(new,keys)
    assert events and events==track(old,keys),mode
    ids={int(l.split()[2],16) for l in events if l.startswith('[fx]') and int(l.split()[1])>=2720}
    assert set(range(0x07B6DA,0x07B74B,7))<=ids
    for ext in ['bmp','png']:
        files=list(new.glob('*.'+ext))
        assert len(files)==30
        mx=max(diff(f,old/f.name) for f in files)
        print('Genjuro',mode,ext,len(files),'max RGB pixel delta',mx,flush=True)
        assert mx<=(123 if ext=='png' else 0)
def check_tsubame(new,old):
    # The poses, world coordinates and action transitions stay the same.
    # Only the lifetime and alpha of the first two poses change.
    events=track(new,('[tsubame]',))
    assert len(events)==5 and events==track(old,('[tsubame]',)),new
    starts=[int(line.split()[1])+2 for line in events[:3]]
    third_end=int(events[-1].split()[1])
    first_end=starts[2]+5
    ends=[first_end,(first_end+third_end+1)//2,third_end]
    expected={}
    for j,(start,end) in enumerate(zip(starts,ends)):
        for n in range(start,end):
            factor=min(1,(end-n)/6) if j<2 else 1
            expected[n,f'pose{j+1}']=(.50 if j else .35)*255*factor
    def records(folder,marker):
        return {(int(t[1]),t[3]):t[4] for t in map(str.split,track(folder,(marker,)))}
    alpha=records(new,'[ukyo-alpha]')
    world=records(new,'[ukyo-world]')
    baseline=records(old,'[ukyo-world]')
    assert alpha.keys()==expected.keys()==world.keys(),new
    assert all(abs(int(alpha[k])-v)<.51 for k,v in expected.items()),new
    assert all(v==baseline[k] for k,v in world.items()),new
    print(new.name,'first absent frames',ends)
    return starts[2],third_end

tag=sys.argv[1] if len(sys.argv)>1 else 'live'
for mode in ['floor','front_walk','top_walk','top_bridge','p2top','airb','edge_walk']:
    new=lab/(tag+'_'+mode)
    old=root/'lab/legacy/Ukyo-Tsubame/lab'/('Recovery_'+mode)
    keys=('[watch]','[ukyo]','[tsubame]')
    events=track(new,keys)
    assert events and events==track(old,keys),mode
    if mode in ('floor','airb'):
        assert track(new,('[ukyo-alpha]','[ukyo-world]'))==track(old,('[ukyo-alpha]','[ukyo-world]'))
        assert bool(track(new,('[ukyo-alpha]',)))==(mode=='floor')
        continue
    start,end=check_tsubame(new,old)
    ref=root/'lab/legacy/Ukyo-Tsubame/frames/recovery'
    changes={}
    for f in sorted(ref.glob(mode+'-*.png')):
        t=int(f.stem.split('-')[-1])
        changes[t]=diff(f,new/f'frame_{t:05d}.png')
    assert any(start<=t<end and v>1000 for t,v in changes.items()),mode
    assert all(v<=123 for t,v in changes.items() if t<start or t>=end),mode
print('Integration OK')
