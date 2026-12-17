"""Silent replays for texture transparency. Hanzo, Galford and Kazuki share fixed opacity."""
from inputs import script,root
import os,sys,subprocess,re
from concurrent.futures import ThreadPoolExecutor
tag=sys.argv[1]
exe=(root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
cases={'dog':('444','214A'),'hanzo':('4266','63214A'),'bomb':('666','623A'),'ground':('4266','63214B'),'ninja':('4266','623B'),'copy':('4266','641236A')}
def run(mode):
    who,move=cases[mode]
    s=script(who,[move])
    s=re.sub(r'(27\d\d)=',lambda m:f'{int(m[1])+200}=',s)
    t=2920
    d=root/'lab'/'smoke'/tag/mode
    d.mkdir(parents=True,exist_ok=True)
    shots=list(range(t+20,t+152,4))
    env=dict(os.environ,SS64_DUMP_HD='1',SS64_TRACE_FX='1',SS64_TRACE_EFFECT_ALPHA='1',BURIKI_WATCH='3dbd3,3dc42,3dc43,3deab,3df1a,3df1b,3e0ae')
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--frames',str(t+220),'--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,shots))]
    with (d/'run.log').open('wb') as f:subprocess.run(args,cwd=d,env=env,stderr=f,timeout=300,check=True)
    print(mode,'done',flush=True)
with ThreadPoolExecutor(3) as pool:list(pool.map(run,sys.argv[2:] or cases))
