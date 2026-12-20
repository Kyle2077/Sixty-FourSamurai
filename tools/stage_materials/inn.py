"""Bake one non-repeating material for the whole outdoor inn. NumPy only.
R reflectance, G mineral coverage, B compacted sand, A relief. Coordinates
are in stage units, corresponding to the stage-space UV mapping in video3d.cpp.
"""
from pathlib import Path
import numpy as np
W=4096
rng=np.random.default_rng(64012026)
def smooth(t):
 t=np.clip(t,0,1);return t*t*(3-2*t)
def rand(size):return rng.random(size,dtype='f')
def grid(sx,sy=None):
 sy=sy or sx
 # A rotated, uneven field of compacted earth. Rows reuse the same samples.
 x=np.arange(W,dtype='f')/sx
 j=x.astype('i');t=smooth(x-j).astype('f')
 g=rng.standard_normal((int(W/sy)+3,int(W/sx)+3),dtype='f')
 lines=g[:,j]*(1-t)+g[:,j+1]*t
 def part(a,b):
  y=np.arange(a,b,dtype='f')[:,None]/sy;i=y.astype('i');f=smooth(y-i).astype('f')
  return lines[i[:,0]]*(1-f)+lines[i[:,0]+1]*f
 return part
def pebbles():
 # Irregular little inclusions, with a dark contact rim and rounded top.
 grit=np.zeros((W,W),dtype='f')
 height=grit.copy();tint=grit.copy()
 for count,minimum,delta in [(58000,1.2,2.8),(8200,3.2,6.7),(680,7,9)]:
  R=int(minimum+delta)+6
  yy,xx=np.mgrid[-R:R+1,-R:R+1].astype('f')
  for start in range(0,count,384):
   n=min(count-start,384)
   def u():return rand((n,1,1))
   x=rng.integers(R,W-R,(n,1,1));y=rng.integers(R,W-R,(n,1,1))
   r=minimum+u()**2*delta
   theta=u()*np.pi
   c=np.cos(theta);s=np.sin(theta)
   a=(xx*c+yy*s)/r;b=(yy*c-xx*s)/(r*(.42+.45*u()))
   d=np.sqrt(a*a+b*b)+.065*np.sin(3.7*a+u()*5)*np.sin(5*b)+.07*b*np.cos(5*a)
   ix=(y+yy.astype('i'),x+xx.astype('i'))
   mask=smooth((1.1-d)*r*1.25)
   dome=np.sqrt(np.maximum(0,1-d*d))
   ring=smooth((1.27-d)*r)*(1-mask)
   light=mask*(.08+.48*u()-.31*u()-.11*a+.07*b)-ring*.31
   np.maximum.at(grit,ix,mask)
   np.add.at(height,ix,(.12+.14*u())*dome-.06*ring)
   np.add.at(tint,ix,light)
 return grit,height,tint
def bake():
 grain,rock,albedo=pebbles()
 fields=[grid(*p) for p in ((387,268),(176,139),(87,52),(37,27),(19,16),(8,7),(4,4),(2.4,2.2),(165,7),(72,3),(115,89))]
 x=(np.arange(W,dtype='f')+.5)*1.125-2024
 # Imprecise edges and broken hairline fissures in dry patches.
 # Six rows of 800 units plus padding, including the far storefront.
 cracks=rng.random((152,125,2),dtype='f')*.84+.08
 with Path('inn.ground').open('wb') as stream:
  stream.write(b'SS64DRT1')
  for lo in range(0,W,128):
   hi=lo+128;row=slice(lo,hi)
   y=(np.arange(lo,hi,dtype='f')[:,None]+.5)*1.25-756
   a,b,c,d,e,f,g,h,rut,scar,shade=[k(lo,hi) for k in fields]
   warp=31*b+15*c+6*d+2*e
   center=1640+92*np.sin(x*.0033)+62*np.cos(x*.0061)+warp
   lane=y-center
   compact=np.exp(-np.square(lane/400))
   coarse=smooth(.34+.42*b-.28*c+.16*d+.41*(1-compact)+.15*e)
   dry=smooth(.27+.52*shade+.16*d+.21*e)
   X=(x+2150+11*c+5*e+1.5*f+.52*g)/40
   Y=(y+860+8*d+3*f+.74*g)/36
   ix=X.astype('i');iy=Y.astype('i')
   m=np.full(X.shape,30,dtype='f');n=m.copy()
   for i in (-1,0,1):
    for j in (-1,0,1):
     rnd=cracks[iy+i,ix+j]
     q=(ix+j-X+rnd[:,:,0])**2+(iy+i-Y+rnd[:,:,1])**2
     n=np.minimum(n,np.maximum(m,q));m=np.minimum(m,q)
   fissure=np.maximum(0,1-23*(np.sqrt(n)-np.sqrt(m))).astype('f')*dry*smooth(.46+.44*f+.15*h)
   # Shallow worn tracks meander and break up instead of tiling.
   scuffs=0
   for off in (-211,-164,90,119,213):
    dev=y-(1660+off+64*np.sin(x*.003+off)+21*np.cos(x*.008+off)+warp*.28)
    scuffs=scuffs+np.exp(-np.square(dev/(5+abs(e)*3)))*smooth(.4+.34*c+.25*d+.16*f)
   strata=compact*(.027*rut+.021*scar-.08*scuffs)
   sand=rng.standard_normal(h.shape,dtype='f')
   gravel=grain[row]*np.clip(.27+.91*coarse+.16*e,0,1)
   spots=smooth((g+.4*h+.25*sand-1.16)*1.45)
   detail=(.037*f+.042*g+.053*h+.059*sand+.075*spots)*(.65+.51*coarse)
   value=.51+.044*a+.052*b+.035*c+.028*d+.031*e+detail+strata+.060*compact-.096*coarse
   value+=albedo[row]*(.33+.79*coarse)-.23*fissure
   relief=.45+.043*b+.031*c+.026*d+.024*e+.026*f+.025*g+.027*h+.018*sand+.065*spots-.121*fissure+.66*strata
   relief+=rock[row]*(.44+.66*coarse)
   mineral=gravel+.2*spots+.06*dry
   dust=.42+.24*compact-.16*coarse+.12*shade+.08*d+.044*e
   field=np.stack((value,mineral,dust,relief),axis=-1)
   stream.write((np.clip(field,0,1)*255+.5).astype('u1').tobytes())
if __name__=='__main__':bake()
