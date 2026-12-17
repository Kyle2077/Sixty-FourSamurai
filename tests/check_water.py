"""Compare Sogetsu against build KF1, including unmodified Gekko tails."""
from pathlib import Path
import sys
from PIL import Image
import numpy as np
from inputs import root

base=root/'lab'/'water'
def read(d):
    return (d/'run.log').read_text(errors='ignore').splitlines()
def events(lines):
    return [s for s in lines if s.startswith(('[fx]','[watch]'))]
def diff(a,b):
    with Image.open(a) as x,Image.open(b) as y:
        delta=np.abs(np.asarray(x.convert('RGB'),int)-np.asarray(y.convert('RGB'),int))
        return np.count_nonzero((delta>5).any(axis=-1))

controls={'keepB','nearB','moonA','normal','bAir'}
# Image samples for the other moves. Check both the initial effect and
# later projectiles, independently of the actor's current move.
samples={'float':[2976,3176,3436], 'bWave':[2956,3156,3396,3616,3876],
         'stock':[3056,3156], 'bFull':[2956,3076,3216,3336],
         'hide':[2956,3156], 'hideC':[3416], 'pWater':[3176,3476,3656],
         'pKeep':[3196], 'bLotus':[2956,3016]}
seen=set()
for name in sys.argv[2:] or sorted(controls|set(samples)):
    old,new=base/'KF1'/name,base/sys.argv[1]/name
    before,run=read(old),read(new)
    assert events(before) and events(before)==events(run),name
    active=[(int(t[1]),int(t[2],16),int(t[3])) for t in map(str.split,run) if t and t[0]=='[effect-alpha]']
    assert all(a==199 for _,_,a in active)
    assert bool(active)==(name not in controls),name
    seen.update(m for _,m,_ in active)
    if name in ('keepB','nearB','moonA','pKeep'):
        address='8003DF1B' if name=='pKeep' else '8003DC43'
        assert any(s.startswith('[watch]') and s.endswith(address+' = 5C') for s in run),name
    if name=='bLotus':
        assert not any(3022<=n<=3158 for n,_,_ in active)
    if name=='pKeep':
        assert not any(n<3140 for n,_,_ in active)
    files=sorted(old.glob('frame_*.bmp'))
    assert files and len(files)==len(list(new.glob('frame_*.bmp')))
    checks=[]
    for f in files:
        n=int(f.stem.split('_')[1])
        if name in controls or (name=='pKeep' and n<3140) or (name=='bLotus' and 3024<=n<=3158):
            assert f.read_bytes()==(new/f.name).read_bytes(),(name,n)
            assert diff(old/f.with_suffix('.png').name,new/f.with_suffix('.png').name)<=123,(name,n)
        if n in samples.get(name,[]):
            delta=[diff(old/f.with_suffix(ext).name,new/f.with_suffix(ext).name) for ext in ('.bmp','.png')]
            checks.append((n,min(delta)))
    assert len(checks)==len(samples.get(name,[])),name
    print(name,len(active),checks,flush=True)
    assert all(delta>50 for n,delta in checks),name
print(len(seen),'unique water models')
