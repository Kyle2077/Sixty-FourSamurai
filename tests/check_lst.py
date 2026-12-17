"""Check the LST pose lifetimes against a no-LST replay of the same inputs."""
import sys
from collections import defaultdict
from PIL import Image, ImageChops
from lst import out, modes

def check(tag,mode):
    ref,cur=out/'before'/mode,out/tag/mode
    def lines(d):
        return (d/'run.log').read_text(errors='replace').splitlines()
    def events(log):
        return [s for s in log if s.startswith(('[watch]','[fx]','[lightning'))]
    log=lines(cur)
    assert events(log) and events(log)==events(lines(ref)),mode
    player='P2' if mode=='p2' else 'P1'
    poses=defaultdict(dict)
    draws=defaultdict(list)
    for line in log:
        if line.startswith('[lst]'):
            _,t,side,stage,slot,step,y,faces=line.split()
            assert side==player and int(faces.split('=')[1])>0,line
            if stage=='rush':assert int(step.split('=')[1])>=2,line
            poses[stage][int(t)]=float(y.split('=')[1])
        if line.startswith('[lst-draw]'):
            _,t,side,stage,f,alpha,tris=line.split()
            assert side==player and int(f) in poses[stage],line
            assert int(t)-int(f)>=2 and 0<float(alpha.split('=')[1])<=.60,line
            draws[int(t)].append((stage,int(f)))
    for t,rows in draws.items():
        assert len(set(rows))==len(rows)<=3 and len({s for s,_ in rows})==1,(t,rows)
    if mode in ('slash','msd'):
        assert not poses and not draws,mode
    elif mode=='guard':
        assert set(poses)=={'rush'} and max(draws)<2786,mode
    else:
        assert set(poses)=={'rush','lift','kick','drop'},mode
        assert [len(poses[s]) for s in ('lift','kick','drop')]==[2,3,3],mode
        heights=list(poses['drop'].values())
        assert all(a-b>=194.9 for a,b in zip(heights,heights[1:])),heights
        assert max(draws)<3180
        for stage,n in [('rush',3),('lift',2),('kick',3),('drop',3)]:
            assert any(len(rows)==n and rows[0][0]==stage for rows in draws.values()),stage
    shots=sorted(ref.glob('*.bmp'))
    assert shots and len(shots)==len(list(cur.glob('*.bmp')))
    changed=[]
    for f in shots:
        assert f.read_bytes()==(cur/f.name).read_bytes(),(mode,f.name,'software')
        t=int(f.stem[6:])
        pic=f.with_suffix('.png')
        with Image.open(pic) as a, Image.open(cur/pic.name) as b:
            diff=ImageChops.difference(a.convert('RGB'),b.convert('RGB'))
            if sum(sum(channel.histogram()[5:]) for channel in diff.split())>3*123:
                changed.append(t)
                assert any(t-n in draws for n in range(3)),(mode,t,'orphan echo')
    if draws:
        for stage in poses:
            assert any(draws.get(t) and draws[t][0][0]==stage for t in changed),(mode,stage)
    else:
        assert not changed,mode
    print(mode, len(shots),'frames,',len(changed),'HD changes,',len(draws),'echo frames')

if __name__=='__main__':
    for mode in sys.argv[2:] or modes:
        check(sys.argv[1],mode)
