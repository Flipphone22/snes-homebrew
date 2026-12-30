#!/usr/bin/env python3
"""mario.py GBA IMPORT DATADIR HEADER [TRIS [KB]]: Mario for sa1/render.S.
His head is a picture (tools/heads.py): the last corner is its middle, the last triangle its place in the order, and nine bytes
at a frame's end say where its right, up and ahead are, 120 long.

The imported model (rigid parts on a skeleton) with fewer triangles, its corners posed for the animations'
frames. Records of frames (as many as fit in KB; a frame may use a similar one before it): the middle x, y, z and
the radius (words), then the corners' x, y, z around the middle (bytes, NV of each), and for each triangle
its shade, 2 bits for each of 4 directions of the sun. Model: triangles (3 corners * 6, colour), the
first entry of each animation in the frame table, the frame table (record numbers)."""
import os
import re
import struct
import subprocess
import sys
import numpy as np

gba, imp, data, header = sys.argv[1:5]
TRIS = int(sys.argv[5]) if len(sys.argv) > 5 else 76
KB = int(sys.argv[6]) if len(sys.argv) > 6 else 600
src = open(imp).read()


def block(name):
    s = src[src.index(name):]
    return s[s.index('= {') + 2:s.index('};') + 1]


num = lambda s: [int(x) for x in re.findall(r'-?\d+', s)]
VERTS = np.array(num(block('gImpMarioVerts['))).reshape(-1, 4)
T = np.array(num(block('gImpMarioTris['))).reshape(-1, 8)
tris, mat = T[:, :3].copy(), T[:, 6].copy()
HEAD = 3                                # the joint
own = ~(VERTS[tris, 3] == HEAD).all(1)
tris, mat = tris[own], mat[own]
MIDDLE = len(VERTS)                     # tools/heads.py: CENTRE; and there right, up, ahead
VERTS = np.concatenate([VERTS, [[128, 20, 0, HEAD], [128, 20, 170, HEAD], [298, 20, 0, HEAD], [128, 190, 0, HEAD]]])
HALF = 170 / 4
sk = data + '/skeleton.c'
subprocess.run([sys.executable, gba + '/tools/gen_skeleton.py', gba + '/sm64/actors/mario/geo.inc.c', sk], check=True, stdout=subprocess.DEVNULL)
s = open(sk).read()
PARENT = num(s[s.index('= {'):s.index('};')])
OFFSET = np.array(num(s[s.rindex('= {'):])).reshape(20, 3)

# ---- the animations
A = open(data + '/anims.full.bin', 'rb').read()
count = struct.unpack_from('<I', A, 0)[0]
ids = re.findall(r'\*/ (MARIO_ANIM_\w+)', open(gba + '/sm64/include/mario_animation_ids.h').read())
used = set()
for f in os.listdir(gba + '/sm64/src/game'):
    if f.startswith('mario') and f.endswith('.c') and 'cutscene' not in f:
        used |= set(re.findall(r'MARIO_ANIM_\w+', open(gba + '/sm64/src/game/' + f).read()))


def turn(a):
    a = np.array(a) * np.pi / 32768
    (sx, sy, sz), (cx, cy, cz) = np.sin(a), np.cos(a)
    return np.array([[cy * cz, cy * sz, -sy], [sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy],
                     [cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy]])


def pose(anim, frame):
    o = struct.unpack_from('<I', A, 8 + 8 * anim)[0]
    flags, div, _, _, _, _, values, index = struct.unpack_from('<6h2I', A, o)
    at = [o + index]

    def value():
        n, first = struct.unpack_from('<2H', A, at[0])
        at[0] += 4
        return struct.unpack_from('<h', A, o + values + 2 * (first + min(frame, n - 1)))[0]
    t = [value(), value(), value()]
    if flags & 8: t = [0, t[1], 0]
    elif flags & 16: t = [t[0], 0, t[2]]
    elif flags & 64: t = [0, 0, 0]
    mul = 189 / div if div else 1
    rs, ts = [], []
    for p in range(20):
        r = turn([value(), value(), value()])
        lt = OFFSET[p] + (np.array(t) * mul if p == 0 else 0)
        if PARENT[p] < 0: rs.append(r); ts.append(lt * 0.25)
        else: rs.append(r @ rs[PARENT[p]]); ts.append(lt @ rs[PARENT[p]] * 0.25 + ts[PARENT[p]])
    rs, ts = np.array(rs), np.array(ts)
    return np.einsum('ij,ijk->ik', VERTS[:, :3] * 0.25, rs[VERTS[:, 3]]) + ts[VERTS[:, 3]]


