"""Verify fire replays against SM2. Compare all original packet and state events."""
from fire import root,cases
from pathlib import Path
from PIL import Image
import numpy as np
import sys

base=root/'lab'/'fire'
def read(d):
    return (d/'run.log').read_text(errors='ignore').splitlines()
def events(rows):
    return [s for s in rows if s.startswith(('[watch]','[fx]'))]
def diff(a,b):
    with Image.open(a) as x, Image.open(b) as y:
        delta=np.abs(np.asarray(x.convert('RGB'),int)-np.asarray(y.convert('RGB'),int))
        return np.count_nonzero((delta>5).any(axis=-1))

seen=set()
for name in sys.argv[2:] or cases:
    old,new=base/'SM2'/name,base/sys.argv[1]/name
    before,after=read(old),read(new)
    assert events(before) and events(before)==events(after),name
    if name=='bRoad266':
        # All six awakened attacks, including the last two followups.
        assert all(any('8003DC43 = '+x in s for s in after) for x in ('21','35','36','37','38','39'))
    expected=[]
    for s in before:
        if not s.startswith('[fx]'):continue
        _,n,model,flags,tex,page,_=s.split()
        if int(n)<2920 or not (0x3d829<=int(model,16)<=0x3dc9e or 0x7b2c7<=int(model,16)<=0x7b31b):continue
        assert int(flags,16)>>8&1==int(name=='pFire')
        expected.append((int(n),model,199))
    active=[(int(t[1]),t[2],int(t[3])) for t in map(str.split,after) if t and t[0]=='[effect-alpha]']
    assert active==expected and bool(active)==(name!='sNormal'),(name,len(active),len(expected))
    seen.update(k for n,k,a in active)
    frames={n for n,k,a in active}
    for ext in ('bmp','png'):
        files=sorted(new.glob('frame_*.'+ext))
        assert files and len(files)==len(list(old.glob('frame_*.'+ext)))
        on=[p for p in files if int(p.stem.split('_')[-1])-2 in frames]
        off=[p for p in files if p not in on]
        assert off
        samples=off if ext=='bmp' else [off[0],off[-1]]
        for p in samples:
            assert diff(old/p.name,p)<=(123 if ext=='png' else 0),(name,p.name)
        if active:assert on and max(diff(old/p.name,p) for p in on[:3])>150,(name,ext)
    print(name,'OK',len(active),'packets',flush=True)
print(len(seen),'unique models')
