#!/usr/bin/env python3
"""head.py DUMP OUT.npz [FACES] [POSES]: the title's head from what the original's own code (src/goddard, run on a PC by build/snd16/head/run.c) drew in each frame: one mesh with
fewer triangles, the poses its corners take (blinks, the mouth), and for each frame which pose, a matrix and where the light comes from. head2.py makes the
cartridge's data of it. All of it is made from your copy of the game: keep it to yourself."""
import heapq
import sys

import numpy as np
dump, out = sys.argv[1:3]
FACES = int(sys.argv[3]) if len(sys.argv) > 3 else 600
POSES = int(sys.argv[4]) if len(sys.argv) > 4 else 12
C, L = [], []
for one, many in zip(dump.split(','), (820, 165)):     # the usual animation, and the one of the game's end
  b, at, k = open(one, 'rb').read(), 0, 0
  while at < len(b) and k < many:
    k += 1
    n = int(np.frombuffer(b, np.int32, 1, at)[0])
    f = np.frombuffer(b, np.float32, n * 21, at + 4).reshape(n, 3, 7)
    f = f[f[:, 0, 6] == 4]
    C.append(f[:, :, :3])
    L.append(f[:, :, 3:6])
    at += 4 + 84 * n
C, L = np.array(C), np.array(L)         # frame, triangle, corner: clip x, y, w; colours
N, T = C.shape[:2]
start = next(i for i in range(N) if C[i, :, :, 2].min() > 1)
print(N, 'frames,', T, 'triangles, there from frame', start)
# corners that are always at the same place are one
some = [start + 20, 60, 120, 200, 300, 400, 500, 700, 900]
key = np.concatenate([np.round(C[i].reshape(-1, 3) * [1, 1, 1], 1) for i in some], 1)
_, first, name = np.unique(key, axis=0, return_index=True, return_inverse=True)
name = name.ravel()
V = C.reshape(N, -1, 3)[:, first]       # frame, corner
F = name.reshape(T, 3)
print(V.shape[1], 'corners')
# what each triangle is made of: its colour when it is brightest
near = L[60:200].reshape(-1, T, 3, 3)          # before the coloured lights come
top = np.median(near.max(2), 0) / 1.
top = np.percentile(near.max(2), 90, axis=0)
kinds = [(1, .77, .53), (1, 0, 0), (.47, 0, 0), (1, 1, 1), (0, .62, 1), (0, 0, 0)]       # skin, cap, hair, white, eyes, black
mats = np.array(kinds, float)


def kind(c):
    r, g, b = c
    if max(c) < .1:
        return 5
    if r < .3 * b:
        return 4
    if g < .1 * r:
        return 1 if r > .55 else 2
    return 3 if b > .9 * g else 0


mat = np.array([kind(c) for c in top])
print('materials', [(np.round(m, 2).tolist(), int((mat == k).sum())) for k, m in enumerate(mats)])
# one shape: what all frames have in common but for a matrix
base = V[some[2]].copy()
B1 = lambda p: np.concatenate([p, np.ones((len(p), 1))], 1)
A = np.zeros((N, 4, 3))
for _ in range(3):
    acc = np.zeros_like(base)
    for i in range(start, N):
        A[i] = np.linalg.lstsq(B1(base), V[i], rcond=None)[0]
        acc += (V[i] - A[i, 3]) @ np.linalg.inv(A[i, :3])
    base = acc / (N - start)
R = np.array([(V[i] - A[i, 3]) @ np.linalg.inv(A[i, :3]) - base if i >= start else base * 0 for i in range(N)])
size = np.abs(base - base.mean(0)).max(0)
print('size', size, 'largest change', np.abs(R).max((0, 1)))
# poses: the frame that is worst served gets one of its own, until there are enough
flat = R.reshape(N, -1)
poses = [np.zeros(flat.shape[1])]
which = np.zeros(N, int)
for _ in range(POSES - 1):
    d = np.stack([((flat - p) ** 2).max(1) for p in poses], 1)
    worst = d.min(1)
    worst[:start] = 0
    poses.append(flat[worst.argmax()].copy())
for _ in range(12):
    d = np.stack([((flat - p) ** 2).sum(1) for p in poses], 1)
    which = d.argmin(1)
    poses = [flat[which == k].mean(0) if (which[start:] == k).any() else p for k, p in enumerate(poses)]
P = np.array(poses).reshape(-1, *base.shape) + base
print('poses', np.bincount(which[start:], minlength=len(P)).tolist(), 'changes', int((np.diff(which) != 0).sum()))


def normals(v, f):
    n = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    return n


