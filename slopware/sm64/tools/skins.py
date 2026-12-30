"""Textures for what moves (doors, platforms, a Thwomp's face): called by tools/objects.py -finish.

A level has places for 44 textures (game/items.c), and tools/import_world.py filled them: many of them are one texture in slightly different light. The two that are
the most alike become one, until there is a place for each texture of the level's meshes. A mesh that several levels have has its textures at the same places in all of
them, so that it is in the ROM once. Its maps are behind its faces: LEVEL.maps' records (tools/build_world.c), only for its own faces (game/render.c, draw_mesh).
Writes DATA/LEVEL.tex1 and .maps1, the levels' own with other numbers, and the new textures behind the others in DATA/textures.bin.
What it makes comes from your ROM: keep it to yourself."""
import hashlib
import math
import os
import pickle
import struct

import numpy as np

import models

HERE = os.path.dirname(os.path.abspath(__file__))
FLAT = 72           # tools/import_world.py
LUMA = np.array([.3, .59, .11])


def whole(n):       # game/items.c, load_textures: how many are there with 32 x 32 texels
    return min(n, 16 - (n + 3) // 4 - (n + 15) // 16 - (n > 0))


class Skins:
    def __init__(self, M, world, data, all_):
        self.M, self.world, self.data = M, world, data
        src = open(HERE + '/import_world.py').read()        # its functions, without what it does
        self.S = dict(hashlib=hashlib, math=math, os=os, pickle=pickle, np=np, assets=M.assets, outfile=all_ + '/world_data.c', sha=self.sha(src))
        exec(src[src.index('def means('):src.index('def level(')], self.S)
        self.names = [p for p in open(all_ + '/textures.txt').read().split('\n') if p]
        self.old = len(self.names)
        self.number = {p: i for i, p in enumerate(self.names)}
        self.slot, self.report = {}, []

    def sha(self, src):
        rom, _ = self.M.I.normalize_rom(open(self.M.romfile, 'rb').read())
        return self.M.I.identify(rom, self.M.root)[1]

    def look(self, path):
        """16 colours, how much of it has each, their mean, how strong its pattern is"""
        c, a, n, mean = self.S['shrunk'](path)
        n = np.array(n) / np.sum(n)
        return np.array(c), n, (np.array(c) * n[:, None]).sum(0), math.sqrt((n[:, None] * (c - (c * n[:, None]).sum(0)) ** 2).sum())

    def tint(self, c):
        s = c.skin
        return np.array(s[2] or [min(2.5, x / (y + 1e-3)) for x, y in zip(c, self.look(s[0])[2])])

    def lights(self, every):
        """every: all levels' meshes. One light for a texture, or two where its faces differ; none, so that it stays plain, if its pattern is fainter than their difference"""
        found = {}
        for meshes in every:
            for m in meshes:
                for p, c, _, _ in m['faces']:
                    if getattr(c, 'skin', None):
                        found.setdefault(c.skin[0], []).append((models.area(p), self.tint(c)))
        self.light = {}
        for path, l in found.items():
            w, t = np.array([a for a, _ in l]), np.array([q for _, q in l])
            mean = (t * w[:, None]).sum(0) / w.sum()
            bright = float(self.look(path)[2] @ LUMA)
            spread = math.sqrt((w * (((t - mean) @ LUMA) ** 2)).sum() / w.sum()) * bright
            strong = self.look(path)[3]
            if strong < .035 or strong < .12 and spread > .4 * strong:
                self.light[path] = []
            elif spread > .06:
                self.light[path] = [q for q in self.S['means'](t, w, 2)[0]]
            else:
                self.light[path] = [mean]

    def kind(self, c):
        """which of a texture's lights a face has"""
        if not getattr(c, 'skin', None) or not self.light.get(c.skin[0]):
            return None
        t, l = self.tint(c), self.light[c.skin[0]]
        return c.skin[0], min(range(len(l)), key=lambda i: ((l[i] - t) ** 2).sum())

    def level(self, name, meshes):
        rd = lambda e: open('%s/%s.%s' % (self.world, name, e), 'rb').read()
        t, maps, polys, verts, w = rd('tex'), bytearray(rd('maps')), rd('polys'), rd('verts'), rd('pal')
        w0 = w
        pal = np.array([[(struct.unpack_from('<H', w, 2 * k)[0] >> s & 31) / 31 for s in (0, 5, 10)] for k in range(192)])
        tex = [[struct.unpack_from('<H', t, 2 + 18 * i)[0], list(t[4 + 18 * i:20 + 18 * i]), 0.] for i in range(t[0])]
        known = [k for k in range(192) if pal[k].any() or any(k in q[1] for q in tex)]
        for i in range(0, len(polys), 20):
            m = struct.unpack_from('<H', polys, i + 18)[0]
            if m and polys[i] & 15:
                v = [struct.unpack_from('<3h', verts, struct.unpack_from('<H', polys, i + 8 + 2 * k)[0]) for k in range(polys[i] & 15)]
                tex[struct.unpack_from('<H', maps, m - 1 + 16)[0] >> 3][2] += models.area(v)
        want = {}
        for m in meshes:
            for p, c, _, _ in m['faces']:
                s = self.kind(c)
                if s:
                    want[s] = want.get(s, 0) + models.area(p)
        want = sorted(((self.look(k[0])[3] * math.sqrt(a) * (.3 if k[1] and (k[0], 0) in want else 1), k, self.light[k[0]][k[1]]) for k, a in want.items()), key=lambda q: (-q[0], q[1]))
        mean = lambda q: q[3] if len(q) > 3 else pal[q[1]].T @ self.weights(q[0])
        to, free, out, at = {i: i for i in range(len(tex))}, [], [], {}
        keep = whole(len(tex))
        for value, key, tint in want:
            path = key[0]
            colour = self.look(path)[2] * tint
            n = self.number.setdefault(path, len(self.names))
            if n == len(self.names):
                self.names.append(path)
            same = [i for i in set(to.values()) - set(free) if tex[i][0] == n and (abs(mean(tex[i]) - colour) < .13).all()]
            if same:
                at[key] = min(same, key=lambda i: (abs(mean(tex[i]) - colour)).sum())
                continue
            if not free and len(tex) < 44 and whole(len(tex) + 1) == keep:
                tex.append([0, [0] * 16, 0.])
                to[len(tex) - 1] = len(tex) - 1
                free.append(len(tex) - 1)
            if not free:
                live = sorted(set(to.values()) - set(free))
                taken = set(at.values())
                pairs = [(min(tex[a][2], tex[b][2]) ** .7 * ((mean(tex[a]) - mean(tex[b])) ** 2).sum(), a, b) for a in live for b in live if a < b and tex[a][0] == tex[b][0] and not (a in taken and b in taken)]
                if pairs:
                    lost, a, b = min(pairs)
                    if tex[b][2] > tex[a][2] and a not in taken or b in taken:
                        tex[a] = tex[b][:2] + [tex[a][2]] + tex[b][3:]
                    tex[a][2] += tex[b][2]
                    to = {i: a if k == b else k for i, k in to.items()}
                    for q in [q for q in at if at[q] == b]:
                        at[q] = a
                    free.append(b)
                else:                   # one of the level's that is hardly seen, if this one is seen more
                    b = min((i for i in live if i not in taken and i >= keep), key=lambda i: self.look(self.names[tex[i][0]])[3] * math.sqrt(tex[i][2]), default=None)
                    if b is None or self.look(self.names[tex[b][0]])[3] * math.sqrt(tex[b][2]) * 1.5 > value:
                        other = (path, 1 - key[1])
                        if other in at:
                            at[key] = at[other]
                        else:
                            out.append(path)
                        continue
                    self.report.append('%s: %s (%d) makes room for %s (%d)' % (name, self.names[tex[b][0]], tex[b][2], path, value))
                    to = {i: None if k == b else k for i, k in to.items()}
                    free.append(b)
            k = free.pop()
            tex[k] = [n, None, 0., colour, path, tint]
            at[key] = k
            to[('new', key)] = k
        if out:
            self.report.append('%s: no place for %s' % (name, ', '.join(out)))
        # colours that only the light variants had which are gone: for these textures
        live = set(k for k in to.values() if k is not None)
        used = {c for k in live if tex[k][1] for c in tex[k][1]}
        spare = [k for k in range(FLAT, 188) if k not in used]
        new = [k for k in live if tex[k][1] is None]
        if spare and new:
            pts, wt = [], []
            for k in new:
                c, w, _, _ = self.look(tex[k][4])
                p = np.clip(c * tex[k][5], 0, 1)
                far = ((p[:, None] - pal[sorted(used | set(range(FLAT)))][None]) ** 2).sum(2).min(1)
                pts.append(p)
                wt.append((w + .02) * np.sqrt(far + 1e-6))
            c, _ = self.S['means'](np.concatenate(pts), np.concatenate(wt), len(spare))
            w = bytearray(w0)
            for k, q in zip(spare, c):
                v = [int(round(x * 31)) for x in np.clip(q, 0, 1)]
                pal[k] = np.array(v) / 31
                struct.pack_into('<H', w, 2 * k, v[0] | v[1] << 5 | v[2] << 10)
            w0 = bytes(w)
            known = sorted(set(range(FLAT)) & set(known) | used | set(spare[:len(c)]))
        for k in new:
            tex[k][1] = self.colours(tex[k][4], tex[k][5], pal, known)
        open('%s/%s.pal' % (self.data, name), 'wb').write(w0)
        self.now = getattr(self, 'now', {})
        self.now[name] = dict(tex=tex, to=to, at=at, maps=maps, polys=bytearray(polys), keep=keep, verts=verts, pal=pal)

    def weights(self, n):
        return self.look(self.names[n])[1]

    def colours(self, path, tint, pal, known):
        """as import_world.py's: the nearest of the level's, all moved until the mean is right"""
        c, w, _, _ = self.look(path)
        p, q = np.clip(c * tint, 0, 1), pal[known]
        s, best = np.zeros(3), None
        for _ in range(6):
            d = p[:, None] + s - q[None]
            a = ((d ** 2).sum(2) + .6 * (d @ LUMA) ** 2).argmin(1)
            miss = (w[:, None] * (p - q[a])).sum(0)
            e = (miss ** 2).sum() + .3 * (w[:, None] * (p - q[a]) ** 2).sum()
            if best is None or e < best[0]:
                best = e, a
            s = s + miss * .5
        return [known[k] for k in best[1]]

    def arrange(self):
        """the same place in all levels for what several of them have; then the files"""
        users = {}
        for n, l in self.now.items():
            for p in l['at']:
                users.setdefault(p, []).append(n)
        place = {}
        for p in sorted((p for p in users if len(users[p]) > 1), key=lambda p: (-len(users[p]), p)):
            for s in range(43, 0, -1):
                if all(place.get(q) != s for q in place if set(users[q]) & set(users[p])):
                    place[p] = s
                    break
        for n, l in self.now.items():
            tex, order = l['tex'], list(range(len(l['tex'])))           # order[new] = old
            fixed = set()
            for p, k in l['at'].items():
                s = place.get(p)
                if s is None or s >= len(tex) or s < l['keep'] or k < l['keep'] or k in fixed:
                    continue
                i = order.index(k)
                order[i], order[s] = order[s], order[i]
                fixed.add(k)
            new = {k: i for i, k in enumerate(order)}
            maps = l['maps']
            for i in range(0, len(maps), 20):
                k = l['to'][struct.unpack_from('<H', maps, i + 16)[0] >> 3]
                struct.pack_into('<H', maps, i + 16, 8 * new[k] if k is not None else 8 * 44)       # 44: tools/squeeze.c takes the polygon's texture away
            for p, k in l['at'].items():
                self.slot[n, p] = new[k]
            open('%s/%s.tex1' % (self.data, n), 'wb').write(bytes([len(tex), whole(len(tex))]) + b''.join(struct.pack('<H16B', tex[k][0], *(tex[k][1] or [0] * 16)) for k in order))
        b = open(self.data + '/textures.bin', 'rb').read()[:680 * self.old]
        for p in self.names[self.old:]:
            a = np.array(self.S['shrunk'](p)[1])
            a[:1024] = 0            # never whole: arrange() keeps those places for the level's
            b += bytes(int(x) | int(y) << 4 for x, y in zip(a[::2], a[1::2]))
        open(self.data + '/textures.bin', 'wb').write(b)
        for i in range(0, len(b), 680 * 64):        # as test/world.sh has them for tools/crunch.c
            open(self.data + '/textures%d.parts' % (i // 680 // 64), 'wb').write(b''.join(struct.pack('<II', 0x0D430800, 680) + b[j:j + 680] for j in range(i, min(len(b), i + 680 * 64), 680)))
        print('%d textures of what moves, %d of them new' % (len(users), len(self.names) - self.old))
        for r in self.report:
            print(r)

    def home(self, name, rows, meshes):
        """rows: what the level itself shows until it moves (game/objects.c, in_level): its polygons that had no place for their texture have now one. After arrange()"""
        l, many = self.now[name], 0
        polys, verts, maps = l['polys'], l['verts'], l['maps']
        for x, y, z, yaw, m in rows:
            s, c = math.sin(yaw * math.pi / 32768), math.cos(yaw * math.pi / 32768)
            turn = lambda v: (v[0] * c + v[2] * s, v[1], v[2] * c - v[0] * s)
            for f in meshes[m]['faces']:
                key = self.kind(f[1])
                if not key or (name, key) not in self.slot:
                    continue
                n = turn(f[3])
                p = [tuple(a + b for a, b in zip(turn(v), (x, y, z))) for v in f[0]]
                box = [(min(v[k] for v in p) - 2, max(v[k] for v in p) + 2) for k in range(3)]
                d = sum(a * b for a, b in zip(n, p[0]))
                ids = max(((0, k, k + 1) for k in range(1, len(p) - 1)), key=lambda q: models.area([p[i] for i in q]))
                g = [models.solve([p[i] for i in ids], [f[1].skin[1][i][j] for i in ids]) for j in (0, 1)]
                one = [dict(tex=key[0], uv=tuple((q[:3], q[3]) for q in g), v=list(range(len(p))), group=0, room=0)]
                self.S['inside'](one, p)
                v = [[int(round(q * (1 << 21))) for q in a] for a, _ in one[0]['uv']]
                if max(abs(q) for a in v for q in a) > 32767:
                    continue
                look = np.clip(self.look(key[0])[2] * self.light[key[0]][key[1]], 0, 1)
                flat = min((k for k in range(FLAT) if l['pal'][k].any()), key=lambda k: ((l['pal'][k] - look) ** 2 * [3, 6, 1]).sum())
                for i in range(0, len(polys), 20):
                    if struct.unpack_from('<H', polys, i + 18)[0] or not polys[i] & 15:
                        continue
                    N = struct.unpack_from('<3h', polys, i + 2)
                    if sum(a * b for a, b in zip(n, N)) < 16384 * .999:
                        continue
                    w = [struct.unpack_from('<3h', verts, struct.unpack_from('<H', polys, i + 8 + 2 * k)[0]) for k in range(polys[i] & 15)]
                    if all(lo <= q[k] <= hi for q in w for k, (lo, hi) in enumerate(box)) and all(abs(sum(a * b for a, b in zip(n, q)) - d) < 2 for q in w):
                        struct.pack_into('<H', polys, i + 18, 1 + len(maps))
                        polys[i + 1] = flat
                        maps += struct.pack('<6h', *v[0], *v[1]) + struct.pack('<HHHH', *(int(round((a - math.floor(a)) * 65536)) & 65535 for _, a in one[0]['uv']), 8 * self.slot[name, key],
                                                                                      sum(a * b for a, b in zip(N, w[0])) & 65535)
                        many += 1
        if many:
            print('%s: %d polygons of what moves later have their texture' % (name, many))

    def write(self):
        for n, l in self.now.items():
            open('%s/%s.maps1' % (self.data, n), 'wb').write(l['maps'])
            open('%s/%s.polys1' % (self.data, n), 'wb').write(l['polys'])

    def map(self, name, face, N):
        """a face's record, or None: it is plain"""
        p, c, _, _ = face
        s, key = getattr(c, 'skin', None), self.kind(c)
        if not key or (name, key) not in self.slot:
            return None
        k = max(range(1, len(p) - 1), key=lambda k: models.area([p[0], p[k], p[k + 1]]))
        ids = (0, k, k + 1)
        g = [models.solve([p[i] for i in ids], [s[1][i][c] for i in ids]) for c in (0, 1)]
        one = [dict(tex=s[0], uv=tuple((q[:3], q[3]) for q in g), v=list(range(len(p))), group=0, room=0)]
        self.S['inside'](one, p)
        b = b''
        for q, _ in one[0]['uv']:
            v = [int(round(x * (1 << 21))) for x in q]
            if max(map(abs, v)) > 32767:
                return None
            b += struct.pack('<3h', *v)
        D = sum(x * y for x, y in zip(N, p[0]))
        return b + struct.pack('<HHHH', *(int(round((a - math.floor(a)) * 65536)) & 65535 for _, a in one[0]['uv']), 8 * self.slot[name, key], D & 65535)
