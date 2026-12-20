"""Body, alternate grip and drawn weapon packets from the local installation.
Face variants use the studio's approved neutral mesh in cast_draw.h."""
import numpy as np
import shiki
def extend(r,who):
    page=12 if who=='y' else 13 if who=='r' else 3
    ids={
      # Hanma's fists and the oversized arm keep their native pivots.
      'y':[*range(0x8dc,0x97d,7),0x9ae,0x9b5],
      'r':[*range(0xc7f,0xd12,7),*range(0xd19,0xd51,7),*range(0xd74,0xdb3,7)],
      'o':[*range(0x715,0x793,7),*range(0x79a,0x7e0,7),*range(0x803,0x81f,7),
           *range(0x826,0x83b,7),0x85e,0x865,0x86c,0x88f,0x8ce,0x8d5,0x5be,0x5c5],
      'k':[*range(0x54e,0x5fd,7),*range(0x620,0x658,7),*range(0x690,0x6d6,7),0x707,0x70e]
    }[who]
    assert set(r.blocks)<=set(ids)
    for k in ids:
        p,uv=shiki.read(r.root,k,page)
        if k in r.blocks:
            assert np.array_equal(p,r.blocks[k][0]) and np.allclose(uv,r.blocks[k][1],atol=.001),hex(k)
            continue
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
