from inputs import script
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import os,sys,subprocess,shutil
root=Path(__file__).resolve().parents[1]
tag=sys.argv[1]
exe=(root/'lab'/'pre-recovery' if tag=='old' else root/'lab'/('build'+tag) if tag!='live' else root/'lab/buildLocal')/'SamuraiShodown64.exe'
def run(mode):
 d=root/'lab'/(tag+'_'+mode)
 d.mkdir(parents=True,exist_ok=True)
 mode,_,follow=mode.partition('_')
 s=script('2444',[])
 right=mode.startswith('p2')
 if right:s=s[:s.index('1510=')]+'1530=p1left,p2left;1536=;1554=p2left;1560=;'+s[s.index('1700='):]
 who='p2' if right else 'p1'
 face='left' if right else 'right'
 def key(t,*btns):return str(t)+'='+','.join(who+b for b in btns)+';'
 if mode.endswith('close'):s+=key(2620,face)+key(2660)
 delay={'early':4,'late':38,'top':20,'airb':20,'close':12,'front':12,'back':14,'floor':0,'tiny':0,'apex':26,'bust':20,'end':32,'bottom':36,'edge':34,'high':8,'start':2,'mid':16,'slow':28,'low':30,'last':44}.get(mode[2:] if right else mode,18)
 if mode!='floor':
  jump=['up']
  if mode.endswith('front'):jump+=[face]
  if mode.endswith('back'):jump+=['left' if face=='right' else 'right']
  s+=key(2720,*jump)
  if delay>6:s+=key(2726)
 t=2720+delay
 if mode=='airb':s+=key(t+8,'b2')+key(t+16)
 else:s+=key(t,'down')+key(t+4,'down',face)+key(t+8,face,'b2')+key(t+16)
 if mode=='bust':s=s.replace('1800=p1b1,p2b1;1806=;', '1800=p1right;1808=;1840=p1b1,p2b1;1846=;')
 off=0x2d8 if right else 0
 watch=[0x3dbd3,0x3deab,0x3dc42,0x3dc43,0x3df1a,0x3df1b,0x6a843,0x6a847,0x3e0ae]
 env=dict(os.environ,SS64_DUMP_HD='1',SS64_TRACE_UKYO='1',BURIKI_WATCH=','.join('%x'%i for i in watch))
 env['BURIKI_WATCH']+=','+','.join('%x'%(0x3dbd0+off+i) for i in (0x281,0x28f,0x1dd,0x1df,0x63,0x71,0x7b,0x8b))
 if follow=='walk':s+=key(2776,face)+key(2840)
 if follow=='crouch':s+=key(2776,'down')+key(2840)
 if follow=='attack':
  for a in range(2776,2821,4):s+=key(a,'b1')+key(a+2)
 shots=[2764,2768,2770,2772,2774,2782,2792,2794,2802,2806,2810,2812,2814,2820]
 if mode=='floor':shots=[2756,2782,2806,2830,2856,2868]
 if tag=='old':
  env.pop('SS64_DUMP_HD')
  shots=[2778,2794,2814]
 cmd=[str(exe),'--roms',str(root/'lab/buildLocal/roms'),'--no-sound','--headless','--no-nvram','--frames','2890','--input-script',s,'--dump-dir','.','--dump-frames',','.join(map(str,shots))]
 if follow=='bridge':
  env['SAMS_TRAINING']='1@1467'
  if (root/'nvram.bin').is_file():shutil.copyfile(root/'nvram.bin',d/'save.bin')
  s=s[:s.index('1450=')]+s[s.index('1510='):]
  s=s[:s.index('1700=')]+''.join(f'{f}=p1b1;{f+6}=;' for f in [1700,1760,1820,1880,1940,2000,2260,2320,2380,2440,2500,2560])+s[s.index('2720='):]
  s=s.replace('2260=','2110=p1right;2116=;2130=p1right;2136=;2150=p1right;2156=;2260=')
  cmd[cmd.index('--input-script')+1]=s
  cmd.remove('--no-nvram')
  cmd+=['--bios','bios_us.bin','--nvram','save.bin']
 with (d/'run.log').open('wb') as f:subprocess.run(cmd,stderr=f,env=env,cwd=d,timeout=200,check=True)
 print(mode,'done',flush=True)
with ThreadPoolExecutor(3) as pool:list(pool.map(run,sys.argv[2:]))
