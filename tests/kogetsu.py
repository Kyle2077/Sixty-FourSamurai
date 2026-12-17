"""Silent SS64 623+B replays. Probe mode also captures the original 3D packets."""
from inputs import script
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import subprocess,sys,os
root=Path(__file__).resolve().parents[1]
work=root/'lab'/'kogetsu-echo'
tag=sys.argv[1]
exe=(root/'lab/buildLocal' if tag=='live' else work if tag=='probe' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
def run(mode):
    d=work/(tag+'_'+mode)
    d.mkdir(exist_ok=True,parents=True)
    s=script('0',['623'+(mode if mode in ('A','AB') else 'B')])
    if mode=='p2':
        s=s.replace('1700=','1530=p1left,p2right;1536=;1700=')
        s=s[:s.index('2720=')]+s[s.index('2720='):].replace('p1','p2').replace('right','left')
    if mode=='bust':
        s=s.replace('1800=p1b1,p2b1;1806=;', '1800=p1right;1808=;1840=p1b1,p2b1;1846=;')
    if mode in ('close','guard'):
        s=s.replace('2720=','2620=p1right;2660=;2720=')
    if mode in ('guard','block'):
        s=s.replace('2720=','2700=p2right;2720=')
        for n in [2720,2724,2728,2736]:
            s=s.replace(str(n)+'=',str(n)+'=p2right,' if n!=2736 else '2736=p2right')
        s+=';2810=;'
    if mode=='far':s=s.replace('2720=','2610=p1left;2690=;2720=')
    shots=list(range(2736,2794,2))+[2798,2804,2812,2820,2824]
    watch=[0x3dbd0+j+k for j in (0,0x2d8) for k in [1,3,0x72,0x73,0x1b5,0x97,0x1dd,0x1df,0x204,0x205,0x206,0x207,0x281,0x28f]]
    if tag=='probe':watch=list(range(0x3dbd0,0x3e180))+list(range(0x1ce00,0x1ce0c))
    env=dict(os.environ,SS64_TRACE_FX='1',SS64_DUMP_HD='1',SS64_TRACE_KOGETSU='1',BURIKI_WATCH=','.join('%x'%i for i in watch))
    if tag=='probe' and mode in ('hit','close','guard','bust','p2'):
        env['SAMS_OBJDUMP']='.:'+','.join(map(str,range(2734,2806,2)))
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--frames','2830','--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,shots))]
    with (d/'run.log').open('wb') as f:subprocess.run(args,cwd=d,env=env,stderr=f,timeout=300,check=True)
    print(mode,'done',flush=True)
with ThreadPoolExecutor(3) as pool:list(pool.map(run,sys.argv[2:]))
