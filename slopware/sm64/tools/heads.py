#!/usr/bin/env python3
"""heads.py GBA ROM OUT.bin [SHEET.png]: Mario's head, the original model with its textures and smooth shading, from
9 sides (0: from in front, 8: from behind; the others mirrored) and ROWS heights, 16 x 16 points each, 0 = nothing, all within a
circle, then the tables HEAD.. in mariohead.h, for sa1/render.S (.Lhead) and game/render.c (head). What it makes comes from your ROM: keep it to yourself."""
import math
import os
import struct
import sys

import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cutouts  # noqa: E402
import lz  # noqa: E402
import models  # noqa: E402

YAWS, ROWS = 9, 7                       # 22.5 degrees; the heights -67.5 .. 67.5
USE = [i for i in cutouts.MARIO if i < 216]
CENTRE = np.array([float(x) for x in os.environ.get('CENTRE', '128,20,0').split(',')])      # in the head's own space: x up, y ahead, z aside
HALF = 170.                              # half a picture, the same
SUN = np.array([-0.38, 0.62, 0.69])     # to the light, as seen: over the camera's shoulder
RED = {'amb': (127, 0, 0), 'col': (255, 0, 0)}


def axes(yaw, row):
    """the picture's right, up and towards the camera, in the head's space (right, up, ahead)"""
    a, b = yaw * math.pi / 8, (row - ROWS // 2) * math.pi / 8
    r = np.array([math.cos(a), 0, -math.sin(a)])
    d = np.array([math.sin(a) * math.cos(b), math.sin(b), math.cos(a) * math.cos(b)])
    return r, np.cross(d, r), d


def main():
    gba, rom, out = sys.argv[1:4]
    M = models.Models(gba, rom)
    if len(sys.argv) > 5:                   # and without his cap: each picture packed by itself
        packed([pictures(M, 'mario_cap_off_eyes_front', None)], sys.argv[5])
    if len(sys.argv) > 6:                   # and with the wings, up and down: half as large again
        packed([pictures(M, 'mario_cap_on_eyes_front', None, a) for a in (.12, .85)], sys.argv[6])
    pictures(M, 'mario_cap_on_eyes_front', out)


def packed(sets, out):
    data = b''.join(bytes(s) for s in sets)
    parts = [lz.pack(data[i:i + 256]) for i in range(0, len(data), 256)]
    at, words = 2 * len(parts), b''
    for p in parts:
        words += struct.pack('<H', at)
        at += len(p)
    open(out, 'wb').write(words + b''.join(parts))
    print(at, 'bytes of', len(data))


def zxy(x, y, z):
    """mtxf_rotate_zxy_and_translate's turn, for columns"""
    (sx, sy, sz), (cx, cy, cz) = np.sin([x, y, z]), np.cos([x, y, z])
    return np.array([[cy * cz + sx * sy * sz, cx * sz, -sy * cz + sx * cy * sz], [-cy * sz + sx * sy * cz, cx * cz, sy * sz + sx * cy * cz], [cx * sy, -sx, cx * cy]]).T


def wings(M, a):
    """mario_geo_face_and_wings"""
    out, d = [], math.pi / 180
    for z, r, k in ((-126, (22, -40, -135), -a), (126, (-22, 40, -135), a)):
        m = zxy(*(v * d for v in r)) @ zxy(k, 0, 0)
        for t in cutouts.corners(M, ('dl', 'mario_cap_wings', 'LAYER_ALPHA')):
            out.append(dict(t, p=[np.append(m @ np.array(q[:3]) + [142, -51, z], 1) for q in t['p']], state=dict(t['state'], light={'amb': (127, 127, 127), 'col': (255, 255, 255)}, cull=False)))
    return out


def sheet(big, small, to):
    from PIL import Image
    look = np.full((256, 3), 90, np.uint8)
    for i, c in cutouts.MARIO.items():
        look[i] = [min(255, int(x * 8.23)) for x in c]
    S = 80
    page = np.full((2 * ROWS * S, YAWS * S, 3), 90, np.uint8)
    for k, (b, s) in enumerate(zip(big, small)):
        y, x = k // YAWS * 2 * S, k % YAWS * S
        q = np.array(Image.fromarray((np.where(b[..., 3:] > 0, b[..., :3], 90 / 255) * 255).astype(np.uint8)).resize((S, S), Image.BOX))
        page[y:y + S, x:x + S] = q
        page[y + S:y + 2 * S, x:x + S] = look[s].repeat(5, 0).repeat(5, 1)
    Image.fromarray(page).save(to)


def pictures(M, name, out, flap=None):
    tris = cutouts.corners(M, ('dl', name, 'LAYER_OPAQUE')) + (wings(M, flap) if flap is not None else [])
    HALF = globals()['HALF'] * (1 if flap is None else 1.5)
    P = np.array([q[:3] for t in tris for q in t['p']])
    print(len(tris), 'triangles; box', P.min(0), P.max(0), 'farthest from the middle %.0f' % np.linalg.norm(P - CENTRE, axis=1).max())
    turned = [None]

    def shade(t, k, bake):
        light = t['state']['light'] or RED      # the letter's comes from the body before it
        base = np.array(light['col']) / 255
        n = turned[0] @ np.array(M.I.vertex_normal(t['v'][k]))
        l = float(n @ SUN / np.linalg.norm(SUN))
        shine = max(0, l - .80) / .20
        return list(np.clip(base * (.42 + .62 * max(0, l * .8 + .2)) + .22 * shine * (base < .5), 0, 1)), [0., 0., 0.]
    M.I.shade_of = shade
    pal = np.array([cutouts.MARIO[i] for i in USE]) / 31
    data, big, small = bytearray(), [], []
    n = 256
    for row in range(ROWS):
        for yaw in range(YAWS):
            r, u, d = axes(yaw, row)
            # the head's x is up, y ahead, z to its right or left: a picture is the model turned so that r, u, d are x, y, z
            T = np.array([r, u, d]) @ np.array([[0, 0, 1], [1, 0, 0], [0, 1, 0]])
            turned[0] = T
            view = [dict(t, p=[np.append(T @ (np.array(q[:3]) - CENTRE), 1) for q in t['p']]) for t in tris]
            img = cutouts.render(M, view, 0, HALF, 2 * HALF, -HALF, n=n, tilt=0)
            c, a = cutouts.smaller(img, 16)
            near = np.zeros_like(c); some = np.zeros_like(a)        # a little sharper: eyes and moustache are a point or two
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    near += np.roll(c * a[..., None], (dy, dx), (0, 1)); some += np.roll(a, (dy, dx), (0, 1))
            c = np.clip(c + .5 * (c - near / np.maximum(some, 1e-9)[..., None]), 0, 1)
            ys, xs = np.mgrid[0:16, 0:16] - 7.5
            a = a * (xs * xs + ys * ys <= 7.6 ** 2)
            e = cutouts.far(c[:, :, None], pal[None, None])
            pick = np.array(USE)[e.argmin(2)]
            pick[a < .5] = 0
            data += pick.astype(np.uint8).tobytes()
            big.append(img); small.append(pick)
    if not out:
        if flap is not None:
            sheet(big, small, '%s/../../p14/wings%d.png' % (os.path.dirname(os.path.abspath(__file__)), flap > .5))
        return data
    H = HALF / 4                                    # in the game's units
    at = {'HEAD_ROWS': len(data)}                   # by the sine of the height, -128 .. 127
    data += bytes(min(ROWS - 1, max(0, round(math.asin(max(-1, min(1, (i - 128) / 120))) / (math.pi / 8)) + ROWS // 2)) for i in range(256))
    at['HEAD_COS'] = len(data)
    data += b''.join(struct.pack('<h', round(64 * math.cos(y * math.pi / 8))) for y in range(YAWS))
    at['HEAD_SIN'] = len(data)
    data += b''.join(struct.pack('<h', round(64 * math.sin(y * math.pi / 8))) for y in range(YAWS))
    at['HEAD_STEPS'] = len(data)                    # by the size, half a picture in half pixels
    data += b''.join(struct.pack('<h', min(32767, round(65536 * .53333 * H / max(1, i) ** 2))) for i in range(64))
    at['HEAD_WIDTHS'] = len(data)                   # by the size: half a line, pixels, by its distance from the middle; $FF: none; at 31 the last one
    for i in range(64):
        r = .95 * i / 2
        w = [int(5 / 6 * math.sqrt(r * r - (y * 1.05) ** 2)) if y * 1.05 <= r else 255 for y in range(31)]
        data += bytes(w + [max([y for y in range(31) if w[y] < 255])])
    at['HEAD_SCALE'] = round(32 * H)                # the size from what a unit is on the screen
    open(os.path.dirname(os.path.abspath(__file__)) + '/../game/mariohead.h', 'w').write('// From tools/heads.py\n#pragma once\n' + ''.join('#define %s %d\n' % i for i in at.items()))
    open(out, 'wb').write(data)
    print(len(data), 'bytes')
    if len(sys.argv) > 4 and sys.argv[4] != '-':
        sheet(big, small, sys.argv[4])


if __name__ == '__main__':
    main()
