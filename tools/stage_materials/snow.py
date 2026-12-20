"""Bake continuous snow depth, frost, diffuse granulation and glacial fractures from the winter ground layout."""
import sys,struct
from pathlib import Path
import numpy as np
root=Path(sys.argv[1])
W=4096
WIDTH=3240
# Snow uses a separate world chart, aligned with the winter village cells.
# 20 units around the edge cover the overlapping native tiles.
# Keep a 20-unit border for overlap. Each terrain cell has its own rotated chart.
rom=np.concatenate([np.column_stack([np.fromfile(root/('002-vt0%da.%d'%(i,16+i)),'<u2') for i in g]) for g in ([1,2,3],[4,5,6])])
raw=np.fromfile(root/'002-tx01a.13','u1',count=1<<19,offset=2<<20).reshape(1024,512)
page=np.stack((raw&15,raw>>4),axis=-1).reshape(1024,1024)
rng=np.random.default_rng(20261220)
def rand(*shape):return rng.random(shape,dtype='f')
def smooth(x):
 x=np.clip(x,0,1)
 return x*x*(3-2*x)
def blur(t,r,times=2):
 for j in range(times):
  for _ in range(2):
   a=np.pad(t,((0,0),(r+1,r)),mode='edge').cumsum(1,dtype='f')
   t=((a[:,r*2+1:]-a[:,:-r*2-1])/(2*r+1)).T
 return t
def field(step):
 n=int(W/step)+3
 s=np.arange(W,dtype='f')/step
 k=s.astype('i');f=smooth(s-k)
 a=rng.standard_normal((n,n),dtype='f')
 a=a[:,k]*(1-f)+a[:,k+1]*f
 def slice(y,z):
  return a[k[y:z]]*(1-f[y:z,None])+a[k[y:z]+1]*f[y:z,None]
 return slice
