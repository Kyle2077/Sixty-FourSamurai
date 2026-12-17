"""Compare Replica Attack against the last build without the extra ribbon."""
from pathlib import Path
import sys
import numpy as np
from PIL import Image

base=Path(__file__).resolve().parents[1]/'lab'/'replica'
def read(d):
    return (d/'run.log').read_text(errors='ignore').splitlines()
def delta(a,b):
    with Image.open(a) as x,Image.open(b) as y:
        return np.count_nonzero((np.abs(np.asarray(x.convert('RGB'),int)-np.asarray(y.convert('RGB'),int))>8).any(axis=2))
for mode in sys.argv[2:] or ('bustA','bustB','slashA','slashB','p2B','farA','guardB'):
    old,new=base/'LS3'/mode,base/sys.argv[1]/mode
    ref,run=read(old),read(new)
    def events(lines):
        return [s for s in lines if s.startswith(('[fx]','[watch]'))]
    first=2993 if mode.startswith('slash') else 2792 if mode.startswith('p2') else 2793
    player='P2' if mode.startswith('p2') else 'P1'
    phases=[0,1,2,2,2,2,3,3,4,5]
    expected=[(str(first+2*j),player,f'{0x7b99d+7*phase:06X}') for j,phase in enumerate(phases)]
    arcs=[tuple(s.split()[1:4]) for s in run if s.startswith('[replica]')]
    assert arcs==expected,(mode,arcs)
    ignore={(n,model) for n,_,model in expected}
    added=[s for s in run if s.startswith('[fx]') and tuple(s.split()[1:3]) in ignore]
    assert len(added)==len(expected) and all(' 93A5 4000 ' in s for s in added),mode
    assert events(ref)==[s for s in events(run) if s not in added],mode
    start=first+1+(first%2==0)
    for ext in ('bmp','png'):
        count=[]
        for n in range(start-2,start+22,2):
            file=f'frame_{n:05d}.{ext}'
            count.append(delta(old/file,new/file))
        assert max(count[0],count[-1])<=123,(mode,ext,count)
        # From far away the first tip can be entirely behind the health bar.
        assert min(count[2:-1])>100 and max(count[1],count[-2])<max(count)*.60,(mode,ext,count)
        if mode!='farA':assert count[1]>100,(mode,ext,count)
    print(mode,'OK',start,start+18,flush=True)