frames = [struct.unpack_from('<6h', A, struct.unpack_from('<I', A, 8 + 8 * i)[0])[4] for i in range(count)]
P = [np.array([pose(i, f) for f in range(max(1, frames[i]))]) for i in range(count)]
assert abs(P[0]).max() < 2000

# ---- fewer triangles: half edge collapses by the quadric error over many poses
common = [i for i in range(count) if ids[i] in used]
S = np.array([P[i][len(P[i]) * k // 2] for i in common[::3] for k in (0, 1)])


def planes(t):
    a, b, c = S[:, t[0]], S[:, t[1]], S[:, t[2]]
    n = np.cross(b - a, c - a)
    l = np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
    return n / l, l[:, 0] / 2


def quadric(n, d, w):
    q = np.concatenate([n, d[:, None]], 1)
    return q[:, :, None] * q[:, None, :] * w[:, None, None]


Q = np.zeros((len(VERTS), len(S), 4, 4))
edges = {}
for t, m in zip(tris, mat):
    n, w = planes(t)
    q = quadric(n, -(n * S[:, t[0]]).sum(1), w)
    for v in t: Q[v] += q
    for k in range(3):
        a, b = t[k], t[(k + 1) % 3]
        edges.setdefault((min(a, b), max(a, b)), []).append((m, n))
for (a, b), l in edges.items():     # where colours meet, and rims
    if len(l) == 2 and l[0][0] == l[1][0]: continue
    for m, n in l:
        e = S[:, b] - S[:, a]
        w = (e * e).sum(1)
        n = np.cross(e, n); n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
        q = quadric(n, -(n * S[:, a]).sum(1), w * 0.6)
        Q[a] += q; Q[b] += q
tl = [tuple(t) + (m,) for t, m in zip(tris, mat)]
hom = np.concatenate([S, np.ones(S.shape[:2] + (1,))], 2)


def cost(u, v):
    ring = [{x for t in tl if w in t[:3] for x in t[:3]} - {u, v} for w in (u, v)]
    if len(ring[0] & ring[1]) != sum(u in t[:3] and v in t[:3] for t in tl): return 1e30   # pinched
    left = [tuple(sorted(v if x == u else x for x in t[:3])) for t in tl if not (u in t[:3] and v in t[:3])]
    if len(set(left)) < len(left): return 1e30                                             # two sides of nothing
    c = np.einsum('pi,pij,pj->p', hom[:, v], Q[u], hom[:, v]).mean()
    for t in tl:
        if u in t[:3] and v not in t[:3]:
            a, wa = planes(t); b, wb = planes([v if x == u else x for x in t[:3]])
            c += 400 * ((a * b).sum(1) < 0.2).mean() * (wa.mean() + 5) / 10
    return c


cache = {}
while len(tl) > TRIS:
    best = None
    for e in {(t[i], t[j]) for t in tl for i in range(3) for j in range(3) if i != j}:
        if e not in cache: cache[e] = cost(*e)
        if best is None or cache[e] < cache[best]: best = e
    u, v = best
    if cache[best] >= 1e30: break
    near = {x for t in tl if u in t[:3] or v in t[:3] for x in t[:3]}
    tl = [tuple(v if x == u else x for x in t[:3]) + (t[3],) for t in tl if not (u in t[:3] and v in t[:3])]
    seen = set()
    keep = []
    for t in tl:                    # two sides of nothing
        k = tuple(sorted(t[:3]))
        if k not in seen: seen.add(k); keep.append(t)
    tl = keep
    Q[v] += Q[u]
    cache = {e: c for e, c in cache.items() if e[0] not in near and e[1] not in near}
vs = sorted({x for t in tl for x in t[:3]})
if len(vs) % 2 == 0: vs.append(vs[-1])
vs.append(MIDDLE)
idx = {v: i for i, v in enumerate(vs)}
if len(tl) % 2 == 0: tl.append(tuple(tl[0][k] for k in (0, 0, 0, 3)))     # an even number; this one has no size and is never seen
tl.append((MIDDLE, MIDDLE, MIDDLE, 0))
NV, NT = len(vs), len(tl)
assert NT <= 128 and NT % 2 == 0 and NV % 2 == 0, 'snes/main.s: at most 128 triangles; and copies in words'
tv = np.array([[idx[x] for x in t[:3]] for t in tl])
SIZE = (8 + 3 * NV + NT + 9 + 1) & ~1
print('%d corners, %d triangles, %d bytes a frame' % (NV, NT, SIZE))
P = [p[:, vs + [MIDDLE + 1, MIDDLE + 2, MIDDLE + 3]] for p in P]


COMMON = ('RUNNING', 'WALKING', 'TIPTOE', 'START_TIPTOE', 'SINGLE_JUMP', 'DOUBLE_JUMP_RISE', 'DOUBLE_JUMP_FALL', 'TRIPLE_JUMP', 'LAND_FROM_SINGLE_JUMP',
          'LAND_FROM_DOUBLE_JUMP', 'BACKFLIP', 'SLIDEFLIP', 'SKID_ON_GROUND', 'TURNING_PART1', 'TURNING_PART2', 'GENERAL_FALL', 'DIVE', 'SLIDE_DIVE',
          'FAST_LONGJUMP', 'SLOW_LONGJUMP', 'START_WALLKICK', 'SLIDEJUMP', 'FORWARD_SPINNING', 'BACKWARD_SPINNING', 'GROUND_POUND', 'START_GROUND_POUND')
COMMON = {'MARIO_ANIM_' + n for n in COMMON}
print('not there:', *(COMMON - set(ids)))


def records(limit):
    out, table = [], []
    for i in range(count):
        last = None
        for p in P[i]:
            l = limit * (0.4 if ids[i] in COMMON else 1.2 if ids[i] in used else 6)
            if last is None or np.linalg.norm(p - last, axis=1).max() > l:
                last = p; out.append(p)
            table.append(len(out) - 1)
    return out, table


lo, hi = 0.0, 64.0
for _ in range(12):
    mid = (lo + hi) / 2
    if len(records(mid)[0]) * SIZE > KB * 1024: lo = mid
    else: hi = mid
R, table = records(hi)
print('%d frames, %d records, %d KB, moving less than %.1f units is not seen' % (len(table), len(R), len(R) * SIZE >> 10, hi))
out = bytearray()
big = 0
for p in R:
    p, ends = p[:NV], p[NV:]
    axes = np.round((ends - p[-1]) / HALF * 120).astype(int).clip(-127, 127)
    c = np.round((np.minimum(p.min(0), p[-1] - HALF) + np.maximum(p.max(0), p[-1] + HALF)) / 2).astype(int)
    q = np.round(p - c).astype(int)
    big += abs(q).max() > 127
    q = q.clip(-127, 127)
    n = np.cross(p[tv[:, 1]] - p[tv[:, 0]], p[tv[:, 2]] - p[tv[:, 0]])
    n = n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-9)
    shade = np.zeros(NT, int)
    for k in range(4):              # Mario's yaw k * 90 degrees (+-45): the sun as he sees it
        a = k * np.pi / 2
        x, z = 0.40, 0.41
        sun = np.array([x * np.cos(a) - z * np.sin(a), 0.82, x * np.sin(a) + z * np.cos(a)])
        l = n @ sun
        shade |= np.digitize(l, [-0.25, 0.2, 0.65]) << (2 * k)
    rec = struct.pack('<4h', *c, int(np.ceil(max(np.linalg.norm(q, axis=1).max(), np.linalg.norm(q[-1]) + HALF)))) + (q.T + 128).astype(np.uint8).tobytes() + shade.astype(np.uint8).tobytes() + axes.astype(np.int8).tobytes()
    out += rec.ljust(SIZE, b'\0')
print('%d records too wide' % big)
open(data + '/mario.frames', 'wb').write(out)
first = np.cumsum([0] + [len(p) for p in P])[:-1]
model = b''.join(struct.pack('<4H', *(6 * tv[i]), 192 + 4 * tl[i][3]) for i in range(NT))
model += struct.pack('<%dH' % count, *first) + struct.pack('<%dH' % len(table), *table)
at_bytes = len(model)
model += bytes(tv[i][k] for k in range(3) for i in range(NT))     # the corners' numbers once more, for the SNES's processor
open(data + '/mario.model', 'wb').write(model)
open(os.path.dirname(header) + '/mariomodel.inc', 'w').write('; From tools/mario.py\nMV = %d\nMT = %d\nMB = %d\n' % (NV, NT, at_bytes))
open(header, 'w').write('// From tools/mario.py\n#pragma once\n#define MARIO_VERTS %d\n#define MARIO_TRIS %d\n#define MARIO_RECORD %d\n#define MARIO_ANIMS %d\n#define MARIO_BYTES %d\n' % (NV, NT, SIZE, count, at_bytes))

# ---- a look: the model as it was, and this one
if len(sys.argv) > 7:
    pal = [((c & 31) * 8, (c >> 5 & 31) * 8, (c >> 10 & 31) * 8) for c in [int(x, 16) for x in re.findall(r'0x\w+', block('gImpMarioPal'))]]
    show = [ids.index('MARIO_ANIM_' + n) for n in ('RUNNING', 'SINGLE_JUMP', 'IDLE_HEAD_LEFT', 'SLOW_LONGJUMP', 'FIRST_PUNCH', 'TRIPLE_JUMP')]
    W = 100
    img = np.full((4 * W, len(show) * W, 3), 90, np.uint8)

    def draw(p, tr, ox, oy, scale, yaw):
        m = np.array([[np.cos(yaw), 0, np.sin(yaw)], [0, 1, 0], [-np.sin(yaw), 0, np.cos(yaw)]])
        q = p @ m
        zb = np.full((W, W), 1e9)
        ys, xs = np.mgrid[0:W, 0:W] + 0.5
        for t in tr:
            a, b, c = q[list(t[:3])]
            n = np.cross(b - a, c - a); l = np.linalg.norm(n) + 1e-9
            f = [(W / 2 + v[0] * scale, W * 0.9 - v[1] * scale, -v[2]) for v in (a, b, c)]
            d = (f[1][0] - f[0][0]) * (f[2][1] - f[0][1]) - (f[2][0] - f[0][0]) * (f[1][1] - f[0][1])
            if d >= 0: continue
            u = ((xs - f[0][0]) * (f[2][1] - f[0][1]) - (f[2][0] - f[0][0]) * (ys - f[0][1])) / d
            v = ((f[1][0] - f[0][0]) * (ys - f[0][1]) - (xs - f[0][0]) * (f[1][1] - f[0][1])) / d
            z = f[0][2] + u * (f[1][2] - f[0][2]) + v * (f[2][2] - f[0][2])
            ok = (u >= 0) & (v >= 0) & (u + v <= 1) & (z < zb)
            zb[ok] = z[ok]
            img[oy:oy + W, ox:ox + W][ok] = pal[t[3] * 4 + int(np.digitize(n[1] / l, [-0.25, 0.2, 0.65]))]
    small = [tuple(tv[i]) + (tl[i][3],) for i in range(NT - 1)]
    full = [tuple(t) + (m,) for t, m in zip(tris, mat)]
    for k, i in enumerate(show):
        f = len(P[i]) // 2
        for r in (0, 1):
            draw(pose(i, f), full, k * W, r * 2 * W, 0.45, 0.6 + r * 2.6)
            draw(P[i][f], small, k * W, (r * 2 + 1) * W, 0.45, 0.6 + r * 2.6)
    img = img.repeat(2, 0).repeat(2, 1)
    open(sys.argv[7], 'wb').write(b'P6 %d %d 255\n' % (img.shape[1], img.shape[0]) + img.tobytes())
