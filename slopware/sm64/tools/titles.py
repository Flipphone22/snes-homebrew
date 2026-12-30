#!/usr/bin/env python3
"""titles.py GBA ROM SHAPES.pal HEAD.npz OUT.bin HEADER.h [PREVIEW.png]: what is around the title's head: two palettes (the logo's, the title's with the head's
shades in its first 96), the background's tile and the one of the game's end (32 x 92 points: they are 80 x 80 of 320 x 240 in the original), the
half star that the picture opens with, and the logo as the camera sees it. It comes from your ROM: keep it to yourself."""
import os
import re
import struct
import sys

import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cutouts  # noqa: E402
import models  # noqa: E402
gba, romfile, pal, head, out, header = sys.argv[1:7]
M = models.Models(gba, romfile)
root = gba + '/sm64'


def quantised(px, n):
    boxes = [px]
    while len(boxes) < n:
        k = max(range(len(boxes)), key=lambda i: boxes[i].var(0).max() * len(boxes[i]) ** .5)
        b = boxes.pop(k)
        b = b[b[:, b.var(0).argmax()].argsort()]
        boxes += [b[:len(b) // 2], b[len(b) // 2:]]
    col = np.array([b.mean(0) for b in boxes])
    for _ in range(8):
        near = ((px[:, None] - col[None]) ** 2).sum(2).argmin(1)
        for k in range(len(col)):
            if (near == k).any():
                col[k] = px[near == k].mean(0)
    return np.round(col * 31).astype(int), ((px[:, None] - col[None]) ** 2).sum(2).argmin(1)


word = lambda c: int(c[0]) | int(c[1]) << 5 | int(c[2]) << 10  # noqa: E731
last = open(pal, 'rb').read()
sprites = [0] * 16
for i, c in struct.iter_unpack('<2H', last):
    if i > 240:
        sprites[i - 240] = c
sys.path.insert(0, gba + '/tools')
import import_rom as I  # noqa: E402
rom, _ = I.normalize_rom(open(romfile, 'rb').read())
A = I.Assets(rom, I.identify(rom, root)[0], root)


def texture(f):
    w, h, px = A.texture(f)
    return np.array(px, float).reshape(h, w, 4) / 255


bg = open(root + '/bin/title_screen_bg.c').read()
tiles = []
for table in ('mario_title_texture_table', 'game_over_texture_table'):
    names = re.findall(r'title_texture_\w+', re.search(table + r'\[\] = \{(.*?)\};', bg, re.S).group(1))
    t = np.concatenate([texture([f for f in re.findall(n + r'\[\] = \{\s*#include "(.*?)\.inc\.c"', bg) if 'ique' not in f][0] + '.png')[..., :3] for n in names])
    print(table, t.shape)
    t = np.concatenate([t[:80, :80]] * 3)
    tiles.append(np.array(Image.fromarray((t * 255).astype(np.uint8)).resize((32, 92), Image.BOX), float) / 255)
ramps = np.load(head)['ramps']
col, near = quantised(np.concatenate([t.reshape(-1, 3) for t in tiles]), 95)
title = [0] + [word(np.round(np.clip(c, 0, 1) * 31).astype(int)) for r in ramps for c in r] + [word(c) for c in col] + sprites
near = near.reshape(2, 92, 32) + 145
# the logo: a camera 3200 away, 45 degrees high
logo = cutouts.corners(M, ('dl', 'intro_seg7_dl_logo', 'LAYER_OPAQUE'), lev='intro')
size = lambda t: np.linalg.norm(np.cross(*(np.array(t['p'][k][:3]) - np.array(t['p'][0][:3]) for k in (1, 2)))) / 2  # noqa: E731
print('largest triangles', sorted((round(size(t)) for t in logo), reverse=True)[:6])
logo = [t for t in logo if size(t) < 1000000]
for t in logo:
    t['p'] = [np.array([q[0] * 3200 / (3200 - q[2]), q[1] * 3200 / (3200 - q[2]), q[2], 1]) for q in t['p']]
P = np.array([q[:3] for t in logo for q in t['p']])
print('box', P.min(0), P.max(0))
hh = 3200 * np.tan(np.radians(22.5))
hw = hh * 4 / 3
n = 1024
im = cutouts.render(M, logo, 0, hw, 2 * hw, -hw, n=n, tilt=0)
cut = round(n * (1 - .75) / 2)
im = im[cut:n - cut]
im = np.concatenate([im[..., :3] * im[..., 3:], im[..., 3:]], 2)
small = np.stack([np.array(Image.fromarray(im[..., k].astype(np.float32), 'F').resize((128, 92), Image.BOX)) for k in range(4)], 2)
there = small[..., 3] > .02
ys, xs = np.where(there)
y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
x0, x1 = x0 & ~1, x1 + 1 & ~1
part = np.clip(small[y0:y1, x0:x1, :3], 0, 1)
print('logo', x0, x1, y0, y1)
lc, ln = quantised(part.reshape(-1, 3), 238)
ln = (ln + 1).reshape(part.shape[:2])
ln[~there[y0:y1, x0:x1]] = 0
splash = [0] + [word(c) for c in lc] + [0] + sprites
star = texture(re.search(r'texture_transition_star_half\[\] = \{.*?#include "(.*?)\.inc\.c"', open(root + '/bin/segment2.c').read(), re.S).group(1) + '.png')
print('star', star.shape)
g = star[..., 3] if star[..., 3].min() < .5 else star[..., 0]
bits = b''.join(bytes(int(sum((g[y, x + k] > .5) << k for k in range(8))) for x in range(0, 32, 8)) for y in range(64))
# the stars, the sparkles and the hand of src/goddard/renderer.c: 16 x 16 points (the sparkles 8 x 8) of 4 bits, 0 is nothing; the tables say which colour the rest are
own = np.array([[(w & 31), (w >> 5 & 31), (w >> 10 & 31)] for w in title[:240]]) / 31


def nearest(c):
    return 1 + int(((own[1:] - c) ** 2 @ [3, 6, 2]).argmin())


def small16(names, w, h, tint=None):
    im = [texture('textures/intro_raw/%s.rgba16.png' % n) for n in names]
    pics = []
    for i in im:
        a = np.stack([np.array(Image.fromarray((i[..., k] * (i[..., 3] if k < 3 else 1)).astype(np.float32), 'F').resize((w, h), Image.BOX)) for k in range(4)], 2)
        pics.append(a)
    a = np.array(pics)
    on = a[..., 3] >= .5
    px = np.clip(a[on][:, :3] / a[on][:, 3:], 0, 1)
    col, at = quantised(px, 15)
    at = ((px[:, None] * 31 - col[None]) ** 2).sum(2).argmin(1)
    out = np.zeros(on.shape, int)
    out[on] = at + 1
    c = np.clip(col / 31, 0, 1)
    return out, bytes([0] + [nearest(q) for q in c]), bytes([0] + [nearest(q * [1, 0, 0]) for q in c])


half = lambda a: (a.reshape(-1, 2) @ [1, 16]).astype(np.uint8).tobytes()  # noqa: E731
white, tw, _ = small16(['white_star_%d' % k for k in range(8)], 16, 16)
redst, tr, _ = small16(['red_star_%d' % k for k in range(8)], 16, 16)
spark, ts, tsr = small16(['sparkle_%d' % k for k in range(5)], 8, 8)
hand, th, _ = small16(['hand_open', 'hand_closed'], 14, 12)
own_bits = tw + tr + ts + tsr + th + half(white) + half(redst) + half(spark) + half(hand)
print('sprites', len(own_bits), 'bytes')
data = struct.pack('<512H', *splash, *title) + bytes(near.astype(np.uint8).tobytes()) + bits + ln.astype(np.uint8).tobytes()
if len(data) & 1:
    data += bytes(1)
at_own = len(data)
data += own_bits
open(out, 'wb').write(data)
open(header, 'w').write('/* From tools/titles.py */\n#pragma once\n#define TITLE_TILES 1024\n#define TITLE_STAR %d\n#define TITLE_LOGO %d\n#define LOGO_X %d\n#define LOGO_Y %d\n#define LOGO_W %d\n#define LOGO_H %d\n#define TITLE_OWN %d\n' % (1024 + 5888, 1024 + 5888 + 256, x0, y0, x1 - x0, y1 - y0, at_own))
print(len(data), 'bytes')
if len(sys.argv) > 7:
    rgb = lambda w: np.array([(w & 31) * 8, (w >> 5 & 31) * 8, (w >> 10 & 31) * 8], np.uint8)  # noqa: E731
    a = np.array([rgb(w) for w in splash])
    b = np.array([rgb(w) for w in title])
    l = np.zeros((92, 128, 3), np.uint8)
    l[y0:y1, x0:x1] = a[ln]
    s = np.concatenate([l, np.tile(b[near[0]], (1, 4, 1)), np.tile(b[near[1]], (1, 4, 1)), np.array([[[255 * (bits[y * 64 // 92 * 4 + (x >> 3)] >> (x & 7) & 1)] * 3 for x in range(32)] for y in range(92)], np.uint8)], 1)
    Image.fromarray(s).resize((s.shape[1] * 3, s.shape[0] * 3), 0).save(sys.argv[7])
