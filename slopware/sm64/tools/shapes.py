#!/usr/bin/env python3
"""shapes.py OUT [PREVIEW.ppm]: the small flat pictures of coins, stars, trees and enemies, for sa1/objects.S and game/render.c.
Each: 32 rows from the top, 8 bytes each: half the width (4096: all of it), its colour twice, the same for what is in its middle.
Then for each: half its width and its height in world units, times 5/6 and 20/21 (the screen's), flags: 1 it turns, 2 its middle is a face;
8 bytes. The colours are the last ones of tools/build_world.c's palette."""
import math
import struct
import sys
GOLD1, GOLD2, GOLD3, RED, BLUE, LEAF1, LEAF2, WOOD, SKIN, SNOW, BLACK, WHITE = range(243, 255)
rows, sizes = [], []


def shape(w, h, flags, f):
    for i in range(32):
        a, c, b, d = (tuple(f((i + .5) / 32)) + (0, 0))[:4]
        rows.append((min(4096, int(a * 4096)), c * 257, int(b * 4096), d * 257))
    sizes.append((round(w * 5 / 6), round(h * 20 / 21), flags, 0))


def circle(t, r=1.0):
    y = (2 * t - 1) / r
    return r * math.sqrt(max(0, 1 - y * y))


def coin(c, d):
    return lambda t: (circle(t), c, circle(t, .62), d)


def star(t):
    # the arms' outline: point up
    pts = [(math.sin(k * math.pi / 5) * (1 if k % 2 == 0 else .42), -math.cos(k * math.pi / 5) * (1 if k % 2 == 0 else .42)) for k in range(11)]
    y = 2 * t - 1
    y = y * .905 - .095
    xs = [a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) for a, b in zip(pts, pts[1:]) if (a[1] - y) * (b[1] - y) < 0]
    if not xs:
        return 0, 0
    eyes = .16 if .36 < t < .56 else 0
    if t > .68:                     # between the legs
        return max(xs) / .951, GOLD2
    return max(xs) / .951, GOLD1, eyes, BLACK


def round_tree(t):
    if t > .78:
        return .13, WOOD
    r = circle(t / .78)
    return max(r, .05), LEAF2, r * .6 if t < .5 else 0, LEAF1


def fir(a, b):
    def f(t):
        if t > .88:
            return .14, WOOD
        k = t / .88 * 3
        w = (.25 * int(k) + .5 * (k - int(k))) / 1.0 + .06
        return min(1, w), a, w * .5, b
    return f


def palm(t):
    if t > .3:
        return .09, WOOD
    k = t / .3
    return .35 + .65 * math.sin(k * math.pi * .75), LEAF2 if k > .5 else LEAF1, .4 * (1 - k), LEAF1


def goomba(face):
    def f(t):
        if t < .62:                 # the cap
            w = circle(t / 1.24)
            if face and .34 < t < .5:
                return w, WOOD, .46, WHITE if t < .42 else BLACK
            return w, WOOD
        if t < .84:
            return .55, SKIN, .3 if face and .7 < t < .76 else 0, BLACK
        return .8, BLACK
    return f


def bobomb(face):
    def f(t):
        if t < .14:
            return .12, GOLD1
        if t > .88:
            return .6, GOLD2
        w = circle((t - .14) / .74)
        return w, BLACK, .34 if face and .32 < t < .58 else 0, WHITE
    return f


shape(32, 64, 1, coin(GOLD2, GOLD1))
shape(32, 64, 1, coin(RED, GOLD1))
shape(32, 64, 1, coin(BLUE, WHITE))
shape(50, 95, 1, star)
shape(170, 640, 0, round_tree)
shape(128, 512, 0, fir(LEAF2, LEAF1))
shape(128, 512, 0, fir(LEAF2, SNOW))
shape(200, 620, 0, palm)
shape(60, 110, 2, goomba(True))
shape(60, 110, 0, goomba(False))
shape(65, 130, 2, bobomb(True))
shape(65, 130, 0, bobomb(False))
data = b''.join(struct.pack('<4H', *r) for r in rows) + b''.join(struct.pack('<4H', *s) for s in sizes)
open(sys.argv[1], 'wb').write(data)
if len(sys.argv) > 2:
    own = [(31, 30, 14), (30, 23, 2), (20, 13, 0), (28, 3, 3), (5, 9, 29), (7, 20, 4), (3, 12, 3), (15, 8, 3), (28, 21, 14), (24, 28, 30), (2, 2, 5), (31, 31, 31)]
    W, n = 48, len(sizes)
    img = bytearray(b'\x60\x80\xc0' * (W * n * 64))
    for k in range(n):
        for y in range(64):
            a, c, b, d = rows[k * 32 + y // 2]
            for x in range(W):
                for h, q in ((a, c), (b, d)):
                    if h and abs(x - 23.5) < h * 23 / 4096:
                        img[3 * (y * W * n + k * W + x):][:3] = b''
                        img[3 * (y * W * n + k * W + x):3 * (y * W * n + k * W + x) + 3] = bytes(v * 8 for v in own[(q & 255) - 243])
    open(sys.argv[2], 'wb').write(b'P6 %d %d 255\n' % (W * n, 64) + img)
