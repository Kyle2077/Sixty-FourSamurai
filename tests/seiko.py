"""Replay the fourth Renkan Goha strike and its shared Tsujikaze models."""
from concurrent.futures import ThreadPoolExecutor
import os, re, subprocess, sys
from followups import command, inputs, root, script

out = root/'lab'/'seiko'
shared = set(range(0x7b8bd, 0x7b8e8, 7))

def check_geometry(ref, current):
    import numpy as np
    ratios = {}
    def area(block):
        xyz = [line[2:] for line in block.splitlines() if line.startswith('v ')]
        tri = np.fromstring(' '.join(xyz),sep=' ').reshape(-1,3,3)
        return np.linalg.norm(np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0]),axis=1).sum()/2
    for old in ref.glob('*.obj'):
        new = current/old.name
        assert old.with_suffix('.parts').read_bytes()==new.with_suffix('.parts').read_bytes()
        before = old.read_text().split('\ng ')
        after = new.read_text().split('\ng ')
        assert len(before)==len(after)
        for a,b in zip(before,after):
            if a==b:continue
            model=int(a.splitlines()[0].split('_rom')[1],16)
            assert model in shared
            ratio=area(b)/area(a)
            assert abs(ratio-1.25)<.001, (old,hex(model),ratio)
            ratios[model]=ratio
    assert set(ratios)==shared
    print('Finisher area ratios:',[round(float(r),5) for r in ratios.values()])

def chain():
    # Reuse the broken-jar setup, including the second strike at 3020.
    s = inputs('jar').split('3130=')[0] + '3044=p1right;'
    for t in range(3048,3068,6):
        s += f'{t}=p1right,p1b1,p1b2;{t+2}=p1right;'
    return s+'3070=;'+command(3072,'4214AB')

def run(name):
    finish = name == 'chain'
    keys = chain() if finish else script('0',['236AB'])
    frames = ([3058,3086,3104]+list(range(3124,3152,2))+[3164]
              if finish else list(range(2740,2880,4)))
    d = out/tag/name
    d.mkdir(exist_ok=True,parents=True)
    env = dict(os.environ, SS64_DUMP_HD='1', SS64_TRACE_FX='1', SAMS_PRACTICE='g1=1,timer=1',
               BURIKI_WATCH='3dbd3,3deab,3dc42,3dc43,3df1a,3df1b')
    if tag == 'before':
        env['SS64_ORIGINAL_SEIKO']='1'
    if finish:
        env['SAMS_OBJDUMP']='.:'+','.join(map(str,frames))
    exe = root/'lab/buildLocal/SamuraiShodown64.exe' if tag in ('live','before') else root/'lab'/('build'+tag)/'SamuraiShodown64.exe'
    args = [str(exe),'--roms',str(root/'lab/buildLocal/roms'),
            '--headless','--no-sound','--no-nvram','--frames',str(max(frames)+56),
            '--input-script',keys,'--dump-dir','.','--dump-frames',','.join(map(str,frames))]
    with (d/'run.log').open('wb') as log:
        subprocess.run(args,env=env,cwd=d,stderr=log,timeout=300,check=True)
    def events(folder):
        return [l for l in (folder/'run.log').read_text(errors='ignore').splitlines()
                if l.startswith(('[fx]', '[watch]'))]
    log=events(d)
    act=0
    calls={}
    for line in log:
        match=re.search(r'8003DC4([23]) = (\w+)',line)
        if match:
            v=int(match[2],16)
            act=(act&255)|(v<<8) if match[1]=='2' else (act&0xff00)|v
        if line.startswith('[fx]'):
            _,t,m,flags,*_=line.split()
            if int(m,16) in shared and flags=='0000':
                calls[int(m,16)]=(int(t),act)
    print(name,[(t,hex(a)) for t,a in calls.values()],flush=True)
    assert set(calls)==shared
    assert all((act==0x8096)==finish for t,act in calls.values())
    if tag=='before':return
    ref=out/'before'/name
    assert events(ref)==log
    if finish:check_geometry(ref,d)
    from PIL import Image
    import numpy as np
    for ext in ('bmp','png'):
        changed=[]
        for t in frames:
            def rgb(folder):
                return np.asarray(Image.open(folder/f'frame_{t:05d}.{ext}').convert('RGB'),dtype=int)
            diff=(np.abs(rgb(ref)-rgb(d)).max(axis=2)>4).sum()
            if diff>128:changed.append(t)
        print(name,ext,'changed frames',changed,flush=True)
        if finish:
            assert 3130 in changed and all(3124<=t<=3148 for t in changed)
        else:
            assert not changed

if __name__=='__main__':
    tag=sys.argv[1]
    with ThreadPoolExecutor(2) as jobs:
        list(jobs.map(run,sys.argv[2:] or ['chain','wind']))
