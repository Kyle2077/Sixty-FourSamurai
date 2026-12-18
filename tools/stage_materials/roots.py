import sys
from pathlib import Path
import numpy as np
rom=np.concatenate([np.column_stack([np.fromfile(Path(sys.argv[1])/('002-vt0%da.%d'%(i,16+i)),'<u2') for i in g]) for g in ([1,2,3],[4,5,6])])

base=0x120498
def faces(slot):
 h=rom[base+slot*7:base+slot*7+7].ravel().astype(int)
 for i,n in zip([0,1,3,4],h[[6,7,9,10]]):
  p=(h[2]*65536+h[i])*3
  for f in range(n):
   a=rom.ravel()[p:p+35].view('<i2')
   typ=a[0]&255
   if typ in (4,14,36,46):
    v=a[3:21].reshape(3,6);p+=24
   elif typ in (0x86,0x96,0xb6,0xc6):
    v=np.vstack((a[3:9],v[0],v[2]));p+=12
   else:raise ValueError(typ)
   yield int(a[1])&65535,v

from pathlib import Path
base=0xdf3a3
out=['// Local root lines from the original grass cards, shared by both LODs.',
     'struct Root { short x,y,z,h; };','static const Root edges[][10]={']
for i in range(6414,6424):
 if i in (6416,6417):out.append('    {},');continue
 a=np.vstack([f[1] for f in faces(i)])[:,:3]
 b=np.unique(a[a[:,1]==a[:,1].min()],axis=0)
 axis=int(np.argmax(np.ptp(b,axis=0)))
 b=b[b[:,axis].argsort()]
 h=int(np.ptp(a[:,1]))
 out.append('    {'+','.join('{%d,%d,%d,%d}'%(x,y+3,z,h) for x,y,z in b)+'},')
out+=['};','// Short plants only where the approved ground field has dense grass.',
      'struct Patch {short slot,x,z,h;};','static const Patch clumps[]={']
field=np.memmap("firefly.ground",dtype='u1',mode='r',offset=8,shape=(4096,4096,4))
rng=np.random.default_rng(22167)
points=[]
for x,z,rx,rz,count in [(62,-250,56,232,10),(64,-820,64,400,12),(405,-57,320,45,11),(1130,-70,380,63,10),(-865,-450,53,600,14),(-874,420,70,380,10),(-1180,-1350,285,210,12),(480,-1480,454,100,15),(1400,-850,175,512,12),(-375,891,480,80,11),(620,868,510,77,12),(-1430,45,120,840,10),(30,1460,980,100,13)]:
 for j in range(count*32):
  if count<=0:break
  X,Z=int(x+rng.uniform(-rx,rx)),int(z+rng.uniform(-rz,rz))
  if max(abs(X),abs(Z))>1550 or min(np.hypot(X-u,Z-v) for u,v,h in points+[(9999,9999,0)])<44:continue
  if -818<=X and Z<=818 and (X<18 or Z>-18):continue
  u,v=np.rint((np.array([X,Z])+1620)*4096/3240).astype(int)
  if (field[v-13:v+13,u-13:u+13,2]>60).mean()<.72:continue
  height=int(rng.integers(19,40) if max(abs(X),abs(Z))<1150 else rng.integers(32,59))
  points.append((X,Z,height));count-=1
for x,z,h in sorted(points):
 col=(1599-x)//400;row=(z+1600)//800
 out.append('    {%d,%d,%d,%d},'%(col*4+row,z+1200-800*row,x-1400+400*col,h))
out.append('};')
print(len(points),points[:5])
Path(sys.argv[2]).write_text('\n'.join(out)+'\n')