def native():
 base=0xf4b34
 patch=np.full((1024,1024),8,dtype='u1')
 for slot in range(32):
  h=rom[base+slot*7:base+slot*7+7].ravel().astype(int)
  verts=[]
  for i,num in zip([0,1,3,4],h[[6,7,9,10]]):
   pos=(h[2]*65536+h[i])*3
   for _ in range(num):
    a=rom.ravel()[pos:pos+35].view('<i2')
    typ=a[0]&255
    if typ in (4,14,36,46):v=a[3:21].reshape(3,6);pos+=24
    elif typ in (0x86,0x96,0xb6,0xc6):v=np.vstack((a[3:9],v[0],v[2]));pos+=12
    else:raise ValueError(typ)
    verts.append(v)
  p=np.vstack(verts)
  X=1400-400*(slot%8)
  Z=-1200+800*(slot//8)-(120 if slot==24 else 0)
  # Fit affine UV of the old strip, then discard its repetitions and pixel grid.
  T=np.linalg.lstsq(np.c_[p[:,0],p[:,2],np.ones(len(p))],p[:,4:6]/32,rcond=None)[0]
  y=(7-slot%8)*128;x=(slot//8)*256
  i,j=np.mgrid[y:y+128,x:x+256]
  s,t=(np.stack(((i+.5)*3.125-1600-X,(j+.5)*3.125-1600-Z,np.ones_like(i)),axis=-1)@T).astype('i').transpose(2,0,1)
  patch[y:y+128,x:x+256]=page[s,t]
 light=np.array([86,86,86,94,102,110,118,146,130,138,142,146,146,146,150,154],dtype='f')
 return blur((light[patch]-86)/60,9,3)

def cracks():
 # Subsurface pressure cracks, long tapers, hairline forks and tiny trapped air pockets.
 lines=np.zeros((W,W),'f')
 def line(x,y,a,dist,w,opacity,depth):
  heading=a
  while dist>0:
   step=min(dist,rng.uniform(6,31))
   a+=rng.normal(0,.18)+.20*(heading-a)
   dx,dy=np.cos(a),np.sin(a)
   endx,endy=x+dx*step,y+dy*step
   i=max(0,int(min(x,endx))-4); j=max(0,int(min(y,endy))-4)
   s=min(W,int(max(x,endx))+5);t=min(W,int(max(y,endy))+5)
   if i>=s or j>=t:break
   rx=np.arange(i,s,dtype='f')-x
   ry=np.arange(j,t,dtype='f')[:,None]-y
   along=np.clip(rx*dx+ry*dy,0,step)
   val=np.exp(-((rx-dx*along)**2+(ry-dy*along)**2)/(w*w))*opacity*min(1,dist/46)
   lines[j:t,i:s]=np.maximum(lines[j:t,i:s],val)
   if depth and rng.random()<.105:
    line(x,y,a+rng.choice([-1,1])*rng.uniform(.46,1.42),rng.uniform(28,dist*.52+28),w*.66,opacity*.75,depth-1)
   x,y=endx,endy
   dist-=step
 for k in range(94):
  line(*rng.uniform(0,W,2),rng.uniform(-3.14,3.14),rng.uniform(95,735),rng.uniform(.53,1.55),rng.uniform(.45,1),2)
 for k in range(2400):
  center=rng.uniform(0,W,2)
  for x,y in (center+rng.normal(0,10,(rng.integers(3,16),2))).astype(int):
   if min(x,y)<6 or max(x,y)>=W-6:continue
   r=rng.uniform(.5,2.5)
   yy,xx=np.ogrid[-4:5,-4:5]
   v=np.exp(-((xx**2+yy**2)/r**2))*(.53+.25*yy/r)
   lines[y-4:y+5,x-4:x+5]+=v
 return .82*lines+.77*blur(lines,2,1)+.45*blur(lines,7,1)
def bake():
 base=native()
 fissure=cracks()
 octaves=[field(s) for s in [331,167,89,45,23,11,5,2]]
 def byte(t):return np.uint8(np.clip(t*255+.5,0,255))
 with open(sys.argv[2],'wb') as file:
  file.write(b'SS64ICE1')
  u=(np.arange(W,dtype='f')+.5)*(WIDTH/W)-1620
  for row in range(0,W,128):
   x=u[row:row+128,None];z=u[None,:]
   a,b,c,d,e,f,g,h=[layer(row,row+128) for layer in octaves]
   grain=rand(128,W)-.5
   edge=np.maximum(abs(x),abs(z))
   # Break up the broad native contours without transferring their UV seams.
   i=np.clip((x+1600+28*a+13*c+6*d+2*f)*.32,0,1023).astype('i')
   j=np.clip((z+1600+28*b+15*d+6*e+2*g)*.32,0,1023).astype('i')
   old=base[i,j]
   rim=smooth((np.sqrt(x*x+z*z)-1020)/540)
   cov=.86*old+.10*a+.073*b+.057*c+.039*d+.028*e+.14*rim
   flake=cov+.036*f+.033*g+.027*h+.16*grain
   mask=smooth((flake-.286)/.219)
   thick=smooth((cov-.346)/.33)
   # Wind-formed mounds, solid geometry. The central belt is only ankle deep.
   bank=np.clip(10+2.45*a+2.13*b+1.62*c+.96*d+.43*e,4,18)+rim*(22+6*a+3*c)
   ht=thick*np.maximum(3,bank)+smooth((cov-.29)/.18)*(.34*f+.12*g)
   ht*=1-smooth((edge-1490)/105)
   # Diffuse ice strata and snow grain. Separate channel for under-ice detail.
   rough=.49+.074*a+.072*b+.066*c+.045*d+.043*e+.038*f+.045*g+.048*h+.24*grain
   vein=fissure[row:row+128]+.088*np.maximum(g+.5*h+.5*f-1.1,0)**2
   file.write(np.stack([byte(rough),byte(mask),byte(vein),byte(ht/56)],-1).tobytes())
if __name__=='__main__':bake()
