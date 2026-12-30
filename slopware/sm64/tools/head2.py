#!/usr/bin/env python3
"""head2.py DUMP HEAD.npz OUT.bin HEADER.h PREVIEW.png [K] [LIGHTS] [ERROR]: the title's head as the cartridge has it. In every frame each corner's x, y, w (and its light) is a sum of
K (LIGHTS) patterns, each times a number of that frame's; frames in between are on straight lines. sa1/head.S does the sums, game/title.c the rest."""
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw
dump, npz, out, header, preview = sys.argv[1:6]           # dump: the folder with dg*.bin, log.txt and loggo.txt (build/p14/head/run2.c)
K = int(sys.argv[6]) if len(sys.argv) > 6 else 8
KL = int(sys.argv[7]) if len(sys.argv) > 7 else 5
ERR = float(sys.argv[8]) if len(sys.argv) > 8 else .6
z = np.load(npz)
C, L = z['C'], z['L']                   # frame, corner: clip places; brightness
F, M, mats = z['faces'], z['mat'], z['mats']
N, V = C.shape[:2]
mean = C[:, :, 2].mean(1)
S = C / mean[:, None, None]             # w is about 1
X = np.concatenate([S[:, :, 0] * 64, S[:, :, 1] * 46, S[:, :, 2] * 30])      # in points of the picture
u, s, b = np.linalg.svd(X, full_matrices=False)
print('patterns', np.round(s[:14], 1).tolist())
B = b[:K]
c = X @ B.T
print('error of places, points: mean %.3f worst %.2f' % (np.abs(c @ B - X)[:2 * N].mean(), np.abs(c @ B - X)[:2 * N].max()))
c = c.reshape(3, N, K).transpose(1, 0, 2).reshape(N, -1)
lu, ls, lb = np.linalg.svd(L, full_matrices=False)
BL = lb[:KL]
cl = L @ BL.T
print('lights', np.round(ls[:10], 1).tolist(), 'error', np.abs(np.clip(cl @ BL, 0, 1) - L).mean())
top, topl = np.abs(B).max(1), np.abs(BL).max(1)
B, c = B / top[:, None], c * np.tile(top, 3)
BL, cl = BL / topl[:, None], cl * topl
cl[:] = cl
ru, rs, rb = np.linalg.svd(z['red'], full_matrices=False)
KR = 3
BR = rb[:KR]
cr = z['red'] @ BR.T
topr = np.abs(BR).max(1)
BR, cr = BR / topr[:, None], cr * topr
print('red', np.round(rs[:6], 1).tolist(), 'error', np.abs(cr @ BR - z['red']).max())
cr[np.abs(cr).max(1) < .05] = 0
D = 2000 / mean                         # how far the camera is, in the same measure
A = np.concatenate([c, cl * 13, cr * 16, np.minimum(D, 1.99)[:, None] * 64], 1)     # a light is 1 to 14; sa1/head.S adds the 1
ENDS = 820
keys = [0]                              # the fewest frames between which the rest is on lines


def bad(a, e):
    t = (np.arange(a, e + 1) - a) / (e - a)
    return np.abs(A[a] + (A[e] - A[a]) * t[:, None] - A[a:e + 1]).max() > ERR


while keys[-1] < N - 1:
    a, e = keys[-1], keys[-1] + 1
    while e < N - 1 and e != ENDS - 1 and e != ENDS and a != ENDS - 1 and e - a < 16 and not bad(a, e + 1):
        e += 1
    keys.append(e)
