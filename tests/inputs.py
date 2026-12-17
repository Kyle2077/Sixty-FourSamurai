from pathlib import Path
import sys,os,subprocess,re
from concurrent.futures import ThreadPoolExecutor
base=Path(__file__).parent.resolve()
root=base.parent
moves='B AB A 2A 2B 2AB 6B 3B 1B 3A 4A 8~B 8~AB 66B 236B 623B 214B 236AB 214AB 623AB'.split()
def script(who,seq=moves):
 buttons={'A':'b1','B':'b2','C':'b3','D':'b4','2':'down','4':'left','6':'right','8':'up','3':'down,p1right','1':'down,p1left','7':'up,p1left','9':'up,p1right'}
 pre='1300=coin1;1306=;1310=coin2;1316=;1400=p1start;1406=;1450=p2start;1456=;'
 def key(n,ks): return str(n)+'='+','.join('p1'+buttons[k] for k in ks)+';'
 pre+=''.join(key(1510+i*18,k)+key(1516+i*18,'') for i,k in enumerate(who.replace('0','')))
 pre+=''.join(f'{f}=p1b1,p2b1;{f+6}=;' for f in range(1700,2401,100))
 for j,cmd in enumerate(seq):
  t=2720+124*j
  if '~' in cmd:pre+=key(t,cmd[0])+key(t+6,'');cmd=cmd[2:];t+=22
  while len(cmd)>1 and cmd[1].isdigit():
   pre+=key(t,cmd[0]);t+=4
   if cmd[0]==cmd[1]:pre+=key(t,'');t+=4
   cmd=cmd[1:]
  pre+=key(t,cmd)+key(t+8,'')
 return pre
