"""Seamless indoor material library. Channels: boards, timber, rush weave, washi.
One repeat covers 128 native texture units. No ROM data is used in this bake.
"""
from pathlib import Path
import numpy as np

N = 4096
rng = np.random.default_rng(641216)
field = np.empty((N, N, 4), np.uint8)
x = (np.arange(N, dtype=np.float32)[None, :] + .5) / 32
y = x.T
tau = 2 * np.pi


def axis(count):
    p = (x[0] * (count / 128)).astype(np.float32)
    i = p.astype(np.int32)
    t = (p - i).astype(np.float32)
    return i, (i + 1) % count, t*t*(3-2*t)


def noise(nx, ny):
    a = rng.standard_normal((ny, nx), dtype=np.float32)
    i, j, t = axis(nx)
    b = a[:, i]*(1-t) + a[:, j]*t
    i, j, t = axis(ny)
    return b[i]*(1-t[:, None]) + b[j]*t[:, None]


def pack(v):
    return np.clip(v*255+.5, 0, 255).astype(np.uint8)


def bell(v):
    return np.exp(-v*v)


def timber():
    warp = noise(13, 5)*.49 + noise(46, 9)*.12 + noise(179, 19)*.036
    fine = noise(840, 72)
    f = x + warp + .024*fine
    knots = np.zeros_like(f)
    for i in range(8):
        for j in range(2):
            cx, cy = 16*i+rng.uniform(3, 13), 64*j+rng.uniform(10, 54)
            # Local windows keep the displacement and knots periodic at the edges.
            sl = np.s_[int((cy-9)*32):int((cy+9)*32), i*512:(i+1)*512]
            u = x[:, sl[1]]-cx
            v = y[sl[0]]-cy
            r = np.sqrt((u+.04*fine[sl])**2 + (v*.48)**2)/rng.uniform(.36, .84)
            w = bell(r/2.4)
            f[sl] -= .74*u*w
            knots[sl] = -.31*bell(r) + (.062*np.cos(16*r)-.15*bell((r-1.12)*6))*w
    phase = tau*(f*.9375+.088*noise(76, 10)+.027*fine)
    late = (.5+.5*np.cos(phase))**7
    grain = (.532 + .052*noise(31, 6) + .045*noise(118, 13) + .038*fine
             + .023*noise(2400, 390) + .043*np.sin(phase+.6) - .13*late + knots)
    field[:, :, 1] = pack(grain)
    # Eight hand-planed planks. Stagger short end joints and soften the bevels.
    for i in range(8):
        sl = np.s_[:, i*512:(i+1)*512]
        u = x[:, sl[1]]
        end = abs((y + [19, 82, 42, 119, 61, 12, 94, 54][i]) % 128-64)
        d = np.minimum(8-abs(u-16*i-8), end*1.26) + .013*fine[sl]
        board = (grain[sl]+rng.uniform(-.052,.052))*(.84+.16*np.clip(d/1.22, 0, 1))
        board += .116*bell((d-.24)/.092)
        grain[sl] = .035 + (board-.035)*np.clip((d-.054)/.097, 0, 1)
    field[:, :, 0] = pack(grain)


def textiles():
    # Fine alternating bundles, staggered warp threads and uneven reed colour.
    s = tau*(x*3+.069*noise(44, 55)+.019*noise(280, 78))
    t = tau*(y*.75+.027*noise(72, 66))
    reed = .52 + .085*np.sin(s) + .046*np.cos(s*2) + .045*noise(384, 14)
    thread = (.5+.5*np.cos(t))**12
    reed += thread*(.093*np.cos(s*.5)-.097) + .034*noise(1400, 272) + .036*noise(42, 17)
    field[:, :, 2] = pack(reed)
    paper = .5 + .086*noise(26, 30) + .065*noise(87, 76) + .052*noise(300, 299)
    paper += .06*noise(1700, 420)+.049*noise(360, 1680)+.032*noise(2900, 2400)
    field[:, :, 3] = pack(paper)


if __name__ == '__main__':
    timber()
    textiles()
    with Path('rooms.ground').open('wb') as stream:
        stream.write(b'SS64RM01')
        field.tofile(stream)
