"""Bake the entire bridge into one linear R8G8B8A8 material field.
R = wood tone + cavity, GB = slopes, A = roughness. Units are SS64 stage units.
No title graphics or colors in the file. The GPU evaluates lighting and palette."""
import numpy as np
from pathlib import Path
rng=np.random.default_rng(64197)
W,H=4096,2048
field=np.zeros((H,W,4),np.float32)
X=(np.arange(W,dtype=np.float32)+.5)*3240/W-1620
Y=((np.arange(H,dtype=np.float32)+.5)*1620/H-810)[:,None]
rand=rng.uniform
def sat(a):return np.clip(a,0.,1.)
def gauss(x):return np.exp(-x*x)
def sm(a):
 a=sat(a);return a*a*(3-2*a)
def line(length,spacing):
 x=np.arange(length,dtype=np.float32)/spacing
 j=x.astype(int);k=sm(x-j).astype(np.float32)
 a=rng.standard_normal(int(x[-1])+2).astype(np.float32)
 return a[j]+(a[j+1]-a[j])*k
def noise(w,xstep,ystep):
 x=np.arange(w,dtype=np.float32)/xstep
 y=np.arange(H,dtype=np.float32)/ystep
 i=x.astype(np.int32);j=y.astype(np.int32)
 t=sm(x-i).astype(np.float32);s=sm(y-j)[:,None].astype(np.float32)
 a=rng.standard_normal((j[-1]+2,i[-1]+2)).astype(np.float32)
 b=a[:,i]*(1-t)+a[:,i+1]*t
 return b[j]*(1-s)+b[j+1]*s
widths=rand(.84,1.16,28)
edges=np.r_[0,np.cumsum(widths)]/sum(widths)*3210-1605
borders=[e+1.05*line(H,178)+.45*line(H,22)+.14*line(H,3) for e in edges]
for i,(a,b) in enumerate(zip(edges,edges[1:])):
 ix=np.where((X>a-10)&(X<b+10))[0];w=len(ix)
 mid=(a+b)/2; x=X[ix][None,:]-mid;y=Y
 dL=x+mid-borders[i][:,None];dR=borders[i+1][:,None]-mid-x
 d=np.minimum(dL,dR)
 g=noise(w,54,183);long=noise(w,17,307); small=noise(w,4,45);fine=noise(w,1.35,14)
 f=x+g*3.7+long*1.25+small*.46+fine*.16+line(H,365)[:,None]*3
 knots=np.zeros_like(f);incise=np.zeros_like(f)
 # Grain diverts to both sides of each elliptical knot.
 for yy in rand(-735,735,rng.integers(3,6)):
  size=rand(3.1,9.6);dx=x-rand(-.34,.34)*(b-a)
  dy=(y-yy+dx*rand(-.38,.38))/rand(1.4,2.5)
  r=np.sqrt((dx+.3*small)**2+dy*dy)/size
  f-=dx*.87*gauss(r/2.4)
  ring=gauss((r-1)*6)+.48*gauss((r-1.38)*8)
  knots+=(-.26*gauss(r*1.25)-.19*ring+.065*gauss((r-1.2)*10)+.04*np.sin(13*r)*gauss(r/2))
  incise+=ring*.35+.65*gauss(r*1.4)
 # Curved growth layers with broad alternating early- and latewood.
 radial=np.sqrt((f-rand(-65,65))**2+(y*rand(.038,.086)+rand(-50,50))**2+30)
 phase=radial*rand(.52,.83)+.37*long+.11*small
 lines=(.5+.5*np.cos(phase))**7
 coarse=noise(w,30,65)
 grain=.048*np.sin(phase+.6)-.117*lines+.035*np.sin(phase*2.1)+.045*long+.033*small+.027*fine
 fibers=noise(w,1,5); pits=sat((-fibers-1.18)*.84)
 tone=rand(.455,.60)+.037*g+.027*coarse+grain+knots+.019*fibers-.065*pits
 # Bleached central wear and dark ends under the side cords.
 tone+=.033*gauss(y/340)-.086*sm((abs(y)-480)/320)
 height=.18*small+.086*fine-.15*lines-.07*pits-.54*incise+.28*long
 rough=.64+.09*g+.058*coarse-.11*gauss(y/335)+.11*lines+.09*incise
 # Tapered splits running into the boards from the ends, hairline wear in the centre.
 for j in range(12):
  end=j<6
  yy=rand(620,815)*(1 if j%2 else -1) if end else rand(-680,680)
  reach=rand(55,250) if end else rand(26,130)
  track=rand(-.45,.45)*(b-a)+line(H,76)[:,None]*1.3+line(H,14)[:,None]*.4+(y-yy)*rand(-.025,.025)
  span=sm(1-abs(y-yy)/reach)
  dx=x-track+.15*small
  width=rand(.55,1.66)*span+.15
  cut=gauss(dx/width)*span
  tone+=-.31*cut+.089*gauss((dx-width*1.45)/.64)*span
  height-=.77*cut
 # Irregular recessed joint with narrow chipped chamfer on both sides.
 edge=d-(1.42+.38*small+.34*coarse+.18*fibers)
 occlusion=sm((edge+.35)/5)
 tone=tone*(.28+.72*occlusion)+.158*gauss((edge-3.8)/1.43)+.035*gauss((edge-7)/3)
 height-=2.62*(1-sm((edge+.36)/5.2))
 rough-=.19*gauss((edge-4)/2.8)
 darkgap=.042+.012*coarse+.015*fine
 tone=darkgap+(tone-darkgap)*sm((edge+.6)/1.65)
 # Recessed iron fasteners, one pair at each bearer, visible on the far side.
 for sign in (-1,1):
  for fx in (-.265,.265):
   dx=x-(b-a)*fx-rand(-2.4,2.4);dy=y-sign*rand(632,647)
   r=np.sqrt(dx*dx+dy*dy)+.19*fibers
   hole=sm((8-r)/3.8);cap=sm((5.1-r)/1.7)
   tone=tone*(1-.88*hole)+cap*(.145+.024*small+.05*gauss((r-2.9)/1.3))-.086*gauss(r/13)
   height+=-1.85*hole+1.65*cap+.44*gauss(r/3.6)
   rough=rough*(1-cap)+.31*cap
 sel=(dL>=0)&(dR>0)
 values=np.stack((tone,height,rough),axis=2)
 for ch in range(3):field[:,ix,ch]=np.where(sel,values[:,:,ch],field[:,ix,ch])
dy,dx=np.gradient(field[:,:,1],1620/H,3240/W)
field[:,:,3]=np.clip(field[:,:,2],.18,1)
field[:,:,1]=.5-.49*np.tanh(dx*1.2)
field[:,:,2]=.5-.49*np.tanh(dy*1.2)
print(field[:,:,0].mean(),field[:,:,0].std())
file=Path.cwd()/'bridge.wood'
with file.open('wb') as fp:
 fp.write(b'SS64OAK1')
 np.rint(sat(field)*255).astype('u1').tofile(fp)
print(file,file.stat().st_size)
