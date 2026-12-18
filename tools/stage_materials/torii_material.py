import numpy as np
from pathlib import Path
from time import perf_counter
rng=np.random.default_rng(640319)
t0=perf_counter()
W=4096
U=3240/W
axis=(np.arange(W,dtype='f')+.5)*U-1620
X=axis[None,:]
def sat(x):return np.clip(x,0,1)
def sm(x):
 t=sat(x);return t*t*(3.-2.*t)
def sq(x):return x*x
def bell(x):return np.exp(-x*x)
def grid(w):return rng.standard_normal((w,w),dtype='f')
def noise(sz):
 l=W/sz
 data=grid(int(l)+2)
 a=np.arange(W,dtype='f')/sz
 j=a.astype('i');t=sm(a-j).astype('f')
 lines=data[:,j]+(data[:,j+1]-data[:,j])*t
 def sample(lo,hi):
  v=j[lo:hi]
  return lines[v]+(lines[v+1]-lines[v])*t[lo:hi,None]
 return sample
layers=[noise(n) for n in (177,74,33,14,5.5,2.6)]
cells=rng.random((80,80,6),dtype='f')
def tile(x,y):
 # Relaxed, slightly elongated paving stones; use the two nearest
 # seeds to obtain the shared boundaries even across mesh changes.
 u=x/144+26;v=y/114+26
 a=np.floor(u).astype('i');b=np.floor(v).astype('i')
 f=(u-a).astype('f');g=(v-b).astype('f')
 best=np.full_like(f,5.);second=best.copy();idx=np.zeros_like(a)
 for i in (-1,0,1):
  for j in (-1,0,1):
   r=cells[b+j,a+i,0];s=cells[b+j,a+i,1]
   dx=f-i-.5-(r-.5)*.86
   dy=g-j-.5-(s-.5)*.82
   d=dx*dx+dy*dy
   second=np.minimum(second,np.maximum(best,d))
   idx=np.where(d<best,(b+j)*80+(a+i),idx)
   best=np.minimum(best,d)
 return 57*(np.sqrt(second)-np.sqrt(best)),cells.reshape(-1,6)[idx]
field=np.empty((W,W,4),dtype='f')
for lo in range(0,W,128):
 hi=lo+128;Y=axis[lo:hi,None]
 a,b,c,d,e,f=[t(lo,hi) for t in layers]
 r=rng.standard_normal(a.shape,dtype='f')
 xx=X+2.05*c+.96*d+.52*e+.21*f+1.6*b
 yy=Y+2.3*c-.84*d+.46*e+.2*f+2.2*a

 # Flagstones extend across the entire terrace. Wider joints toward the cliff.
 xx+=4.4*a+2*d
 yy+=4.7*b-1.6*d
 dist,seed=tile(xx,yy)
 rim=sm((np.maximum(np.maximum(abs(X),abs(Y)),.74*(abs(X)+abs(Y)))-1160+56*a+26*b)/397)
 dist-=.55*f+.23*r+.75*rim
 mottled=.036*a+.031*b+.039*c+.037*d+.041*e+.032*f+.024*r
 mineral=sm((e+.4*f+.25*r-1.36)*1.9)
 vein=sm((.11-np.abs(.77*b+.48*c+.21*d+.063*e))/.1)
 # Sparse tapered hairline fractures confined to individual flagstones.
 fracture=sm((.042-np.abs(c*.53+b+.22*d+.06*e))/.047)*sm((-a+.4*f-.14)*2.4)
 fracture*=sm((dist-1)/3)*sm((23-dist)/16)
 chips=sm((f+.48*r-1.36)*1.8)
 dist-=chips*1.6*sm((8-dist)/5)
 chip=sm((dist-1.35)/4.9)
 ridge=bell((dist-5.)/2.2)

 variation=(seed[:,:,2]-.5)*.168
 face=.656+variation+.87*mottled+.043*vein-.216*fracture+.066*mineral-.057*chips
 stone=face*(.32+.68*chip)+.062*ridge
 h=.58+.10*variation+.31*mottled+.049*seed[:,:,3]+.046*mineral-.036*chips-.12*fracture-.32*(1-chip)
 moss=sm((.59*a+.46*b+.30*c+.21*e+.18*f+.15*r+1.42*rim-.56)*2.2)
 moss*=sm((6.3+3.2*d+2.4*e+15*rim-dist)/5.2)
 moss=np.maximum(moss,sm((rim*1.4+.23*c+.2*e+.11*r-1.04)*2.7))
 z=field[lo:hi]
 z[:,:,0]=stone*(1-moss)*(1-.16*rim)
 z[:,:,1]=.25*(1-chip)*(1-moss)
 z[:,:,2]=moss*(.58+.057*a+.07*c+.095*d+.1*e+.084*f+.072*r)*(.69+.31*chip)
 z[:,:,3]=h+moss*(.078+.026*e+.027*f+.021*r)
dst=Path.cwd()/'torii.ground'
with dst.open('wb') as fp:
 fp.write(b'SS64TOR1')
 np.rint(sat(field)*255).astype('u1').tofile(fp)
print('Torii material',dst.stat().st_size,'bytes in',round(perf_counter()-t0,1),'seconds')
