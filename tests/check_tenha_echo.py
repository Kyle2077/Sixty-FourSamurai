"""Run after tenha_echo.py for a reference build and the updated build."""
from pathlib import Path
import sys
import numpy as np
from PIL import Image

base=Path(__file__).resolve().parents[1]/'lab'/'tenha-echo'
reference,candidate=sys.argv[1:3]

def log(d):
    return (d/'run.log').read_text(errors='ignore').splitlines()

def changed(a,b):
    with Image.open(a) as x, Image.open(b) as y:
        return np.count_nonzero((np.asarray(x.convert('RGB'))!=np.asarray(y.convert('RGB'))).any(axis=-1))

for mode in sys.argv[3:] or ('close','guard','after','bust','p2','far'):
    old,new=base/reference/mode,base/candidate/mode
    before,run=log(old),log(new)
    def events(lines):
        return [s for s in lines if s.startswith(('[watch]','[fx]','[kogetsu]','[kogetsu-draw]'))]
    assert events(before)==events(run),mode
    launch=[int(s.split()[1])+1 for s in run if s.startswith('[fx]') and s.split()[2]=='07B49C']
    assert len(launch)==1,mode
    t=launch[0]
    p='P2' if mode=='p2' else 'P1'
    captures=[s for s in run if s.startswith('[tenha-echo]')]
    assert len(captures)==3 and captures[-1]==f'[tenha-echo] {t+20} {p} apex step=11',mode
    expected={}
    for i,(step,a,end) in enumerate([(1,.45,t+18),(4,.50,t+20)],1):
        start=t+2*(step-1)
        line=captures[i-1]
        assert line.startswith(f'[tenha-echo] {start} {p} pose{i} ') and f'step={step} ' in line,line
        for n in range(start+2,end):
            expected[n,i]=a*min(1,(end-n)/4)
    for s in run:
        if not s.startswith('[tenha-echo-draw]'):continue
        _,n,player,slot,alpha,tris=s.split()
        assert player==p and int(tris.split('=')[1])>0,s
        assert abs(expected.pop((int(n),int(slot[-1])))-float(alpha.split('=')[1]))<.00051,s
    assert not expected,mode
    bmps=list(new.glob('frame_*.bmp'))
    assert len(bmps)>=38 and all(f.read_bytes()==(old/f.name).read_bytes() for f in bmps),mode
    for dt in (-4,0,12,20,24):
        n=(t+dt+1)//2*2
        name=f'frame_{n:05d}.png'
        count=changed(old/name,new/name)
        assert (count>1000 if dt==12 else count<=123),(mode,n,count)
    print(mode,t,t+6,'clear',t+20,flush=True)