print(len(keys), 'keys', A.shape[1], 'numbers each; largest', np.abs(A).max(0).round(0).astype(int).tolist())
q = np.round(A[keys] * 256).astype(int)
assert np.abs(q).max() < 32768, np.abs(q).max()
b8 = np.round(np.concatenate([B, BL, BR]) * 16384).astype(int)
mk = mats / np.maximum(mats.max(1, keepdims=True), .01) * np.maximum(mats.max(1, keepdims=True), .0)
data = b''.join(struct.pack('<%dh' % V, *r) for r in b8)
at_keys = len(data)
most = np.abs(q).max(0)                 # 12 bits a number: how far each column is shifted, then two numbers in three bytes
shift = np.array([max(0, int(m).bit_length() - 11) for m in most])
q = np.clip((q + (1 << shift >> 1)) >> shift, -2048, 2047)
two = (q & 4095).reshape(len(q), -1, 2)
data += bytes(shift.astype(np.uint8).tobytes()) + np.stack([two[..., 0] & 255, two[..., 0] >> 8 | (two[..., 1] & 15) << 4, two[..., 1] >> 4], 2).astype(np.uint8).tobytes()
q = q << shift
at_when = len(data)
data += b''.join(struct.pack('<H', k) for k in keys)
at_faces = len(data)
where = C[60, :, 1] / mean[60]          # what lies on another is put a little nearer (farther: the parts of the eyes, under lids), 16ths of what head.S sorts by
eye = z['eye']
middle = np.mean([where[F[t]].mean() for t in range(len(F)) if M[t] == 4])
of = lambda m: {k for t in range(len(F)) if eye[t] and M[t] == m for k in F[t]}  # noqa: E731
blue, black = of(4), of(5)


def nearer(t):
    if not eye[t]:
        return -8 if M[t] == 5 else 0   # the mustache
    if M[t] == 4:
        return 16
    if M[t] == 5:
        return 12 if set(F[t]) & blue or abs(where[F[t]].mean() - middle) < .06 else -6      # an eyebrow
    if M[t] == 3:
        return 8 if len(set(F[t]) & black) == 3 and not set(F[t]) & blue else 20
    return 0


order = range(len(F))                   # as the original draws them
data += b''.join(struct.pack('<4H', F[t][0] * 2, F[t][1] * 2, F[t][2] * 2, M[t] * 16 + 1 << 8 | 32 + nearer(t)) for t in order)


def dumped(name, frame):
    b, at = open(dump + '/' + name, 'rb').read(), 0
    for _ in range(frame):
        at += 4 + 84 * int(np.frombuffer(b, np.int32, 1, at)[0])
    n = int(np.frombuffer(b, np.int32, 1, at)[0])
    f = np.frombuffer(b, np.float32, n * 21, at + 4).reshape(n, 3, 7)
    return f[f[:, 0, 6] == 4][:, :, :3].reshape(-1, 3)[z['first']]


# which corners go with what the hand can hold (and with the eyes' two), and by how much
at_pulls = len(data)
rest = dumped('dg.bin', 719)
other = dumped('dge.bin', 719)
for j in list(range(2, 9)) + [0, 1]:
    if j > 1:
        w = (dumped('dg%d.bin' % j, 719)[:, 0] - rest[:, 0]) / 48 / 1.8106
    else:                               # an eye: what is elsewhere when he looks the other way
        w = (np.abs(other[:, 0] - rest[:, 0]) > 5) & ((rest[:, 0] < 0) == (j == 0))
    k = np.flatnonzero(np.abs(w) > .03)
    print('joint', j, len(k), 'corners')
    data += struct.pack('<H', len(k)) + b''.join(struct.pack('<HH', i, min(255, int(round(w[i] * 255)))) for i in k)
if len(data) & 1:
    data += bytes(1)
# where the two stars are, every fourth frame: the white one, the red one
at_paths = len(data)
for name, n in (('log.txt', 820), ('loggo.txt', 168)):
    path = []
    for l in list(open(dump + '/' + name))[:n + 4]:
        l = l.split()
        two = [i for i, a in enumerate(l) if a == 'P' and l[i + 1] == '2']
        path.append([float(l[i + 2 + k]) for i in two[::-1] for k in range(3)])
    path = np.array(path)
    path[0] = path[1]
    few = np.round(path[::4]).astype(int)
    full = np.stack([np.interp(np.arange(len(path)), np.arange(len(few)) * 4, few[:, k]) for k in range(6)], 1)
    near = np.abs(path[:, 2]) < 3000
    print(name, len(few), 'places; error', np.abs(full - path)[near][:, :3].max(), np.abs(full - path)[near][:, :3].mean())
    off = np.abs(full - path)
    print('worst at', [(int(i), path[i].astype(int).tolist()) for i in np.flatnonzero((off.max(1) > 40) & (np.abs(path[:, [2, 5]]).min(1) < 3000))][:12])
    data += few.astype('<i2').tobytes()
    if n == 820:
        at_over = len(data)