# fewer triangles: the edge whose going costs least goes, to one of its ends; colours keep their borders
E0 = np.linalg.inv(np.diag(size))
S = (base - base.mean(0)) / size.mean() if False else (base - base.mean(0)) @ np.diag(1 / size) * np.array([1., 1.2, 1.])
white = np.array([S[f, 1].mean() for t, f in enumerate(F) if mat[t] == 3])
CAP = (np.percentile(white, 5) + np.percentile(white, 95)) / 2
UP = np.sign(np.median(white) - 0)
print('white heights', np.round(np.sort(white)[::6], 2).tolist())
Q = np.zeros((len(S), 4, 4))
faces = [tuple(f) for f in F]
seen, border = {}, {}
for t, f in enumerate(faces):
    n = np.cross(S[f[1]] - S[f[0]], S[f[2]] - S[f[0]])
    a = np.linalg.norm(n)
    if a > 0:
        n = np.append(n / a, 0)
        n[3] = -n[:3] @ S[f[0]]
        for k in f:
            Q[k] += np.outer(n, n) * a
    for k in range(3):
        e = tuple(sorted((f[k], f[(k + 1) % 3])))
        border.setdefault(e, []).append((mat[t], n))
for e, m in border.items():
    if len(m) != 2 or m[0][0] != m[1][0]:
        for mm, n in m:
            d = S[e[1]] - S[e[0]]
            q = np.cross(d, n[:3])
            l = np.linalg.norm(q)
            if l > 0:
                q = np.append(q / l, 0)
                q[3] = -q[:3] @ S[e[0]]
                w = np.linalg.norm(d) ** 2 * 3
                Q[e[0]] += np.outer(q, q) * w
                Q[e[1]] += np.outer(q, q) * w
# the eyes count for more: what is blue, white below the cap, and the black that touches blue
blue = {k for t, f in enumerate(faces) if mat[t] == 4 for k in f}
eye = np.array([mat[t] == 4 or (mat[t] == 5 and bool(set(f) & blue)) or (mat[t] == 3 and S[list(f), 1].mean() < CAP) for t, f in enumerate(faces)])
for _ in range(2):                      # and the white in the pupil
    ek = {k for t, f in enumerate(faces) if eye[t] for k in f}
    eye |= np.array([mat[t] in (3, 5) and len(set(f) & ek) > 1 and S[list(f), 1].mean() < CAP for t, f in enumerate(faces)])
print('eyes', int(eye.sum()), 'triangles')
root = list(range(len(S)))              # what hangs together, of the black


def top_of(k):
    while root[k] != k:
        k = root[k]
    return k


for t, f in enumerate(faces):
    if mat[t] == 5:
        for k in f[1:]:
            root[top_of(k)] = top_of(f[0])
parts = {}
for t, f in enumerate(faces):
    if mat[t] == 5:
        parts.setdefault(top_of(f[0]), []).append(t)
for p in parts.values():
    q = S[np.unique([faces[t] for t in p])]
    print('  black', len(p), 'triangles, middle', q.mean(0).round(2).tolist(), 'size', np.ptp(q, axis=0).round(2).tolist(), 'eyes' if eye[p].any() else '')
    if .3 < q.mean(0)[1] < .7:          # an eyebrow
        eye[p] = True
ek = np.array(sorted({k for t, f in enumerate(faces) if eye[t] for k in f}))
close = np.abs(S[:, None, :2] - S[None, ek, :2]).max(2).min(1) < .06        # and the lids and what else is around them
front = np.abs(S[:, None] - S[None, ek]).max(2).min(1) < .25
guard = np.array([k in set(ek.tolist()) or (close[k] and front[k]) for k in range(len(S))])
print('kept as they are', int(guard.sum()), 'corners')
Q[guard] *= float(sys.argv[5]) if len(sys.argv) > 5 else 40
skin = np.array([m == 0 for m in mat])
for k in {k for t, f in enumerate(faces) if skin[t] for k in f}:
    Q[k] *= 2
nose = S[:, 2] < np.percentile(S[:, 2], 8)      # what is nearest, and the mustache: seen all the time
print('nose', int(nose.sum()), 'corners at', S[nose].mean(0).round(2).tolist())
for k in {k for t, f in enumerate(faces) if mat[t] == 5 and not eye[t] for k in f} | set(np.flatnonzero(nose & ~guard).tolist()):
    Q[k] *= 6
of = {}
alive = [len(set(f)) == 3 for f in faces]
for t, f in enumerate(faces):
    if alive[t]:
        for k in f:
            of.setdefault(k, set()).add(t)
moved = np.abs(np.array(poses).reshape(len(P), -1, 3) @ np.diag(1 / size)).max((0, 2))


def cost(a, b):                         # a goes to b
    q = Q[a] + Q[b]
    p = np.append(S[b], 1)
    c = p @ q @ p + 1e-5 * np.linalg.norm(S[a] - S[b]) + 2e-3 * abs(moved[a] - moved[b])
    for t in of.get(a, ()):
        f = faces[t]
        if b in f:
            continue
        g = [S[b] if k == a else S[k] for k in f]
        n0, n1 = np.cross(S[f[1]] - S[f[0]], S[f[2]] - S[f[0]]), np.cross(g[1] - g[0], g[2] - g[0])
        l = np.linalg.norm(n0) * np.linalg.norm(n1)
        if l == 0 or n0 @ n1 < .2 * l:
            return 1e9
    return c


