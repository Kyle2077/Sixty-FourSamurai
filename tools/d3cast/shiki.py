"""Read the alternate grips used between the sampled Shiki III poses."""
import numpy as np
from functools import lru_cache
@lru_cache(None)
def data(base):
    return np.concatenate([np.column_stack([np.fromfile(base/'roms/sams64'/('002-vt0%da.%d'%(i,16+i)),'<u2') for i in g]) for g in ([1,2,3],[4,5,6])]).ravel()
def read(base,k,page=12):
    rom=data(base)
    h=rom[(0x131000+k)*3:(0x131000+k)*3+21].astype(int)
    rows=[]
    for i in (0,1,3,4):
        p=(h[2]*65536+h[i])*3
        for _ in range(h[i+6]):
            typ,mat=map(int,rom[p:p+2])
            assert mat&15==page and typ in (4,14,36,46,5,15,135,151,215,199,134,150,182,198,214)
            count=1 if typ>=128 else 3
            stride=9 if typ in (5,15,135,151,215,199) else 6
            v=rom[p+3:p+3+count*stride].reshape(count,stride)[:,:6]
            if count==1:v=np.vstack((v,rows[-1][[0,2]]))
            rows.append(v)
            p+=6+count*stride
    v=np.vstack(rows)
    return v[:,:3].view('<i2').astype(float),v[:,[5,4]].astype(float)/32.
def extend(r):
    for k in (0xa10,0xa2c,0xaa3,0xad4):
        p,uv=read(r.root,k)
        assert np.array_equal(p,r.blocks[k][0]) and np.allclose(uv,r.blocks[k][1],atol=.001)
    for k in [0xa33,*range(0xa56,0xa80,7),0xab1,0xabf]:
        p,uv=read(r.root,k)
        a,b,c=p.reshape(-1,3,3).transpose(1,0,2)
        n=r.unit(np.cross(c-a,b-a)).repeat(3,axis=0)
        pts,ix=np.unique(p,axis=0,return_inverse=True)
        ix=ix.ravel()
        x,y=ix,np.roll(ix.reshape(-1,3),1,axis=1).ravel()
        ns=np.zeros_like(pts);np.add.at(ns,ix,n);ns=r.unit(ns)
        for _ in range(3):
            w=np.clip((np.sum(ns[x]*ns[y],axis=1,keepdims=True)+.06)*1.4,0,1)
            acc=np.zeros_like(ns);np.add.at(acc,x,w*ns[y]);np.add.at(acc,y,w*ns[x])
            ns=r.unit(6*ns+acc)
        r.blocks[k]=p,uv,n,ns[ix]