open(out, 'wb').write(data)
open(header, 'w').write('/* From tools/head2.py */\n#pragma once\n#define HEAD_CORNERS %d\n#define HEAD_FACES %d\n#define HEAD_PATTERNS %d\n#define HEAD_LIGHTS %d\n#define HEAD_KEYS %d\n#define HEAD_AT_KEYS %d\n#define HEAD_AT_WHEN %d\n#define HEAD_AT_FACES %d\n#define HEAD_FRAMES %d\n#define HEAD_REDS %d\n#define HEAD_AT_PULLS %d\n#define HEAD_AT_PATHS %d\n#define HEAD_AT_OVER %d\n' % (V, len(F), K, KL, len(keys), at_keys, at_when, at_faces, N, KR, at_pulls, at_paths, at_over))
print('bytes', len(data), 'keys', at_when - at_keys, 'faces', len(data) - at_faces)
import glob
import os
BIAS = .042
show = [int(k) for k in (10, 20, 40, 60, 100, 200, 240, 300, 360, 600, 760, 900)]
sheet = Image.new('RGB', (4 * 2 * 128 * 2, 3 * 92 * 2))
for n, i in enumerate(show):
    k = np.searchsorted(keys, i, 'right') - 1
    k = min(k, len(keys) - 2)
    t = (i - keys[k]) / (keys[k + 1] - keys[k])
    a = (q[k] + (q[k + 1] - q[k]) * t) / 256
    x, y, w = [a[j * K:(j + 1) * K] @ (b8[:K] / 16384) for j in range(3)]
    l = a[3 * K:3 * K + KL] @ (b8[K:K + KL] / 16384)
    w = w / 30
    x, y = 64 + x / w, 46 - y / w
    im = Image.new('RGB', (128, 92), (20, 20, 60))
    px = np.array(im)
    for t in sorted(range(len(F) - 1, -1, -1), key=lambda t: -(int(w[F[t]].sum() * 1920 + 16 * nearer(t)) >> 3)):
        p = [(x[j], y[j]) for j in F[t]]
        if (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]) * 1 <= 0:
            pass
        area = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1])
        if area * z['sign'] <= 0:
            continue
        (x0, y0), (x1, y1), (x2, y2) = p
        for yy in range(max(0, int(min(y0, y1, y2))), min(92, int(max(y0, y1, y2)) + 1)):
            for xx in range(max(0, int(min(x0, x1, x2))), min(128, int(max(x0, x1, x2)) + 1)):
                qx, qy = xx + .5, yy + .5
                b1 = ((qx - x0) * (y2 - y0) - (x2 - x0) * (qy - y0)) / area
                b2 = ((x1 - x0) * (qy - y0) - (qx - x0) * (y1 - y0)) / area
                if b1 >= 0 and b2 >= 0 and b1 + b2 <= 1:
                    g = l[F[t]] @ (1 - b1 - b2, b1, b2)
                    px[yy, xx] = np.minimum(255, z['ramps'][M[t]][np.clip(int(g + 1.4), 1, 14)] * 255)
    im = Image.fromarray(px)
    f = os.path.expanduser('~/sm64sa1/head/pics/%04d.ppm' % i)
    o = Image.open(f).convert('RGB').resize((128, 92), Image.BOX) if os.path.exists(f) else Image.new('RGB', (128, 92))
    for m, pic in enumerate((o, im)):
        sheet.paste(pic.resize((256, 184), 0), ((n % 4 * 2 + m) * 256, n // 4 * 184))
sheet.save(preview)