heap = []
stamp = np.zeros(len(S), int)


def around(a):
    r = set()
    for t in of.get(a, ()):
        r |= set(faces[t])
    r.discard(a)
    return r


def push(a):
    for b in around(a):
        heapq.heappush(heap, (cost(a, b), a, b, stamp[a], stamp[b]))
        heapq.heappush(heap, (cost(b, a), b, a, stamp[b], stamp[a]))


for a in list(of):
    push(a)
count = sum(alive)
while count > FACES and heap:
    c, a, b, sa, sb = heapq.heappop(heap)
    if stamp[a] != sa or stamp[b] != sb or a not in of or c > 1e8:
        continue
    Q[b] += Q[a]
    for t in list(of[a]):
        f = tuple(b if k == a else k for k in faces[t])
        for k in faces[t]:
            of[k].discard(t)
        if len(set(f)) == 3:
            faces[t] = f
            for k in f:
                of[k].add(t)
        else:
            alive[t] = False
            count -= 1
    del of[a]
    stamp[b] += 1
    for k in around(b) | {b}:
        stamp[k] += 1
    for k in around(b) | {b}:
        push(k)
keep = [t for t in range(T) if alive[t]]
f2 = np.array([faces[t] for t in keep])
m2 = mat[keep]
used = np.unique(f2)
ren = {k: i for i, k in enumerate(used)}
f2 = np.vectorize(ren.get)(f2)
print(len(f2), 'triangles,', len(used), 'corners')
P2 = P[:, used]
# light: each corner's normal is that of the whole mesh there, for each material; brightness = a + n l in each frame
unit = np.zeros((len(used), 3))
nn = normals(base, F)
for t, f in enumerate(F):
    for k in f:
        if k in ren:
            unit[ren[k]] += nn[t]
# a normal turns with the inverse's transpose, so it is kept in the space of the base, scaled
g = base[used]
W2 = np.diag(size)
norm = unit @ np.diag(size)             # as if the base were as wide as high as deep
norm /= np.linalg.norm(norm, axis=1, keepdims=True) + 1e-9
bright = np.zeros((N, len(used)))
have = np.zeros(len(used))
for t, f in enumerate(F):
    m = mats[mat[t]] * ([0, 1, 1] if mat[t] == 0 else [1, 1, 1])     # the red light is on the skin's red alone
    if m.max() < .25:
        continue
    for k, a in enumerate(f):
        if a in ren:
            bright[:, ren[a]] += (L[:, t, k] @ m) / (m @ m)
            have[ren[a]] += 1
ok = have > 0
bright[:, ok] /= have[ok]
ramps = np.zeros((len(mats), 16, 3))    # the colour that each has when it is so bright, as the original's were
vis = L.reshape(N, T, 3, 3)
for k, m in enumerate(mats):
    c = vis[20:200, mat == k].reshape(-1, 3)
    if m.max() < .1:
        continue
    q = m * ([0, 1, 1] if k == 0 else [1, 1, 1])
    v = c @ q / (q @ q)
    for i in range(16):
        x = min(max(i - 1, 0), 13) / 13
        n = np.abs(v - x) < .05
        ramps[k, i] = np.median(c[n], 0) if k == 0 and n.sum() > 50 else m * x
    print('ramp', k, np.round(ramps[k, ::5], 2).tolist())
red = np.zeros((N, len(used)))          # what the red star's light adds, on skin and white
many = np.zeros(len(used))
for t, f in enumerate(F):
    if mat[t] in (0, 3):
        m = mats[mat[t]] * [0, 1, 1]
        for k, a in enumerate(f):
            if a in ren:
                red[:, ren[a]] += np.clip(L[:, t, k, 0] - np.interp((L[:, t, k] @ m) / (m @ m), (np.arange(16) - 1) / 13, ramps[mat[t], :, 0]), 0, 1)
                many[ren[a]] += 1
red /= np.maximum(many, 1)
red[:start] = 0
red = np.maximum(red - np.percentile(red[60:200], 90, axis=0), 0)
print('red: largest', red.max(), 'frames', int((red.max(1) > .1).sum()))
ramps = np.concatenate([ramps] + [np.clip(ramps[k:k + 1] + [d, 0, 0] * (np.arange(16) > 0)[None, :, None], 0, 1) for k, d in ((0, .22), (0, .45), (3, .4))])
bright[:, ~ok] = bright[:, ok].mean(1, keepdims=True)
f0 = C[60][np.array(keep)]
xy = f0[:, :, :2] / f0[:, :, 2:]
d1, d2 = xy[:, 1] - xy[:, 0], xy[:, 2] - xy[:, 0]
np.savez(out, C=V[:, used], L=np.clip(bright, 0, 1), faces=f2, mats=mats, ramps=ramps, mat=m2, eye=eye[keep], sign=-1, first=first[used], red=red)
