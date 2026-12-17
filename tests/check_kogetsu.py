"""Compare 623+B replays against the original executable in lab/kogetsu-echo."""
from pathlib import Path
from PIL import Image
import numpy as np
import sys

work=Path(__file__).resolve().parents[1]/'lab'/'kogetsu-echo'
tag=sys.argv[1]
def log(d):
    return (d/'run.log').read_text(errors='replace').splitlines()
def changed(a,b):
    with Image.open(a) as x,Image.open(b) as y:
        return np.count_nonzero((np.asarray(x.convert('RGB'))!=np.asarray(y.convert('RGB'))).any(axis=-1))

for mode in ('close','guard','hit','far','p2','bust'):
    old,new=work/('probe_'+mode),work/(tag+'_'+mode)
    ref,run=log(old),log(new)
    watches={s.split()[3] for s in run if s.startswith('[watch]')}
    def events(lines):
        fx=[s for s in lines if s.startswith('[fx]')]
        # Probe watches every address, so order within a single tick differs.
        watched=sorted(s for s in lines if s.startswith('[watch]') and s.split()[3] in watches)
        return fx,watched
    assert len(watches)==28 and events(run)==events(ref),mode
    player='P2' if mode=='p2' else 'P1'
    second={'close':1,'guard':2}.get(mode,0)
    starts=[2741,2761 if second==2 else 2763,2771]
    stops=[2775,2777,2779]
    captures=[s for s in run if s.startswith('[kogetsu]')]
    assert len(captures)==4 and captures[-1]==f'[kogetsu] 2779 {player} apex step=10',mode
    expected={}
    for j,(t,end,c,a) in enumerate(zip(starts,stops,[0,second,0],[.4,.45,.5]),1):
        line=captures[j-1]
        assert line.startswith(f'[kogetsu] {t} {player} pose{j} ') and f'contact={c} ' in line,line
        if j==3:assert 'step=6 target=6 ' in line
        for n in range(t+2,end):
            expected[n,j]=a*min(1,(end-n)/4)
    draws=[s.split() for s in run if s.startswith('[kogetsu-draw]')]
    assert len(draws)==len(expected),mode
    for _,t,p,j,a,tris in draws:
        assert p==player and int(tris.split('=')[1])>0
        assert abs(expected.pop((int(t),int(j[-1])))-float(a.split('=')[1]))<.00051
    frames=list(new.glob('frame_*.bmp'))
    assert len(frames)==34
    assert all(f.read_bytes()==(old/f.name).read_bytes() for f in frames),mode
    for n in [2736,2740,2742,2746,2766,2774,2778,2780,2782,2792,2804,2824]:
        name=f'frame_{n:05d}.png'
        count=changed(old/name,new/name)
        assert (count>1000 if 2742<n<2779 else count<=123),(mode,n,count)
    print(mode,'OK',len(draws),'draws',flush=True)

for mode in ('A','AB'):
    lines=log(work/(tag+'_'+mode))
    assert any(s.startswith('[watch] frame 2731: 8003DC43') for s in lines)
    assert not any(s.startswith(('[kogetsu]','[kogetsu-draw]')) for s in lines),mode
    print(mode,'no false trigger')
