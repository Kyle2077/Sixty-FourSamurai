"""Bake the user's local final models, preserving per-packet pivots and paint coordinates.
Run in separate Python processes because the local studios all import 'preview'."""
import sys,os,inspect,struct
from pathlib import Path
import numpy as np
who=sys.argv[1]
name={'n':'娜可露露','g':'牙神','u':'橘右京','a':'加尔福特','h':'服部半藏','s':'色','r':'莉姆露露','o':'风间苍月','k':'风间火月','y':'柳生磐马'}[who]
base=Path(os.environ['D3ROOT'])
lab=Path(os.environ['D3LAB'])
sys.path.insert(0,str(base/(name+'静态预览')/'三渲二'))
import preview as r
def extract(func,expr):
    ns=func.__globals__.copy()
    s=inspect.getsource(func)
    s=s[s.index('def '):]
    exec(s[:s.index('return ',s.index('def '))]+'return '+expr,ns)
    return ns[func.__name__]
if who=='g':
    import waist_v2 as a
    source=a.new_source
elif who=='u':
    import chin_clear as a
    source=extract(a.shader.__wrapped__,'s')(2)
    q=a.sculpt(a.pose(0)[0])
    # Extract both rest spaces and weights before applying live matrices.
    fn=inspect.getsource(a.fitted)
    ns=vars(a).copy()
    exec(fn[:fn.index('    f[m,:3]=head')]+'    return f[m],P,(P@R0+t0-g0)@F0.T,w',ns)
    locks,P,move,w=ns['fitted'](q)
    from portrait_mesh import refine
elif who=='n':
    import brow_render as a
    source=extract(a.create.__wrapped__,'code')('native_eye.glsl','native_brow.glsl',True,False)
    q=a.version(a.front(),1)
elif who=='a':
    import gal_face as a
    import dog
    source=extract(a.program.__wrapped__,'code')()
    q=a.reshape(r.pose({0x1ff:(np.eye(3),np.zeros(3))}))[0]
    # Poppy uses a separate texture page but shares Galford's live player palette.
    for i in r.frames:
        f=r.scene(i).with_suffix('.parts')
        mats={}
        for line in f.read_text().splitlines():
            t=line.split()
            k=int(t[3],16)
            if 0x25f9fd<=k<=0x25fb31 and k&65535 not in r.blocks:
                mats[k&65535]=np.array(t[9:25],float).reshape(4,4)[:3,:3]
        if not mats:continue
        dogs=dog.dog(i)
        for k,m in mats.items():
            d=dogs[dogs[:,3]==k]
            assert len(d)>0
            inv=np.linalg.inv(m)
            r.blocks[k]=(d[:,9:12],d[:,7:9],d[:,4:7]@inv,d[:,12:15]@inv)
elif who=='h':
    import cel as a
    source=r.load('hanzo.glsl').replace('void main(){',r.load('helmet.glsl')+'void main(){').replace(' frag=vec4(D,1.);',r.load('gear.glsl')+' frag=vec4(D,1.);')
    def visor(rot):
        v=a.tuned(r.pose({a.HEAD:(rot,np.zeros(3))}))[0]
        v[:,:3]=v[:,:3]@rot.T
        return v
    q=visor(np.eye(3))
    delta=visor(r.rot(90,1,2))[:,:3]-q[:,:3]
elif who in 'roky':
    import cel as a
    import cast10
    cast10.extend(r,who)
    src={'r':'rim','o':'sog','k':'kaz','y':'hanma'}[who]+'.glsl'
    source=r.load(src).replace('void main(){',r.load('face.glsl')+'void main(){').replace(' frag=vec4(D,1.);',r.load('silk.glsl')+' frag=vec4(D,1.);')
    q=a.model()
elif who=='s':
    # Approved Shiki III uses the first mesh with the second portrait program.
    import portrait_iii as a
    import shiki
    shiki.extend(r)
    source=a.source()
    q=a.model()
    assert r.load('eyes_ii.glsl') in source
