"""Build haoh.d3m locally from the HD model and a matching native pose dump.
Requires numpy. No game data is stored in Git.
"""
from pathlib import Path
import argparse
import struct
import numpy as np

def unit(a):
    return a / np.maximum(1e-9, np.linalg.norm(a,axis=-1,keepdims=True))

def head(dump):
    lines=dump.with_suffix('.parts').read_text().splitlines()
    row=next(line.split() for line in lines if 'rom 130BC3 ' in line)
    inv=np.linalg.inv(np.array(row[9:25],float).reshape(4,4))
    xyz,uv=[],[]
    active=False
    for line in dump.with_suffix('.obj').read_text().splitlines():
        if line.startswith('g '):
            if active: break
            active=line.endswith('rom130BC3')
        if not active: continue
        if line.startswith('v '): xyz.append(list(map(float,line.split()[1:])))
        if line.startswith('vt '): uv.append(list(map(float,line.split()[1:])))
    assert len(xyz)==len(uv) and xyz and len(xyz)%3==0
    p=np.rint((np.c_[xyz,np.ones(len(xyz))] @ inv)[:,:3]*32768)
    assert abs(p).max()<=80
    tri=p.reshape(-1,3,3)
    n=unit(np.cross(tri[:,2]-tri[:,0],tri[:,1]-tri[:,0])).repeat(3,axis=0)
    tex=np.array(uv)*[1024,-1024]+[0,1024]
    return np.c_[p,np.full(len(p),8),n,tex,p],np.arange(len(p))

def sculpt(v,idx):
    # Weld coincident normals within each material. Preserve hard edges and hair.
    pos,inv=np.unique(v[:,:4].round(2),axis=0,return_inverse=True)
    inv=inv.ravel()
    n=unit(v[:,4:7])
    nn=np.zeros((len(pos),3))
    np.add.at(nn,inv,n)
    nn=unit(nn)
    x=inv[idx]
    y=np.roll(x.reshape(-1,3),1,axis=1).ravel()
    for _ in range(5):
        w=np.clip((np.sum(nn[x]*nn[y],axis=1,keepdims=True)+.05)*1.5,0,1)
        acc=np.zeros_like(nn)
        np.add.at(acc,x,w*nn[y])
        np.add.at(acc,y,w*nn[x])
        nn=unit(3*nn+acc)
    mix=np.where(v[:,3:4]==21,.18,np.where(v[:,3:4]==22,.38,.8))
    v[:,4:7]=unit((1-mix)*n+mix*nn[inv])
    leg=v[:,3]==22
    x,h,z=v[leg,:3].T
    radial=unit(np.c_[x+2-h*.054,np.full(len(h),4.),z])
    n=v[leg,4:7]
    n[np.sum(n*radial,axis=1)<0]*=-1
    v[leg,4:7]=unit(.90*radial+.10*n)

def build(folder,dump):
    blocks={}
    with (folder/'haoh.hdm').open('rb') as f:
        magic,count=struct.unpack('<8sI',f.read(12))
        assert magic==b'SS64HD01' and count==20
        for _ in range(count):
            key,n,t=struct.unpack('<III',f.read(12))
            v=np.fromfile(f,'<f4',n*12).reshape(n,12).astype(float)
            blocks[key]=(v,np.fromfile(f,'<u4',t))
    assert 0x130bc3 not in blocks
    blocks[0x130bc3]=head(dump)
    with (folder/'haoh.d3m').open('wb') as f:
        f.write(struct.pack('<8sI',b'SS64D301',len(blocks)))
        for k,(v,idx) in sorted(blocks.items()):
            sculpt(v,idx)
            assert np.isfinite(v).all()
            f.write(struct.pack('<III',k,len(v),len(idx)))
            v.astype('<f4').tofile(f)
            idx.astype('<u4').tofile(f)
    print('D3 mesh blocks',len(blocks),'face triangles',len(blocks[0x130bc3][1])//3)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('dump',type=Path)
    args=p.parse_args()
    build(args.folder,args.dump)
