"""Trace one fresh P1 input. Run from SS64-Integrated. Example: python tests/trace.py 424 236A"""
from inputs import script
import sys, subprocess, re, os
from pathlib import Path
root=Path(__file__).resolve().parents[1]
who,cmd=sys.argv[1:3]
assert re.fullmatch('[02468]+',who) and re.fullmatch('[1-9ABCD~]+',cmd)
d=root/'lab'/f'trace_{who}_{cmd}'
d.mkdir(parents=True,exist_ok=True)
frames=list(range(2730,2831,4))
args=[str(root/'lab/buildLocal/SamuraiShodown64.exe'),'--roms',str(root/'lab/buildLocal/roms'),'--headless','--no-sound','--no-nvram','--input-script',script(who,[cmd]),'--frames','2840','--dump-dir','.','--dump-frames',','.join(map(str,frames))]
env=dict(os.environ,SS64_TRACE_TRAILS='1',SS64_TRACE_FX='1',SS64_DUMP_HD='1',BURIKI_WATCH='3dbd3,3dc42,3dc43,3deab,3df1a,3df1b')
with (d/'run.log').open('wb') as f:subprocess.run(args,cwd=d,stderr=f,env=env,timeout=240,check=True)
ids={}
for l in (d/'run.log').read_text(errors='ignore').splitlines():
 if l.startswith('[fx]'):
  _,n,i,flags,a,b,addr=l.split()
  if int(n)>=2720 and not int(flags,16)&0x100 and int(i,16)<0x80000:
   ids.setdefault((a,b),set()).add(i)
print(who,cmd,[(k,min(v),max(v),len(v)) for k,v in ids.items()])
