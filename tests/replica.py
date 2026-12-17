"""Silent replays for Galford's 63214+A/B (Replica Attack)."""
from inputs import script,root
import os,sys,subprocess,re
from concurrent.futures import ThreadPoolExecutor
tag=sys.argv[1]
exe=(root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
def replay(mode):
    d=root/'lab'/'replica'/tag/mode
    d.mkdir(parents=True,exist_ok=True)
    p2=mode.startswith('p2')
    slash=mode.startswith('slash')
    s=script('444',['63214'+mode[-1]])
    if p2:
        s=s[:s.index('1510=')]+'1530=p2left;1536=;'+s[s.index('1700='):]
        s=s[:s.index('2720=')]+s[s.index('2720='):].replace('p1','p2').replace('right','L').replace('left','right').replace('L','left')
    if not slash:
        who='p2' if p2 else 'p1'
        s=s.replace('1800=p1b1,p2b1;1806=;',f'1800={who}right;1808=;1840=p1b1,p2b1;1846=;')
    else:
        s=re.sub(r'(27\d\d)=',lambda m:f'{int(m[1])+200}=',s)
    if mode.startswith('far'):s=s.replace('2720=','2600=p1left,p2right;2690=;2720=')
    if mode.startswith('guard'):s=s.replace('2720=','2700=p2right;2720=').replace('2744=;', '2744=p2right;')
    base=2920 if slash else 2720
    watch=[0x3dbd0+j+k for j in (0,0x2d8) for k in (1,3,0x72,0x73,0x7d,0x1b5,0x281,0x28f,0x1dd,0x1df,*range(0x84,0x88),*range(0x204,0x208))]
    if mode.startswith('probe'):watch=list(range(0x3dbd0,0x3dea8))
    shots=list(range(base+20,base+180,2))
    env=dict(os.environ,SS64_DUMP_HD='1',SS64_TRACE_FX='1',SS64_TRACE_REPLICA='1',BURIKI_WATCH=','.join('%x'%x for x in watch))
    if tag=='LS3' and mode in ('bustA','bustB'):
        env['SAMS_OBJDUMP']='.:'+','.join(map(str,range(base+32,base+158)))
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--frames',str(base+210),'--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,shots))]
    with (d/'run.log').open('wb') as f:subprocess.run(args,cwd=d,env=env,stderr=f,timeout=300,check=True)
    print(mode,'done',flush=True)
with ThreadPoolExecutor(3) as pool:list(pool.map(replay,sys.argv[2:]))
