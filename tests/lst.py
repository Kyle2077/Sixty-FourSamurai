"""Silent 236+AB and control replays for Galford's Lightning Strike Three."""
from concurrent.futures import ThreadPoolExecutor
import os, re, subprocess, sys
from inputs import root, script

out = root/'lab'/'lst'
modes = ['close','hit','p2','guard','long','msd','slash']

def run(mode):
    right = mode == 'p2'
    side = 'p2' if right else 'p1'
    s = script('444',['236B' if mode=='slash' else '236AB'])
    if right:
        s = s[:s.index('1510=')]+'1530=p2left;1536=;'+s[s.index('1700='):]
        start = s.index('2720=')
        s = s[:start] + s[start:].replace('p1','p2').replace('right','left')
    if mode != 'msd':
        s = s.replace('1800=p1b1,p2b1;1806=;',f'1800={side}right;1808=;1840=p1b1,p2b1;1846=;')
    if mode=='close':s = s.replace('2720=','2620=p1right;2682=;2720=')
    if mode=='long':s = s.replace('2720=','2580=p1left,p2right;2700=;2720=')
    if mode=='guard':
        for t in (2720,2724,2728,2736):
            s=s.replace(f'{t}=',f'{t}=p2right'+(',' if t!=2736 else ''))
    if mode=='msd':
        s=re.sub(r'(27\d\d)=',lambda m:f'{int(m[1])+200}=',s)
    shots = [2756,2764,2768,2772,2776,2780,2784,2796,2838,2896,2916,2934,2948,
             2960,2976,2984,2992,3000,3014,3026,3036,3048,3060,3072,3084,3096,
             3104,3114,3122,3128,3134,3140,3146,3152,3158,3164,3176,3198,3212]
    if mode=='guard':shots=[n for n in shots if n<=2896]
    if mode=='slash':shots=[2756,2762,2770,2816,2838,2880,2934,2952,2994]
    if mode=='msd':shots=[n+200 for n in shots[:23]]
    d = out/tag/mode
    d.mkdir(exist_ok=True,parents=True)
    watch = [0x3dbd0+j+n for j in (0,0x2d8) for n in
             (1,3,9,0x5b,0x72,0x73,0x1b5,0x281,0x28f,*range(0x84,0x88))]
    env=dict(os.environ,SAMS_PRACTICE=f'g{2 if right else 1}=1,timer=1',
             SS64_DUMP_HD='1',SS64_TRACE_LIGHTNING='1',SS64_TRACE_LST='1',
             SS64_TRACE_FX='1',BURIKI_WATCH=','.join('%x'%x for x in watch))
    if tag=='before':env['SS64_NO_LST_ECHO']='1'
    exe = root/'lab/buildLocal' if tag in ('before','live') else root/'lab'/('build'+tag)
    args=[str(exe/'SamuraiShodown64.exe'),'--roms',str(root/'lab/buildLocal/roms'),
          '--headless','--no-sound','--no-nvram','--frames',str(max(shots)+96),
          '--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,shots))]
    with (d/'run.log').open('wb') as logfile:
        subprocess.run(args,stderr=logfile,cwd=d,env=env,timeout=420,check=True)
    log=(d/'run.log').read_text(errors='replace')
    addr='3DF1B' if right else '3DC43'
    print(mode,[(n,v) for n,v in re.findall(r'frame (\d+): 800'+addr+r' = (\w+)',log)
                if int(n)>=2720],flush=True)

if __name__=='__main__':
    tag=sys.argv[1]
    with ThreadPoolExecutor(4) as pool:
        list(pool.map(run,sys.argv[2:] or modes))
