"""Silent Lightning Slash (Bust Galford 236+B) replays."""
import os,sys,subprocess,shutil
from concurrent.futures import ThreadPoolExecutor
from inputs import script,root

tag=sys.argv[1]
exe=(root/'lab/buildLocal' if tag=='live' else root/'lab'/('build'+tag))/'SamuraiShodown64.exe'
def replay(mode):
    d=root/'lab'/'lightning'/tag/mode
    d.mkdir(parents=True,exist_ok=True)
    right=mode=='p2'
    s=script('444',['236B'])
    if right:
        s=s[:s.index('1510=')]+'1530=p2left;1536=;'+s[s.index('1700='):]
        s=s[:s.index('2720=')]+s[s.index('2720='):].replace('p1','p2').replace('right','left')
    if mode!='slash':
        direction='p2right' if right else 'p1right'
        s=s.replace('1800=p1b1,p2b1;1806=;',f'1800={direction};1808=;1840=p1b1,p2b1;1846=;')
    if mode=='other':
        s=s.replace('1528=p1left;', '1528=p1left,p2right;')
    if mode=='close':s=s.replace('2720=','2620=p1right;2670=;2720=')
    if mode=='far':s=s.replace('2720=','2580=p1left,p2right;2700=;2720=')
    if mode=='guard':
        for n in (2720,2724,2728,2736):
            s=s.replace(f'{n}=',f'{n}=p2right'+(',' if n!=2736 else ''))
    if mode=='slash':
        s=s.replace('2720=','2920=').replace('2724=','2924=').replace('2728=','2928=').replace('2736=','2936=')
    watch=list(range(0x3dbd0,0x3e180)) if mode=='hit' else [0x3dbd0+j+i for j in (0,0x2d8) for i in (1,3,0x72,0x73,0x97,0x1b5,0x1dd,0x1df,0x204,0x205,0x206,0x207,0x281,0x28f,*range(0x80,0x90))]
    shots=list(range(2748,2782,2))+list(range(2816,2850,2))+list(range(2850,3060,6))
    env=dict(os.environ,SS64_DUMP_HD='1',SS64_TRACE_FX='1',SS64_TRACE_LIGHTNING='1',BURIKI_WATCH=','.join('%x'%x for x in watch))
    if tag=='TE2' and mode=='hit':
        env['SAMS_OBJDUMP']='.:'+','.join(map(str,list(range(2733,2774,4))+[2781,2801,2821,2833,2841,2861,2881,2915,2937,2971]))
    args=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--frames','3080','--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,shots))]
    if mode=='bridge':
        env['SAMS_TRAINING']='1@1467'
        if (root/'nvram.bin').is_file():shutil.copyfile(root/'nvram.bin',d/'save.bin')
        s=s[:s.index('1450=')]+s[s.index('1510='):]
        s=s[:s.index('1700=')]+''.join(f'{f}=p1b1;{f+6}=;' for f in [1700,1760,1880,1940,2000,2260,2320,2380,2440,2500,2560])+s[s.index('2720='):]
        s=s.replace('1880=','1860=p1right;1868=;1880=')
        s=s.replace('2260=','2110=p1right;2116=;2130=p1right;2136=;2150=p1right;2156=;2260=')
        args[args.index('--input-script')+1]=s
        args.remove('--no-nvram')
        args+=['--bios','bios_us.bin','--nvram','save.bin']
    with (d/'run.log').open('wb') as f:subprocess.run(args,cwd=d,env=env,stderr=f,timeout=300,check=True)
    print(mode,'done',flush=True)
with ThreadPoolExecutor(3) as pool:list(pool.map(replay,sys.argv[2:]))
