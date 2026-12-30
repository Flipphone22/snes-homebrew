#!/usr/bin/env python3
"""icons.py GBA ROM OUT.bin SHAPES.pal [PREVIEW.png]: the screen's figures, coin, star and the power meter from the original's textures, 16 x 16 points each, as 64
sprites of 16 colours (the palette's last 16) in a page of 256 tiles: 0-9, x, coin, star, red coin, then 4 for each health 0-8, Mario's head, T, I, M, E, '. It comes from your ROM: keep it to yourself."""
import os
import re
import struct
import sys

import numpy as np
gba, romfile, out, palfile = sys.argv[1:5]
sys.path.insert(0, gba + '/tools')
import import_rom as I  # noqa: E402
root = gba + '/sm64'
rom, _ = I.normalize_rom(open(romfile, 'rb').read())
A = I.Assets(rom, I.identify(rom, root)[0], root)
src = {f: open(root + f).read() for f in ('/bin/segment2.c', '/actors/power_meter/model.inc.c')}


def texture(name):
    for s in src.values():
        m = re.search(r'Texture ' + name + r'\[\]\s*=\s*\{\s*#include "([^"]*)\.inc\.c"', s)
        if m and '_cn.' not in m.group(1):
            w, h, px = A.texture(m.group(1) + '.png')
            return np.array(px, float).reshape(h, w, 4) / 255
    if name.startswith('texture_power_meter'):
        w, h, px = A.texture('actors/power_meter/%s.rgba16.png' % name[8:])
        return np.array(px, float).reshape(h, w, 4) / 255
    raise KeyError(name)


p = open(palfile, 'rb').read()
pal = {i: (c & 31, c >> 5 & 31, c >> 10 & 31) for i, c in struct.iter_unpack('<2H', p)}
pal = {**{i: c for i, c in pal.items() if i > 240}, 242: (3, 3, 4)}
ids, P = list(pal), np.array(list(pal.values())) / 31


def sprite(t):                          # 16 x 16
    d = ((t[:, :, None, :3] - P[None, None]) ** 2 * [.9, 1.4, .7]).sum(3).argmin(2)
    return np.where(t[..., 3] > .5, np.array(ids)[d] - 240, 0)


s = [sprite(texture('texture_hud_char_%s' % c)) for c in list('0123456789') + ['multiply', 'coin', 'star']]
red = texture('texture_hud_char_coin').copy()
lum = red[..., :3] @ [.4, .5, .1]
red[..., :3] = np.stack([np.clip(lum * 1.1, 0, 1), lum ** 3 * .6, lum ** 3 * .5], 2)
s.append(sprite(red))
base = np.concatenate([texture('texture_power_meter_left_side'), texture('texture_power_meter_right_side')], 1)
for h, n in enumerate((None, 'one_segment', 'two_segments', 'three_segments', 'four_segments', 'five_segments', 'six_segments', 'seven_segments', 'full')):
    a = base.copy()
    if n:
        q = texture('texture_power_meter_' + n)
        a[16:48, 16:48] = a[16:48, 16:48] * (1 - q[..., 3:]) + np.concatenate([q[..., :3], np.ones((32, 32, 1))], 2) * q[..., 3:]
    al = a[..., 3:].reshape(32, 2, 32, 2, 1).mean((1, 3))
    c = (a[..., :3] * a[..., 3:]).reshape(32, 2, 32, 2, 3).mean((1, 3)) / np.maximum(al, 1e-6)
    a = np.concatenate([c, al], 2)
    s += [sprite(a[y:y + 16, x:x + 16]) for y in (0, 16) for x in (0, 16)]
s += [sprite(texture('texture_hud_char_%s' % c)) for c in ('mario_head', 'T', 'I', 'M', 'E', 'apostrophe')]       # no more: the last row are the small characters
assert len(s) == 56
page = np.zeros((128, 128), int)
for i, a in enumerate(s):
    page[i // 8 * 16:i // 8 * 16 + 16, i % 8 * 16:i % 8 * 16 + 16] = a
for k, (name, n) in enumerate([('0684C', n) for n in (8, 6, 5, 4, 3)] + [('06AD8', n) for n in (6, 4, 3, 2)]):       # snowflakes (snes/snow.s), where the small characters have spaces
    w, h, px = A.texture('textures/effect/tiny_bubble.%s.rgba16.png' % name)
    t = np.array(px, float).reshape(h, w, 4) / 255
    ys, xs = np.where(t[..., 3] > .5)
    t = t[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    big = np.kron(t, np.ones((n * 4, n * 4, 1)))
    H, W = big.shape[0] // n, big.shape[1] // n
    al = big[..., 3:].reshape(n, H, n, W, 1).mean((1, 3))
    c = (big[..., :3] * big[..., 3:]).reshape(n, H, n, W, 3).mean((1, 3)) / np.maximum(al, 1e-6)
    own = [241, 252] + [247] * (k > 4)            # white and pale blue: there is no grey, and the nearest would be brown
    d = ((c[:, :, None] - np.array([pal[i] for i in own])[None, None] / 31) ** 2).sum(3).argmin(2)
    a = np.where(al[..., 0] > .5, np.array(own)[d] - 240, 0)
    o = (8 - n) // 2
    page[112 + o:112 + o + n, (4 + k) * 8 + o:(4 + k) * 8 + o + n] = a
data = bytearray()
for t in range(256):
    a = page[t // 16 * 8:t // 16 * 8 + 8, t % 16 * 8:t % 16 * 8 + 8]
    for lo in (0, 2):
        for row in a:
            data += bytes(int(sum((int(v) >> (lo + k) & 1) << (7 - x) for x, v in enumerate(row))) for k in (0, 1))
open(out, 'wb').write(data)
if len(sys.argv) > 5:
    from PIL import Image
    full = np.array([(60, 90, 160)] + [tuple(int(v * 8.2) for v in pal.get(240 + i, (0, 0, 0))) for i in range(1, 16)], np.uint8)
    Image.fromarray(full[page].repeat(5, 0).repeat(5, 1)).save(sys.argv[5])
