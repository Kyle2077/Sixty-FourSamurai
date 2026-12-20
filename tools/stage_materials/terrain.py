"""Seamless material samples for the harbour, cellar and circular stages.
R: compacted earth, G: worn planks, B: veined stone, A: mineral inclusions.
The runtime supplies the stage palette and any painted motifs.
"""
from pathlib import Path
import numpy as np
from rooms import N, field, pack, noise, bell, x, y, tau, rng


def earth():
    # Coarse wheel-worn patches and irregular clusters of loose aggregate.
    earth = .51 + .042*noise(9, 8) + .034*noise(27, 28) + .034*noise(116, 85)
    chips = noise(306, 345)
    sand = noise(1750, 1800)
    earth += .034*chips + .05*sand + .051*noise(N, N)
    earth -= .19*np.clip((-sand-1.44)*1.35, 0, 1)
    # A narrow shadow and a worn crown on each pebble. Wrap at tile boundaries.
    for _ in range(4400):
        cx, cy = rng.integers(0, N, 2)
        size = rng.uniform(1.7, 6.8)
        radius = int(size*2.5+2)
        u = np.arange(-radius, radius+1, dtype=np.float32)
        ix = np.ix_((cy+u.astype(int)) % N, (cx+u.astype(int)) % N)
        v = u[:, None] + rng.uniform(-.55, .55)*u
        r = np.sqrt((u/size)**2+(v/(size*rng.uniform(.46, 1.2)))**2)+.1*chips[ix]
        earth[ix] += (.26*bell(r/.9) - .21*bell((r-1)*3) - .13*v/size*bell(r))
    field[:, :, 0] = pack(earth)


def boards():
    drift = .46*noise(19, 6) + .076*noise(91, 9)
    phase = tau*(x*.875 + drift + .033*noise(330, 19))
    grain = .53 + .06*noise(41, 7)+.04*noise(146, 12)+.054*noise(840, 57)
    grain += .04*np.sin(phase) - .112*(.5+.5*np.cos(phase))**8
    d = abs((x+8) % 16-8)+.019*noise(340, 197)
    grain *= .28+.72*np.clip((d-.074)/.19, 0, 1)
    field[:, :, 1] = pack(grain+.107*bell((d-.34)/.115))


def mineral():
    drift = .64*noise(10, 9)+.31*noise(33, 28)+.13*noise(71, 87)+.055*noise(196, 150)
    fine = noise(1270, 1330)
    pores = np.clip((-fine-1.28)*1.7, 0, 1)
    stone = .51+.072*drift+.045*noise(85, 88)+.041*noise(315, 292)+.036*fine-.132*pores
    dist = np.abs(noise(9, 8) + .25*drift+.004*fine)
    seam = bell(dist/.023)
    stone += .103*bell((dist-.04)/.025) - .25*seam
    field[:, :, 2] = pack(stone)
    veins = noise(18, 20)+.32*drift+.044*noise(191, 154)
    field[:, :, 3] = pack(.49+.12*veins+.24*bell(veins/.077)+.056*fine-.17*pores)


if __name__ == '__main__':
    earth()
    boards()
    mineral()
    with Path('terrain.ground').open('wb') as stream:
        stream.write(b'SS64TRN1')
        field.tofile(stream)
