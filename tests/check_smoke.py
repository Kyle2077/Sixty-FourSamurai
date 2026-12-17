"""Validate the smoke material in both renderers and Kazuki's default fire opacity."""
from pathlib import Path
import sys
import numpy as np
from PIL import Image

lab=Path(__file__).resolve().parents[1]/'lab'
def log(d):
    return (d/'run.log').read_text(errors='ignore').splitlines()
def events(lines):
    return [s for s in lines if s.startswith(('[fx]','[watch]','[replica]'))]
def diff(a,b):
    with Image.open(a) as x, Image.open(b) as y:
        return np.count_nonzero((np.abs(np.asarray(x.convert('RGB'),int)-np.asarray(y.convert('RGB'),int))>5).any(axis=-1))

for m in sys.argv[2:] or ['bustB','slashA','p2B','dog','hanzo','bomb','ground','copy','ninja']:
    replica=m in ('bustB','bustA','slashA','slashB','p2B')
    root=lab/('replica' if replica else 'smoke')
    old=root/('SM2' if m in ('ground','copy','ninja') else 'RA1')/m
    new=root/sys.argv[1]/m
    lines=log(new)
    assert events(lines) and events(lines)==events(log(old)),m
    effects=[s.split() for s in lines if s.startswith('[effect-alpha]')]
    ids={int(row[2],16) for row in effects}
    smoke=replica or m in ('dog','hanzo')
    if smoke:
        assert ids=={start+7*i for start in (0x3d909,0x3d980) for i in range(15)},m
        assert len(effects)==45,m
    elif m in ('ground','copy'):
        assert ids=={0x3d909+7*i for i in range(15)} and len(effects)==(30 if m=='ground' else 90),m
    elif m=='bomb':
        assert ids=={0x3d899+7*i for i in range(14)},m
    else:
        assert not effects,m
    assert all(r[-1]=='199' for r in effects),m
    frames={'dog':[2940,2964,2972,3004],'hanzo':[2988,3012,3036,3068],
            'bomb':[2940,2956,2964,3000], 'ninja':[2940,2964,2980,3032],
            'copy':[2940,2960,2976,3052], 'ground':[2988,3012,3028,3068]}
    offset=200 if m.startswith('slash') else 0
    shots=frames.get(m,[n+offset for n in (2750,2764,2772,2804,2816)])
    for ext in ('bmp','png'):
        changes=[]
        for n in shots:
            name=f'frame_{n:05d}.{ext}'
            d=diff(old/name,new/name)
            changes.append(d)
            expected=n<2800+offset if replica else n in {'dog':(2940,2964,2972),'hanzo':(3012,3036),'bomb':(2956,2964),
                      'ground':(3012,3028),'copy':(2960,2976,3052),'ninja':()}[m]
            if expected:assert d>200,(m,n,ext,d)
            else:assert d<=(123 if ext=='png' else 0),(m,n,ext,d)
    print(m,len(ids),'models, HD changed pixels',changes,flush=True)
