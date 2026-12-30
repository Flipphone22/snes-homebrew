#!/usr/bin/env python3
"""mirror.py GBA IMPORT DATADIR: Mario in the castle's mirror (geo_render_mirror_mario). The 16 poses that all the frames of his
animations are nearest to; tools/cutouts.py makes pictures of them, DATADIR/mirror.poses: each one's turns as the game reads them.
DATADIR/mirror.bin: how high each one's lowest point is (16 bytes), then for each frame of each animation, in the order of the model's
frame table (tools/mario.py), which pose: half a byte each, the first one low"""
import json, os, re, struct, subprocess, sys
import numpy as np
gba, imp, data = sys.argv[1:4]
POSES = 16
src = open(imp).read()
num = lambda s: [int(x) for x in re.findall(r'-?\d+', s)]
s = src[src.index('gImpMarioVerts['):]
VERTS = np.array(num(s[s.index('= {') + 2:s.index('};')])).reshape(-1, 4)
sk = '/dev/shm/sm64-skeleton-%d.c' % os.getpid()
subprocess.run([sys.executable, gba + '/tools/gen_skeleton.py', gba + '/sm64/actors/mario/geo.inc.c', sk], check=True, stdout=subprocess.DEVNULL)
s = open(sk).read(); os.unlink(sk)
PARENT = num(s[s.index('= {'):s.index('};')])
OFFSET = np.array(num(s[s.rindex('= {'):])).reshape(20, 3)
A = open(data + '/anims.full.bin', 'rb').read()
count = struct.unpack_from('<I', A, 0)[0]
ids = re.findall(r'\*/ MARIO_ANIM_(\w+)', open(gba + '/sm64/include/mario_animation_ids.h').read())
used = set()
for f in os.listdir(gba + '/sm64/src/game'):
    if f.startswith('mario') and f.endswith('.c') and 'cutscene' not in f:
        used |= set(re.findall(r'MARIO_ANIM_(\w+)', open(gba + '/sm64/src/game/' + f).read()))


def turn(a):
    a = np.array(a) * np.pi / 32768
    (sx, sy, sz), (cx, cy, cz) = np.sin(a), np.cos(a)
    return np.array([[cy * cz, cy * sz, -sy], [sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy], [cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy]])


def read(anim, frame):
    """where it is, before the scale of a quarter, and the turns of its 20 parts"""
    o = struct.unpack_from('<I', A, 8 + 8 * anim)[0]
    flags, div, _, _, _, _, values, index = struct.unpack_from('<6h2I', A, o)
    v = []
    for k in range(63):
        n, first = struct.unpack_from('<2H', A, o + index + 4 * k)
        v.append(struct.unpack_from('<h', A, o + values + 2 * (first + min(frame, n - 1)))[0])
    t = v[:3]
    if flags & 8: t = [0, t[1], 0]
    elif flags & 16: t = [t[0], 0, t[2]]
    elif flags & 64: t = [0, 0, 0]
    return [x * (189 / div if div else 1) for x in t] + v[3:]


def corners(v):
    rs, ts = [], []
    for p in range(20):
        r, lt = turn(v[3 + 3 * p:6 + 3 * p]), OFFSET[p] + (np.array(v[:3]) if p == 0 else 0)
        if PARENT[p] < 0: rs.append(r); ts.append(lt * .25)
        else: rs.append(r @ rs[PARENT[p]]); ts.append(lt @ rs[PARENT[p]] * .25 + ts[PARENT[p]])
    rs, ts = np.array(rs), np.array(ts)
    return np.einsum('ij,ijk->ik', VERTS[:, :3] * .25, rs[VERTS[:, 3]]) + ts[VERTS[:, 3]]


OFTEN = ('RUNNING', 'WALKING', 'IDLE_HEAD_LEFT', 'IDLE_HEAD_RIGHT', 'IDLE_HEAD_CENTER', 'SINGLE_JUMP', 'GENERAL_FALL', 'DOUBLE_JUMP_RISE', 'DOUBLE_JUMP_FALL', 'FIRST_PUNCH', 'SECOND_PUNCH', 'GROUND_KICK', 'GROUND_POUND', 'DIVE', 'CROUCHING')
V, W, P, first = [], [], [], []
for i in range(count):
    n = max(1, struct.unpack_from('<6h', A, struct.unpack_from('<I', A, 8 + 8 * i)[0])[4])
    first.append(len(V))
    for f in range(n):
        V.append(read(i, f)); P.append(corners(V[-1])); W.append((8 if ids[i] in OFTEN else 1 if ids[i] in used else .1) / n)
P, W = np.array(P)[:, ::2], np.array(W)
F = P.reshape(len(P), -1).astype(np.float32) / np.sqrt(P.shape[1])
sq = (F * F).sum(1)
D = np.sqrt(np.maximum(0, sq[:, None] + sq[None] - 2 * F @ F.T))
run = ids.index('RUNNING')
n = first[run + 1] - first[run]
pick = [first[ids.index('IDLE_HEAD_LEFT')]] + [first[run] + n * k // 4 for k in range(4)]        # these in any case
FIXED = len(pick)
near = D[:, pick].min(1)
while len(pick) < POSES:
    gain = (W[:, None] * np.maximum(0, near[:, None] - D)).sum(0)
    pick.append(int(gain.argmax())); near = np.minimum(near, D[:, pick[-1]])
for _ in range(30):
    of, old = D[:, pick].argmin(1), list(pick)
    for k in range(FIXED, POSES):
        m = np.where(of == k)[0]
        if len(m): pick[k] = int(m[(W[m, None] * D[np.ix_(m, m)]).sum(0).argmin()])
    if pick == old: break
of = D[:, pick].argmin(1)
name = lambda q: [(ids[i], q - first[i]) for i in range(count) if first[i] <= q][-1]
print('%d frames; the poses:' % len(V), *('%s %d' % name(q) for q in pick))
print('off by %.1f units, weighted; often seen ones: %s' % ((W * D[np.arange(len(V)), np.array(pick)[of]]).sum() / W.sum(), ' '.join('%s %.0f' % (a, D[first[i]:first[i + 1], :][:, pick].min(1).mean()) for a in OFTEN for i in [ids.index(a)])))
low = [int(max(-128, min(127, round(P[q][:, 1].min())))) for q in pick]
print('lowest', low)
of = [int(x) for x in of] + [0]
open(data + '/mirror.bin', 'wb').write(struct.pack('<16b', *low) + bytes(of[i] | of[i + 1] << 4 for i in range(0, len(V), 2)))
json.dump([V[q] for q in pick], open(data + '/mirror.poses', 'w'))
