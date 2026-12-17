"""Compare material-only runs to the saved integrated executable."""
from materials import out,cases
import sys
from PIL import Image
import numpy as np
ranges={'oboro':(0x4792,22),'snow':(0x486b,25),'tsubame':(0x7b7ba,6),'shiki':(0x7bad1,5)}
def events(d):
    prefixes=('[fx]','[watch]','[ukyo]','[tsubame]','[ukyo-alpha]','[ukyo-world]')
    return [line for line in (d/'run.log').read_text(errors='ignore').splitlines() if line.startswith(prefixes)]
def verify(tag,move,p2):
    name=move+('2' if p2 else '')
    before,after=[out/(k+'_'+name) for k in ('before',tag)]
    log=events(after)
    assert log and log==events(before),name
    start,count=ranges[move]
    targets={start+7*i for i in range(count)}
    seen={int(l.split()[2],16) for l in log if l.startswith('[fx]') and int(l.split()[1])>2720 and bool(int(l.split()[3],16)&256)==p2}
    assert targets<=seen,(name,targets-seen)
    poses=[l for l in log if l.startswith('[ukyo-alpha]')]
    if move in ('tsubame','oboro'):
        for i in (1,2,3):assert any(f'pose{i} ' in l for l in poses),name
    obj,=before.glob('*.obj')
    assert obj.read_bytes()==(after/obj.name).read_bytes(),name
    assert obj.with_suffix('.parts').read_bytes()==(after/obj.name).with_suffix('.parts').read_bytes(),name
    delay=400 if p2 and move=='shiki' else 0
    delta=[]
    for f in cases[move][2]:
        pic=f'frame_{f+delay:05d}'
        rgb=[np.asarray(Image.open(d/(pic+'.bmp')).convert('RGB')) for d in (before,after)]
        if np.any(rgb[0]!=rgb[1]):delta.append(f)
        with Image.open(after/(pic+'.png')) as im:assert im.size==(1280,960)
    assert delta,name
    print(name,count,'blocks',len(poses),'echo alpha events',len(delta),'software frames changed, geometry and events identical',flush=True)
if __name__=='__main__':
    for move in cases:
        for p2 in (False,True):verify(sys.argv[1],move,p2)
