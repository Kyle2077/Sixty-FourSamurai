"""Silent 4632+AB replays for the airborne finish of Haohmaru's Tenha."""
import os,re,subprocess,sys
from concurrent.futures import ThreadPoolExecutor
from inputs import root,script

tag=sys.argv[1]
exe=(root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
def replay(mode):
    d=root/'lab'/'tenha-echo'/tag/mode
    d.mkdir(exist_ok=True,parents=True)
    s=script('0',['4632AB'])
    if mode=='bust':
        s=s.replace('1800=p1b1,p2b1;1806=;', '1800=p1right;1808=;1840=p1b1,p2b1;1846=;')
    if mode!='far':
        s=s.replace('2720=', '2620=p1right;2682=;2720=')
    else:
        s=s.replace('2720=', '2610=p1left;2690=;2720=')
    if mode=='p2':
        s=s.replace('1700=','1530=p1left,p2right;1536=;1700=')
        s=s[:s.index('2620=')]+s[s.index('2620='):].replace('p1','p2').replace('right','L').replace('left','right').replace('L','left')
    if mode=='guard':
        s=s.replace('2720=','2700=p2right;2720=')
        for t in [2720,2724,2728,2732,2740]:
            s=s.replace(f'{t}=',f'{t}=p2right'+(',' if t!=2740 else ''))
    shots=[2790,2890]+list(range(2936,3006,2))+[3024]
    if mode=='guard':
        shots+=list(range(2884,2916,2))
    if mode=='after':
        # A preceding Kogetsuzan must not leave a stale clock on the next launch.
        s=script('0',['623B'])+re.sub(r'(\d+)=',lambda m:str(int(m[1])+320)+'=',s[s.index('2620='):])
        shots=[n+320 for n in shots]
    base=0x3dbd0+(0x2d8 if mode=='p2' else 0)
    watch=[base+i for i in (3,0x72,0x73,0x1b5,0x281,0x28f,*range(0xbc,0xc0),*range(0x298,0x2a0),*range(0x90,0x9c))]
    env=dict(os.environ,SS64_TRACE_FX='1',SS64_DUMP_HD='1',SS64_TRACE_TENHA_ECHO='1',SS64_TRACE_KOGETSU='1',
             SAMS_PRACTICE='g1=1,g2=1,timer=1',BURIKI_WATCH=','.join('%x'%i for i in watch))
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--set','supers_236bc=0','--frames',str(max(shots)+6),'--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,shots))]
    with (d/'run.log').open('wb') as f:
        subprocess.run(args,cwd=d,env=env,stderr=f,timeout=300,check=True)
    print(mode,'done',flush=True)
with ThreadPoolExecutor(3) as pool:list(pool.map(replay,sys.argv[2:]))
