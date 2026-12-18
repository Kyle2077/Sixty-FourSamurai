"""Firefly Night material bake. Independent scalar response for stone, loam,
and foliage, with joint occlusion and a continuous relief field in A."""
import numpy as np
from pathlib import Path
from time import perf_counter
rng=np.random.default_rng(640218)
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
 u=x/109+26;v=y/82+26
 a=np.floor(u).astype('i');b=np.floor(v).astype('i')
 f=(u-a).astype('f');g=(v-b).astype('f')
 best=np.full_like(f,5.);second=best.copy();idx=np.zeros_like(a)
 for i in (-1,0,1):
  for j in (-1,0,1):
   r=cells[b+j,a+i,0];s=cells[b+j,a+i,1]
   dx=f-i-.5-(r-.5)*.71
   dy=g-j-.5-(s-.5)*.63
   d=dx*dx+dy*dy
   second=np.minimum(second,np.maximum(best,d))
   idx=np.where(d<best,(b+j)*80+(a+i),idx)
   best=np.minimum(best,d)
 return 40*(np.sqrt(second)-np.sqrt(best)),cells.reshape(-1,6)[idx]
field=np.empty((W,W,4),dtype='f')
for lo in range(0,W,128):
 hi=lo+128;Y=axis[lo:hi,None]
 a,b,c,d,e,f=[t(lo,hi) for t in layers]
 r=rng.standard_normal(a.shape,dtype='f')
 xx=X+2.05*c+.96*d+.52*e+.21*f+1.6*b
 yy=Y+2.3*c-.84*d+.46*e+.2*f+2.2*a
 # The original gate path and the crossing, in game coordinates.
 left=xx+800
 lip=800-yy
 notch=np.minimum(xx,-yy)
 inside=np.minimum(np.minimum(left,lip),-notch)
 # Signed distance varies smoothly along the two adjoining shoulders.
 border=np.minimum(np.minimum(X+800,800-Y),np.maximum(-X,Y))
 dist,seed=tile(xx,yy)
 along=np.where((left<lip)&(left<-notch),yy,np.where((lip<-notch)|(xx>-yy),xx,yy))
 course=along+2*c+1.2*e+7*a
 joint=np.abs((course+62)%123-61.5)
 edge=np.minimum(inside,39-inside)
 band=inside<39
 dist=np.where(band,np.minimum(edge,joint),np.minimum(dist,inside-39))
 dist-=.48*f+.25*r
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
 variation=np.where(band,.037*np.sin(np.floor((course+62)/123)*21.7)+.045,(seed[:,:,2]-.5)*.185)
 face=.608+variation+mottled+.05*vein-.19*fracture+.069*mineral-.06*chips
 stone=face*(.26+.74*chip)+.057*ridge
 stoneH=.56+.078*variation+.295*mottled+.04*seed[:,:,3]*~band+.045*mineral-.036*chips-.10*fracture-.35*(1-chip)
 # Soil and a broken border, with islands of moss running into the joints.
 footpath=sm((inside-2+1.9*d+1.4*e+.7*f)/3.7)
 packed=.622+.050*a+.039*b+.049*c+.036*d+.056*e+.058*f+.042*r
 gravel=sm((e+.59*f+.27*r-1.31)*2.3)
 fleck=sm((f+.51*r-1.33)*2)
 packed+=.108*gravel+.118*fleck
 soilH=.22+.035*b+.026*c+.020*d+.017*e+.019*f+.012*r+.112*gravel+.071*fleck
 packed*=1-.34*bell((inside-1)/9)
 # Draw grass into sheltered corners and wear it away into the open court.
 margin=np.minimum(-border,1600-np.maximum(abs(X),abs(Y)))
 bed=115+46*a+34*b+21*c+13*d+7*e+7*f+3*r
 grass=sm((bed-margin+7)/26)
 grass*=.46+.54*sm((17-inside)/15)
 grass=np.maximum(grass,sm((.73*a+.70*b+.55*c+.4*d+.14*f-1.40)*2.0))
 moss=sm((.54*a+.48*b+.34*c+.26*e+.19*f+.095*r+.64*bell(inside/65)-.29)*2.3)
 moss*=sm((5.9+2.2*d+1.6*e-dist)/4.7)
 grass=np.where(inside>4,moss,np.maximum(grass,sm((3.7-dist)/6)*moss))
 grass*=1-sm((inside+6)/10)*sm((dist+1)/6)
 grass=sat(grass)
 tuft=.511+.073*a+.077*c+.089*d+.091*e+.092*f+.054*r
 tuft*=1-.34*bell((dist-1.)/4)*sm((inside+6)/10)
 h=footpath*stoneH+(1-footpath)*soilH
 z=field[lo:hi]
 z[:,:,0]=stone*footpath*(1-grass)
 z[:,:,1]=packed*(1-footpath)*(1-grass)
 z[:,:,2]=grass*tuft
 z[:,:,3]=h+grass*(.064+.031*e+.04*f+.02*r)
# Low pebbles in the earth along the path. Small stones share the stone
# palette but are stained by the soil. Clustered foliage blades overhang them.
rand=rng.uniform
for _ in range(12500):
 cx,cy=rng.integers(15,W-16,2)
 if field[cy,cx,1]<.24:continue
 rx=rand(1.1,5.8);ry=rx*rand(.45,1.16)
 k=int(max(rx,ry)*1.8+1)
 yy,xx=np.ogrid[-k:k+1,-k:k+1]
 u=(xx+yy*rand(-.45,.45))/rx;v=yy/ry
 dist=u*u+v*v
 w=sm((1.23-dist)*2.6)
 patch=field[cy-k:cy+k+1,cx-k:cx+k+1]
 tone=rand(.29,.79)-.085*u-.075*v
 patch[:,:,:3]*=(1-.53*bell((dist-1.15)/.82))[:,:,None]
 patch[:,:,:3]=patch[:,:,:3]*(1-w[:,:,None])+(w*tone)[:,:,None]*np.array([.78,.22,0])
 patch[:,:,3]+=w*.135
# Short tapered blades with coherent clumps. Rasterize scalar material
# weights (not RGB) so grass color continues to come from the game.
yi,xi=np.where(field[:,:,2]>.22)
sel=rng.integers(0,len(yi),size=63000)
cx=xi[sel];cy=yi[sel]
for _ in range(5):
 length=rand(3,17,len(cx))
 angle=rand(-2.8,2.8,len(cx)); tilt=rand(-4,4,len(cx))
 value=rand(.36,.94,len(cx))
 for t in np.linspace(0,1,14):
  i=np.clip(np.rint(cx+t*np.sin(angle)*length+tilt*t*t).astype(int),0,W-1)
  j=np.clip(np.rint(cy+t*np.cos(angle)*length-2*t).astype(int),0,W-1)
  alpha=.90-.47*t
  field[j,i,:2]*=1-alpha
  field[j,i,2]=field[j,i,2]*(1-alpha)+alpha*value*(.65+.47*t)
  field[j,i,3]+=alpha*.024
dst=Path.cwd()/'firefly.ground'
with dst.open('wb') as fp:
 fp.write(b'SS64YRD1')
 np.rint(sat(field)*255).astype('u1').tofile(fp)
print('Firefly material',dst.stat().st_size,'bytes in',round(perf_counter()-t0,1),'seconds')
