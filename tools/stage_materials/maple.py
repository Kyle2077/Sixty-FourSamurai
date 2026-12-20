"""Whole-stage material data and a fixed, folded maple leaf mesh. Local ROM is used for distribution only."""
import sys,struct
from pathlib import Path
import numpy as np
root=Path(sys.argv[1])
W=4096
WIDTH=4260
# The playable floor consists of 4 columns along Z, 8 rows along X.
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
 base=0xe9fa8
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
  X=-1400+400*(slot%8)
  Z=1200-800*(slot//8)+(120 if slot==24 else 0)
  # Fit affine UV of the old strip, then discard its repetitions and pixel grid.
  T=np.linalg.lstsq(np.c_[p[:,0],p[:,2],np.ones(len(p))],p[:,4:6]/32,rcond=None)[0]
  y=(slot%8)*128;x=(3-slot//8)*256
  i,j=np.mgrid[y:y+128,x:x+256]
  s,t=(np.stack(((i+.5)*3.125-1600-X,(j+.5)*3.125-1600-Z,np.ones_like(i)),axis=-1)@T).astype('i').transpose(2,0,1)
  patch[y:y+128,x:x+256]=page[s,t]
 green=np.array([.5,.4,.02,.03,.09,.15,.33,.74,.56,.88,.96,1,.96,.93,.91,.91],dtype='f')[patch]
 return blur(green,7,3),blur((patch>=14).astype('f'),5,2)
def scatter(moss,old):
 # Several scales of clustering. Preserve open lanes and the original solitary leaf sites.
 z,x=rand(2,15500)*3100-1550
 y=((x+1600)/3.125).astype(int);u=((z+1600)/3.125).astype(int)
 n=field(172)(0,W)[((x+1620)*W/3240).astype(int),((z+1620)*W/3240).astype(int)]
 m=moss[y,u]
 amount=.024+.27*(1-m)**2+np.minimum(.25,old[y,u]*1.3)+.1*(np.maximum(n,0))**2
 ids=rand(len(x))<amount
 x=x[ids];z=z[ids]
 # Small windrows of overlapping blades with brighter, loose edges.
 cluster=rand(len(x))<.14
 bins=np.repeat(np.where(cluster)[0],rng.integers(2,6,cluster.sum()))
 x=np.r_[x,x[bins]+rng.normal(0,24,len(bins))]
 z=np.r_[z,z[bins]+rng.normal(0,34,len(bins))]
 valid=(np.abs(x)<1545)&(np.abs(z)<1545)&((x>-1175)|(z>-1330))
 x=x[valid];z=z[valid]
 # The hedge can break, revealing a narrow extra field before the cliff.
 edge=np.random.default_rng(64234)
 x=np.r_[x,edge.uniform(-1540,1540,288)]
 z=np.r_[z,edge.uniform(1540,1965,288)]
 N=len(x)
 a=rand(N)*np.pi*2
 length=13+19*rand(N)**1.25
 stretch=.78+rand(N)*.38
 tint=rand(N)
 # Fan built from seven lobes with individually folded midribs. One narrow petiole.
 az=np.deg2rad(np.array([-113,-78,-40,0,40,78,113]))
 proportion=np.array([.48,.75,.91,1,.91,.75,.48])
 edges=[];idx=[]
 for l in range(7):
  k=1+len(edges)
  for angle,R,vein in [(-.49,.325,0),(-.37,.63,.65),(-.21,.56,.45),(0,1,0),(.21,.56,.45),(.37,.63,.65)]:
   edges.append((az[l]+angle*.67,R*proportion[l],vein))
  for j in range(6):idx.append([0,k+j,k+j+1])
 edges.append((2.31,.12,0))
 ang,rad,vein=np.array(edges).T
 ang=ang+(.5-rand(N,1))*.17+(.5-rand(N,len(rad)))*.065
 rad=rad*(.85+.27*rand(N,len(rad)))
 U=np.c_[np.zeros(N),np.sin(ang)*rad*stretch[:,None],np.tile([-.019,.019,.04,.015],(N,1))]
 V=np.c_[np.zeros(N),np.cos(ang)*rad,np.tile([.05,.05,-.56,-.56],(N,1))]
 k=U.shape[1]-4
 idx.extend([[k,k+1,k+2],[k,k+2,k+3]])
 R=np.hypot(U,V);s=np.sin(a[:,None]);c=np.cos(a[:,None])
 dx=(c*U-s*V)*length[:,None];dz=(s*U+c*V)*length[:,None]
 fold=(rand(N,1)-.48)*.48
 slope=(rand(N,1)-.5)*.24
 lift=(.018+.23*rand(N,1)**1.4)*R**2
 H=(lift+fold*U**2+slope*V+.04*np.sin(U*10+V*6)+.07*rand(*U.shape)*R)*length[:,None]
 H-=H.min(1,keepdims=True)
 H+=1.15+rand(N,1)**3*1.45
 tile=(3-((z+1600)//800))*8+(x+1600)//400
 tile=np.where(z>=1600,32+(x+1600)//800,tile)
 rx=x-(-1400+400*(tile%8))
 rz=z-(1200-800*(tile//8)+120*(tile==24))
 rx=np.where(tile>=32,x-(-1200+800*(tile-32)),rx)
 rz=np.where(tile>=32,z-1800,rz)
 hue=np.array([[.45,.082,.028],[.68,.089,.018],[.87,.155,.022],[.91,.285,.031],[.94,.46,.045],[.92,.62,.145],[.52,.215,.052],[.37,.105,.032]])
 col=hue[rng.choice(len(hue),N,p=[.14,.22,.17,.16,.115,.065,.075,.055])]
 col=col*(.78+.33*tint[:,None])
 co=col[:,None,:]*(.72+.33*R[:,:,None]+rand(*U.shape,1)*.19)
 co[:,:,1]+=np.maximum(0,R-.54)*.13
 co[:,-4:]=col[:,None,:]*[.63,.76,.4]
 # Radial veins and one brighter half of each ridge.
 shine=np.tile(np.array([.78,1.07,.93,1.26,.85,.84]),7)
 co[:,1:43]*=shine[None,:,None]
 du=2*fold*U+.26*np.cos(U*10+V*6)+U*.32
 dv=slope+.14*np.cos(U*10+V*6)+V*.35
 vb=np.zeros((*U.shape,16),dtype='<f4')
 vb[:,:,0]=rx[:,None]+dx;vb[:,:,1]=H;vb[:,:,2]=rz[:,None]+dz;vb[:,:,3]=tile[:,None]
 vb[:,:,4:7]=co;vb[:,:,7]=R
 vb[:,:,8]=-c*du+s*dv;vb[:,:,9]=1;vb[:,:,10]=-s*du-c*dv;vb[:,:,11]=29
 ib=np.asarray(idx,dtype='u4')[None,:,:]+np.arange(N,dtype='u4')[:,None,None]*U.shape[1]
 with open('maple.leaves','wb') as f:
  f.write(struct.pack('<8sII',b'SS64LEF1',N*U.shape[1],ib.size))
  vb.tofile(f);ib.tofile(f)
 print(N,'leaves',ib.size//3,'triangles',flush=True)
 # Soft contact occlusion, sampled only when the matching mesh is displayed.
 shadow=np.zeros((W,W),dtype='f')
 for X,Z,ang,L,scale in zip(x,z,a,length,stretch):
  cs,sn=np.cos(ang),np.sin(ang)
  row=int((X+1620)*W/3240+L*.17*cs+1);col=int((Z+1620)*W/WIDTH-L*.13*sn+1)
  limit=int(L*1.6)
  v=np.arange(-limit,limit,dtype='f')[:,None];u=v.T*(WIDTH/3240)
  d=((v*sn+u*cs)/(L*scale*.76))**2+((v*cs-u*sn)/(L*.73))**2
  shadow[row-limit:row+limit,col-limit:col+limit]+=np.maximum(0,1-.53*d)**1.8
 return np.minimum(.78,shadow*.81)
def bake():
 moss,old=native()
 shadow=scatter(moss,old)
 layers=[field(q) for q in [330,148,67,30,14,7,3.3,1.7]]
 # Shallow twigs, dark torn litter and straw on the forest floor.
 duff=np.zeros((W,W),dtype='f')
 for count,lo,hi in [(26000,2,8),(3000,8,21),(420,24,57)]:
  for i in range(count):
   y,x=rng.integers(68,W-68,2);r=int(rng.integers(lo,hi))
   a=rng.uniform(0,6.2832);cs,sn=np.cos(a),np.sin(a)
   w=rng.uniform(.5,1.8) if r>=20 else rng.uniform(.6,3.4)
   yy=np.arange(-r,r,dtype='f')[:,None];xx=yy.T
   t=(xx*cs+yy*sn)/r
   f=(xx*sn-yy*cs+(.24*r*t*t if r>14 else 0))/w
   duff[y-r:y+r,x-r:x+r]+=np.clip(1-abs(f)-t*t*.7,0,1)*rng.uniform(-.26,.32)
 with open('maple.ground','wb') as out:
  out.write(b'SS64MPL1')
  for lo in range(0,W,128):
   hi=lo+128;r=slice(lo,hi)
   a,b,c,d,e,f,g,h=[q(lo,hi) for q in layers]
   y,x=np.ogrid[lo:hi,:W]
   Y=((y*3240/W-20+14*c+5*e+2*h)/3.125).astype('i').clip(0,1023)
   Z=x*WIDTH/W-1620
   warped=Z+13*d+6*f+2*g
   X=((1600+np.minimum(warped,3200-warped))/3.125).astype('i').clip(0,1023)
   green=smooth((moss[Y,X]-.08)*1.18+.13*c+.09*d+.072*e+.062*f+.044*h)
   amount=smooth((Z-1560)/125)
   green=green*(1-amount)+amount*smooth(.78+.23*b+.15*c+.089*e+.078*g)
   grain=rng.standard_normal(a.shape,dtype='f')
   tips=smooth((.53*f+.64*g+.42*h+.39*grain-.83)*1.2)
   dim=.52+.042*a+.044*b+.036*c+.031*d+.032*e+.035*f+.037*g+.037*h+.033*grain
   litter=duff[r]*(1-.54*green)
   value=dim+.123*tips+litter-.027*green
   relief=.47+.05*b+.053*c+.047*d+.038*e+.036*f+.031*g+.021*h+.013*grain+.069*tips+.57*litter
   tex=np.stack([value,green,shadow[r],relief],axis=-1)
   out.write((np.clip(tex,0,1)*255+.5).astype('u1').tobytes())
def write_origins():
 with open('maple.leaves','rb') as f:
  tag,n,i=struct.unpack('<8sII',f.read(16))
  assert tag==b'SS64LEF1' and n%48==0
  v=np.fromfile(f,dtype='<f4',count=n*16).reshape(-1,48,16)
  c=v[:,0,:4].copy()
  slot=c[:,3]
  x=c[:,0]+np.where(slot<32,-1400+400*(slot%8),-1200+800*(slot-32))
  z=c[:,2]+np.where(slot<32,1200-800*(slot//8)+120*(slot==24),1800)
  rad=np.linalg.norm(v[:,:,:3]-c[:,None,:3],axis=-1).max(1)
  data=np.stack([x,z,c[:,1],rad],axis=-1)
  Path('maple_origins.h').write_text('// Local positions derived from the 48 vertices per leaf in the static trial.\n'+'\n'.join('{%.5ff,%.5ff,%.5ff,%.5ff},'%tuple(t) for t in data))
  print(len(x),min(rad),max(rad))
if __name__=='__main__':
 bake()
 write_origins()
