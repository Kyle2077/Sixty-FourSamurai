"""Four material-only moves. Run from the integrated checkout."""
from inputs import script
from pathlib import Path
import sys,os,subprocess,re
from concurrent.futures import ThreadPoolExecutor
root=Path(__file__).resolve().parents[1]
out=root/'lab'/'materials'
cases={'oboro':('2444','236B',list(range(2748,2817,4))+[2782,2830,2856]),
       'snow':('2444','214A',list(range(2748,2829,2))),
       'tsubame':('2444','8~236B',list(range(2758,2775,2))+[2782,2792,2802]),
       'shiki':('424','236A',list(range(2774,2787,2)))}
def run(name):
    p2=name.endswith('2')
    move=name.rstrip('2')
    who,cmd,frames=cases[move]
    s=script(who,[cmd])
    delay=400 if p2 and move=='shiki' else 0
    if p2:
        sel='1510=p2left;1516=;1528=p2down;1534=;' if move=='shiki' else '1530=p1left,p2left;1536=;1554=p2left;1560=;'
        attack=s[s.index('2720='):].replace('p1','p2')
        attack=attack.replace('left','right') if move=='snow' else attack.replace('right','left')
        s=s[:s.index('1510=')]+sel+s[s.index('1700='):s.index('2720=')]+attack
        s=re.sub(r'(27\d\d)=',lambda m:str(int(m[1])+delay)+'=',s)
    frames=[f+delay for f in frames]
    d=out/(tag+'_'+name)
    d.mkdir(parents=True,exist_ok=True)
    env=dict(os.environ,SS64_DUMP_HD='1',SS64_TRACE_FX='1',SS64_TRACE_UKYO='1',BURIKI_WATCH='3dbd3,3deab,3dc42,3dc43,3df1a,3df1b')
    sample={'shiki':2778,'oboro':2754,'snow':2756,'tsubame':2762}[move]+delay
    env['SAMS_OBJDUMP']='.:'+','.join(str(sample+k) for k in (0,1))
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--frames',str(2880+delay),'--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,frames))]
    with (d/'run.log').open('wb') as log:subprocess.run(args,stderr=log,cwd=d,env=env,timeout=420,check=True)
    ids=[l.split()[2] for l in (d/'run.log').read_text(errors='ignore').splitlines() if l.startswith('[fx]') and int(l.split()[1])>=2720+delay and int(l.split()[2],16)<0x80000]
    print(tag,name,len(set(ids)),ids[:3],ids[-3:],flush=True)
if __name__=='__main__':
    tag=sys.argv[1]
    exe=(out/'before' if tag=='before' else root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
    with ThreadPoolExecutor(3) as pool:list(pool.map(run,sys.argv[2:] or ['oboro','oboro2','shiki','shiki2','tsubame','tsubame2','snow','snow2']))
