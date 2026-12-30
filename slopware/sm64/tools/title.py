#!/usr/bin/env python3
"""title.py GBA ROM LEVEL.pal OUT.bin [PREVIEW.png]: the title: the original logo's model over Mario's head, 128 x 92 points of 240 colours, then the
palette (512 bytes; its last 16, the sprites', from LEVEL.pal). What it makes comes from your ROM: keep it to yourself."""
import os
import struct
import sys

import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cutouts  # noqa: E402
import heads  # noqa: E402
import models  # noqa: E402
W, H = 128, 92


def shrink(img, to):
    """n x n points into to x to, by the mean of what is there: colours, how much is there"""
    k = img.shape[0] // to
    q = img.reshape(to, k, to, k, 4)
    a = q[..., 3].sum((1, 3))
    return (q[..., :3] * q[..., 3:]).sum((1, 3)) / np.maximum(a, 1)[..., None], a / k / k


def main():
    gba, rom, pal, out = sys.argv[1:5]
    M = models.Models(gba, rom)
    pic = np.zeros((H, W, 3))
    y = np.arange(H) / (H - 1)
    pic[:] = (np.array([.05, .10, .42])[None] * (1 - y[:, None]) + np.array([.02, .02, .10])[None] * y[:, None])[:, None]

    def paste(img, size, cx, cy):
        c, a = shrink(img, size)
        for r in range(size):
            for x in range(size):
                Y, X = cy - size // 2 + r, cx - size // 2 + x
                if 0 <= Y < H and 0 <= X < W and a[r, x] > 0:
                    pic[Y, X] = pic[Y, X] * (1 - a[r, x]) + c[r, x] * a[r, x]
    # his head, as in heads.py, from in front and a little below
    tris = cutouts.corners(M, ('dl', 'mario_cap_on_eyes_front', 'LAYER_OPAQUE'))
    r, u, d = heads.axes(0, heads.ROWS // 2)
    T = np.array([r, u, d]) @ np.array([[0, 0, 1], [1, 0, 0], [0, 1, 0]])

    def shade(t, k, bake):
        base = np.array((t['state']['light'] or heads.RED)['col']) / 255
        l = float(T @ np.array(M.I.vertex_normal(t['v'][k])) @ heads.SUN / np.linalg.norm(heads.SUN))
        shine = max(0, l - .80) / .20
        return list(np.clip(base * (.42 + .62 * max(0, l * .8 + .2)) + .22 * shine * (base < .5), 0, 1)), [0., 0., 0.]
    usual, M.I.shade_of = M.I.shade_of, shade
    view = [dict(t, p=[np.append(T @ (np.array(q[:3]) - heads.CENTRE), 1) for q in t['p']]) for t in tris]
    head = cutouts.render(M, view, 0, heads.HALF, 2 * heads.HALF, -heads.HALF, n=384, tilt=0)
    paste(head, 48, 64, 62)
    M.I.shade_of = usual
    logo = cutouts.corners(M, ('dl', 'intro_seg7_dl_logo', 'LAYER_OPAQUE'), lev='intro')
    # not the black sheet behind it: triangles of a quarter of the whole
    size = lambda t: np.linalg.norm(np.cross(*(np.array(t['p'][k][:3]) - np.array(t['p'][0][:3]) for k in (1, 2)))) / 2
    print('largest triangles', sorted((round(size(t)) for t in logo), reverse=True)[:6])
    logo = [t for t in logo if size(t) < 1000000]
    P = np.array([q[:3] for t in logo for q in t['p']])
    lo, hi = P.min(0), P.max(0)
    print(len(logo), 'triangles of the logo, box', lo, hi)
    mid, half = (lo + hi) / 2, (hi - lo)[:2].max() / 2 * 1.02
    for t in logo:
        t['p'] = [np.append(np.array(q[:3]) - mid, 1) for q in t['p']]
    paste(cutouts.render(M, logo, 0, half, 2 * half, -half, n=864, tilt=0), 108, 64, 24)
    # 239 colours: the most different by halving boxes, then moved to their points' means
    px = np.clip(pic.reshape(-1, 3), 0, 1)
    boxes = [px]
    while len(boxes) < 239:
        k = max(range(len(boxes)), key=lambda i: boxes[i].var(0).max() * len(boxes[i]) ** .5)
        b = boxes.pop(k)
        a = b.var(0).argmax()
        b = b[b[:, a].argsort()]
        boxes += [b[:len(b) // 2], b[len(b) // 2:]]
    col = np.array([b.mean(0) for b in boxes])
    for _ in range(8):
        near = ((px[:, None] - col[None]) ** 2).sum(2).argmin(1)
        for k in range(len(col)):
            if (near == k).any():
                col[k] = px[near == k].mean(0)
    near = ((px[:, None] - col[None]) ** 2).sum(2).argmin(1)
    words = [0] + [int(r) | int(g) << 5 | int(b) << 10 for r, g, b in np.round(col * 31).astype(int)]
    last = open(pal, 'rb').read()
    assert len(last) == 514, len(last)
    open(out, 'wb').write(bytes((near + 1).astype(np.uint8)) + struct.pack('<240H', *words) + last[480:])   # and its last word: what is around the picture
    if len(sys.argv) > 5:
        from PIL import Image
        q = np.array([[(w & 31) * 8, (w >> 5 & 31) * 8, (w >> 10 & 31) * 8] for w in words], np.uint8)[near + 1].reshape(H, W, 3)
        Image.fromarray(q).resize((W * 6, H * 6), 0).save(sys.argv[5])


main()
