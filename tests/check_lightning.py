"""Compare silent 236+B replays with the build before the echo change."""
import sys
from pathlib import Path
from PIL import Image
import numpy as np

base=Path(__file__).resolve().parents[1]/'lab'/'lightning'
def lines(d):
    return (d/'run.log').read_text(errors='ignore').splitlines()
def changed(a,b):
    with Image.open(a) as x,Image.open(b) as y:
        return np.count_nonzero((np.asarray(x.convert('RGB'))!=np.asarray(y.convert('RGB'))).any(axis=-1))
# Start, first frame with no rush echo, first hook frame (zero for no throw).
cases={'hit':(2754,2766,2822),'close':(2754,2756,2812),'p2':(2753,2771,2827),
       'guard':(2754,2772,0),'far':(2754,2774,0),'slash':(0,0,0)}
for mode in sys.argv[2:] or cases:
    a,b,h=cases[mode]
    old,new=base/'TE2'/mode,base/sys.argv[1]/mode
    log=lines(new)
    def events(rows):
        return [s for s in rows if s.startswith(('[fx]','[watch]'))]
    assert events(log) and events(log)==events(lines(old)),mode
    expected={}
    for now in range(a,b):
        tick=now-(now-a)%2
        for i in (3,2,1):
            if tick-2*i>=a:expected[now,'rush',tick-2*i]=.15*(5-i)
    if h:
        holds=[s.split() for s in log if s.startswith('[lightning]') and ' hold' in s]
        assert len(holds)==3 and int(holds[0][1])==h,mode
        second,third=(int(row[1]) for row in holds[1:])
        assert second-h in (80,82) and third-h==104,(mode,holds)
        assert all(190<=float(row[-1].split('=')[1])<=205 for row in holds[1:]),holds
        first_end=third+7
        middle_end=(first_end+h+158+1)//2
        for t,end,alpha,width in [(h,first_end,.35,6),(second,middle_end,.50,6),(third,h+158,.50,10)]:
            for now in range(t+2,end):
                expected[now,'hold',t]=alpha*min(1,(end-now)/width)
    actual={}
    for line in log:
        if not line.startswith('[lightning-draw]'):continue
        _,n,p,phase,t,alpha,tris=line.split()
        key=int(n),phase,int(t)
        assert key not in actual and p==('P2' if mode=='p2' else 'P1'),line
        actual[key]=float(alpha.split('=')[1])
    assert actual.keys()==expected.keys(),(mode,list(actual.keys()^expected.keys())[:4])
    assert all(abs(actual[k]-v)<.00051 for k,v in expected.items()),mode
    frames=list(new.glob('frame_*.bmp'))
    assert len(frames)==69 and all(f.read_bytes()==(old/f.name).read_bytes() for f in frames),mode
    active={k[0] for k in actual}
    for t in (2750,2762,2766,2772,2776,2816,2838,2880,2934,2952,2994):
        name=f'frame_{t:05d}.png'
        diff=changed(old/name,new/name)
        if t not in active:assert diff<=123,(mode,t,diff)
        elif t in (2762,2838,2934):assert diff>300,(mode,t,diff)
    print(mode,'OK',len(actual),'draws',flush=True)