(lab/(who+'.glsl')).write_text(source,encoding='utf8')
def build(k):
    p,uv,n,sm=r.blocks[k]
    local=p
    flag=np.zeros(len(p))
    if (who=='a' and k==0x1ff) or (who in 'sroky' and k==a.HEAD):
        return np.c_[q[:,9:12],q[:,15],q[:,4:9],q[:,9:15],np.zeros((len(q),5))]
    if who=='h' and k==a.HEAD:
        return np.c_[q[:,:3],q[:,15],n,uv,local,sm,np.zeros(len(p)),delta,np.zeros(len(p))]
    if who=='h' and k in (0x41a,0x421):
        # Store the leading edge in the preceding segment's coordinates.
        prev=r.blocks[k-7][0]
        row=prev[prev[:,1]==prev[:,1].min()]
        root=p[:,1]==0
        low,high=p[root,2].min(),p[root,2].max()
        t=((p[:,2:3]-low)/(high-low))
        edge=(1-t)*row[row[:,2].argmin()]+t*row[row[:,2].argmax()]
        return np.c_[p,flag,n,uv,local,sm,root,edge,np.zeros(len(p))]
    if who=='g':
        p=a.new[k][0]
    if who=='u' and k==140:
        h=q[q[:,3]==k]
        local=p=h[:,9:12]
        uv=h[:,7:9]
        n=h[:,4:7]@a.R0.T
        sm=h[:,12:15]@a.R0.T
        flag=np.zeros(len(p))
    if who=='u' and k==322:
        data=np.c_[move,locks[:,15],locks[:,4:7]@a.F0.T,locks[:,7:9],locks[:,9:12],locks[:,12:15]@a.F0.T,w,P,np.zeros(len(w))]
        for j in range(3):
            data=np.c_[refine(data[:,:16]),refine(np.pad(data[:,16:],((0,0),(0,12))))[:,:4]]
        return data
    if who=='n':
        if k in [0xe2b,0xe39]:return np.empty((0,20)) # paired strand driver
        if k in [0xe24,0xe32]:
            h=q[q[:,3]==k]
            return np.c_[h[:,9:12],h[:,15],np.tile(n[0],(len(h),1)),h[:,7:9],h[:,9:12],np.tile(sm[0],(len(h),1)),np.zeros((len(h),5))]
        p,flag=a.models[k]
        if k==a.HEAD:
            h=q[q[:,3]==k]
            inv=a.basis(a.front())[0].T
            p=h[:,9:12].copy()
            sel=(h[:,15]==1)&(p[:,0]>20)&(p[:,1]<12)
            p[sel,1]=np.minimum(p[sel,1],9.42)
            uv=h[:,7:9]
            n=h[:,4:7]@inv
            sm=h[:,12:15]@inv
            flag=h[:,15]
        local=p
    return np.c_[p,flag,n,uv,local,sm,np.zeros((len(p),5))]
def full(k):
    if who=='a' and k>=0xf000:return 0x250000+k
    return k+(0x131000 if who in 'uahsroky' or (who=='g' and k<0x100) else 0x130000)
bundle=lab/({'n':'nako','g':'genjuro','u':'ukyo','a':'galford','h':'hanzo','s':'shiki','r':'rimururu','o':'sogetsu','k':'kazuki','y':'hanma'}[who]+'.d3m')
with bundle.open('wb') as f:
    f.write(struct.pack('<8sII',b'SS64CEL2','nguahsroky'.index(who)+1,len(r.blocks)))
    guide=r.mask.round().astype('u1')
    if who in 'srok':
        guide=np.vstack([guide,(r.motif*255).round().astype('u1')])
    if who not in 'ahsroky':guide[:,:,3]=r.pal[r.tex,0]
    f.write(guide.tobytes())
    f.write(np.c_[r.pal/255.,np.ones(256)].astype('<f4').tobytes())
    for k in sorted(r.blocks):
        v=build(k).astype('<f4')
        assert v.shape[1]==20 and len(v)%3==0 and np.all(np.abs(v)<4096)
        verts,ix=np.unique(v,axis=0,return_inverse=True)
        f.write(struct.pack('<III',full(k),len(verts),len(v)))
        f.write(verts.tobytes())
        f.write(ix.astype('<u4').tobytes())
        print('%06X'%full(k),len(verts),len(v))
print(bundle,bundle.stat().st_size)
