from inputs import script
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import os,sys,subprocess
root=Path(__file__).resolve().parents[1]
lab=root/'lab'/'genjuro'
lab.mkdir(parents=True,exist_ok=True)
version=sys.argv[1].removesuffix('_off')
exe=(root/'lab/buildLocal' if version=='live' else root/'lab'/('build'+version))/'SamuraiShodown64.exe'
def run(mode):
    d=lab/(sys.argv[1]+'_'+mode)
    d.mkdir(exist_ok=True)
    s=script('4244',['623B'])
    if mode=='mirror':
        s=s.replace('1510=p1left','1510=p1left,p2left').replace('1528=p1down','1528=p1down,p2down').replace('1546=p1left','1546=p1left,p2left')
        s=s[:s.index('2720=')]+s[s.index('2720='):].replace('p1','p2').replace('right','left')
    if mode=='right':
        s=s[:s.index('1510=')]+s[s.index('1510='):s.index('1564=')].replace('p1','p2')+s[s.index('1700='):s.index('2720=')]+s[s.index('2720='):].replace('p1','p2').replace('right','left')

    if mode=='far':s=s.replace('2720=','2620=p1left;2690=;2720=')
    env=dict(os.environ,SS64_DUMP_HD='1',SS64_TRACE_FX='1',SS64_TRACE_TRAILS='1',BURIKI_WATCH='3dc43,3df1b,3dbd3,3deab,3dc42,3df1a,3e0ae,3e0af')
    delay=400 if mode in ('mirror','right') else 0
    if delay:
        import re
        s=re.sub(r'(27\d\d)=',lambda m:str(int(m[1])+delay)+'=',s)
    shots=[delay+i for i in range(2740,2799,2)]
    if sys.argv[1].endswith('_off'):env['SS64_ORIGINAL_KOYOKU']='1'
    if version=='before':env['SAMS_OBJDUMP']='.:'+','.join(str(delay+i) for i in range(2750,2754))
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--frames',str(2810+delay),'--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,shots))]
    with (d/'run.log').open('wb') as f:subprocess.run(args,stderr=f,env=env,cwd=d,timeout=220,check=True)
    print(mode,'done',flush=True)
with ThreadPoolExecutor(3) as pool:list(pool.map(run,sys.argv[2:]))
