#!/usr/bin/env python3
"""skies.py GBA ROM OUTDIR [SHEET.png]: the skyboxes as pictures 128 points wide (they go on where they end) of 185 lines, the horizon at 92, 16 colours each.
skies.0, skies.1: five each, 11840 bytes a sky, two points a byte, the left one low; skies.pal: 16 colours each, then those of the areas without one: 11 black, 12 Tick Tock Clock's; skies.txt: which one each area has.
128 points show what the original's screen does: 62 of the box's 248 texels. What it makes comes from your ROM: keep it to yourself."""
import os
import sys

import numpy as np

gba, romfile, out = sys.argv[1:4]
sys.path.insert(0, gba + '/tools')
import import_rom as I  # noqa: E402

W, L, HOR, T = 128, 185, 92, 62
NAMES = ['water', 'bitfs', 'wdw', 'cloud_floor', 'ccm', 'ssl', 'bbh', 'bidw', 'clouds', 'bits']      # skybox.c's order


def box(assets, name):
    """248 x 248 x 3, 0 to 1"""
    return np.array([[q[:3] for q in row] for row in assets.skybox(name)], float) / 255


def of_area(decomp, name):
    """which sky an area of tools/levels.txt has: 1 to 10, or 11, 12"""
    lev, area = name, 1
    if name[-1] in '234' and os.path.isdir('%s/levels/%s' % (decomp, name[:-1])):
        lev, area = name[:-1], int(name[-1])
    s = open('%s/levels/%s/areas/%d/geo.inc.c' % (decomp, lev, area)).read()
    for i, n in enumerate(I.BACKGROUNDS):
        if 'GEO_BACKGROUND(%s,' % n in s:
            return 1 + NAMES.index(I.SKYBOXES[i])
    return 12 if 'GEO_BACKGROUND_COLOR(0xC7FF' in s else 11


def part(a):
    """the quarter with the best seam and the most to see, T texels wide, its ends mixed"""
    lines = a[62:187]
    best = None
    for x in range(248):
        q = lines[:, np.arange(x, x + T + 8) % 248]
        seam = np.abs(q[:, :8] - q[:, T:]).mean()
        see = q[:62, :T].std(1).mean()
        s = see - .5 * seam
        if best is None or s > best[0]:
            best = (s, x)
    x = best[1]
    q = a[:, np.arange(x, x + T + 8) % 248]
    f = (np.arange(8) + .5)[None, :, None] / 8
    q[:, :8] = q[:, :8] * f + q[:, T:] * (1 - f)
    return q[:, :T], x


def scaled(q):
    """bilinear: line l is texel row 124 + (l - 92) * 62 / 92"""
    y = np.clip(124 + (np.arange(L) + .5 - HOR) * T / 92 - .5, 0, 247)
    x = (np.arange(W) + .5) * T / W - .5
    y0, x0 = np.floor(y).astype(int), np.floor(x).astype(int)
    fy, fx = (y - y0)[:, None, None], (x - x0)[None, :, None]
    y1, xa, xb = np.minimum(y0 + 1, 247), x0 % T, (x0 + 1) % T
    return (q[y0][:, xa] * (1 - fx) + q[y0][:, xb] * fx) * (1 - fy) + (q[y1][:, xa] * (1 - fx) + q[y1][:, xb] * fx) * fy


def reduce(p):
    """16 colours of 15 bits; dithered between the nearest two"""
    v = p.reshape(-1, 3)
    rng = np.random.RandomState(1)
    lum = v.sum(1)
    c = v[np.argsort(lum)[(np.arange(16) + .5).astype(int) * len(v) // 16]] + rng.rand(16, 3) * .01
    for _ in range(60):
        d = ((v[:, None] - c[None]) ** 2).sum(2)
        a = d.argmin(1)
        for k in range(16):
            c[k] = v[a == k].mean(0) if (a == k).any() else v[d.min(1).argmax()]
    c = np.round(c * 31) / 31
    bayer = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 + 1 / 32
    d = ((v[:, None] - c[None]) ** 2).sum(2)
    o = np.argsort(d, 1)[:, :2]
    o.sort(1)
    a, b = c[o[:, 0]], c[o[:, 1]]
    e = ((b - a) ** 2).sum(1)
    t = np.where(e > 0, ((v - a) * (b - a)).sum(1) / np.maximum(e, 1e-9), 0)
    yy, xx = np.mgrid[0:L, 0:W]
    i = np.where(t > bayer[yy % 4, xx % 4].ravel(), o[:, 1], o[:, 0])
    return c, i.reshape(L, W).astype(np.uint8)


def main():
    rom, _ = I.normalize_rom(open(romfile, 'rb').read())
    assets = I.Assets(rom, I.identify(rom, gba + '/sm64')[0], gba + '/sm64')
    data, pal, sheet = b'', b'', []
    for n in NAMES:
        q, x = part(box(assets, n))
        p = scaled(q)
        c, i = reduce(p)
        data += (i[:, ::2] | i[:, 1::2] << 4).tobytes()
        pal += np.array([I.rgb15(list(k)) for k in c], '<u2').tobytes()
        print('%-12s from texel %3d, %.1f/255 off' % (n, x, np.abs(c[i] - p).mean() * 255))
        sheet.append(np.concatenate([np.concatenate([p, p[:, :64]], 1), np.zeros((L, 4, 3)), np.concatenate([c[i], c[i][:, :64]], 1), np.zeros((L, 8, 3))], 1))
    os.makedirs(out, exist_ok=True)
    open(out + '/skies.0', 'wb').write(data[:5 * 11840])
    open(out + '/skies.1', 'wb').write(data[5 * 11840:])
    open(out + '/skies.pal', 'wb').write(pal + bytes(32) + np.array([24 | 31 << 5 | 31 << 10] * 16, '<u2').tobytes())
    here = os.path.dirname(os.path.abspath(__file__))
    open(out + '/skies.txt', 'w').write(' '.join(str(of_area(gba + '/sm64', l.split()[0])) for l in open(here + '/levels.txt') if l[0] != '#'))
    if len(sys.argv) > 4:
        from PIL import Image
        s = np.concatenate([np.concatenate(sheet[k:k + 2], 1) for k in range(0, 10, 2)])
        Image.fromarray((np.clip(s, 0, 1) * 255).astype(np.uint8)).save(sys.argv[4])


if __name__ == '__main__':
    main()
