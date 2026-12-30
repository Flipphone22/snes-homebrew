#!/usr/bin/env python3
"""models.py: the decomp's object models as triangles in their own coordinates (geo layouts with their moves, turns and scales),
joined to flat polygons of few colours; and the objects' collision. For tools/objects.py."""
import math
import os
import re
import sys

import placed


class Models:
    def __init__(self, gba, romfile):
        sys.path.insert(0, gba + '/tools')
        import import_rom as I
        import n64gfx
        self.I, self.N = I, n64gfx
        placed.only_us(n64gfx)
        import inspect          # a list called by another may use the corners that one loaded
        space = dict(vars(n64gfx), KEPT=[None] * 32)
        exec(inspect.getsource(n64gfx.run_dl).replace('vbuf = [None] * 32', 'vbuf = KEPT'), space)
        self.run_dl = space['run_dl']
        self.d = placed.Decomp(gba)
        self.root = self.d.root
        self.romfile = romfile
        rom, _ = I.normalize_rom(open(romfile, 'rb').read())
        self.assets = I.Assets(rom, I.identify(rom, self.root)[0], self.root)
        self.syms, self.layouts, self.cols = {}, {}, {}
        self.behaviours()
        main = self.d.scripts.get('level_main_scripts_entry', [])
        self.common = {self.d.value(a[0]): ('geo', a[1]) if c.endswith('GEO') else ('dl', a[1], a[2]) for c, a in main if c in ('LOAD_MODEL_FROM_GEO', 'LOAD_MODEL_FROM_DL')}

    def behaviours(self):
        src = placed.read(self.root + '/data/behavior_data.c')
        self.bhv = {n: list(placed.calls(b)) for n, b in re.findall(r'BehaviorScript\s+(\w+)\[\]\s*=\s*\{(.*?)\n\};', src, re.S)}

    def sources(self, lev):
        """display lists and layouts of the actors and one level"""
        if lev not in self.syms:
            s = self.N.Symbols(self.root)
            s.load_tree('actors', r'.*\.c$')
            s.load_tree('levels/%s' % lev, r'.*\.c$')
            s.load_tree('bin', r'.*\.c$')
            geo = ''
            for top in ('actors', 'levels/%s' % lev):
                for dp, _, fs in os.walk(self.root + '/' + top):
                    for f in fs:
                        if 'geo' in f and f.endswith('.c'):
                            geo += placed.us(open(os.path.join(dp, f)).read()) + '\n'
            self.syms[lev], self.layouts[lev] = s, self.N.parse_geo(geo)
        return self.syms[lev], self.layouts[lev]

    def triangles(self, lev, model, case=0):
        """model: ('geo', name) or ('dl', name, layer). Triangles with positions moved to where the layout has them"""
        syms, layouts = self.sources(lev)
        out = []

        def dl(name, layer, m):
            def emit(t):
                t['v'] = [dict(v, pos=[sum(m[r][c] * v['pos'][c] for c in range(3)) + m[r][3] for r in range(3)]) for v in t['v']]
                t['m'] = m
                out.append(t)
            self.run_dl(syms, name, self.N.State(), emit, layer)

        def mul(a, b):
            return [[sum(a[r][k] * (b[k][c] if k < 3 else (0, 0, 0, 1)[c]) for k in range(4)) for c in range(4)] for r in range(3)]

        def move(x, y, z):
            return [[1, 0, 0, x], [0, 1, 0, y], [0, 0, 1, z]]

        def turn(p, w, r):      # as mtxf_rotate_zxy_and_translate: roll, pitch, yaw
            p, w, r = (math.radians(v) for v in (p, w, r))
            rz = [[math.cos(r), -math.sin(r), 0, 0], [math.sin(r), math.cos(r), 0, 0], [0, 0, 1, 0]]
            rx = [[1, 0, 0, 0], [0, math.cos(p), -math.sin(p), 0], [0, math.sin(p), math.cos(p), 0]]
            ry = [[math.cos(w), 0, math.sin(w), 0], [0, 1, 0, 0], [-math.sin(w), 0, math.cos(w), 0]]
            return mul(ry, mul(rx, rz))
        num = self.d.num

        def walk(nodes, m):
            for cmd, a, kids in nodes or []:
                n = m
                if cmd == 'GEO_DISPLAY_LIST':
                    dl(a[1], a[0], m)
                elif cmd in ('GEO_SCALE', 'GEO_SCALE_WITH_DL'):
                    s = num(a[1]) / 65536
                    n = mul(m, [[s, 0, 0, 0], [0, s, 0, 0], [0, 0, s, 0]])
                elif cmd == 'GEO_ANIMATED_PART':
                    n = mul(m, move(*(num(v) for v in a[1:4])))
                    if a[4] != 'NULL':
                        dl(a[4], a[0], n)
                elif cmd in ('GEO_TRANSLATE_NODE', 'GEO_TRANSLATE_NODE_WITH_DL', 'GEO_TRANSLATE', 'GEO_TRANSLATE_WITH_DL'):
                    n = mul(m, move(*(num(v) for v in a[1:4])))
                    if len(a) > 4 and a[4] != 'NULL':
                        dl(a[4], a[0], n)
                elif cmd in ('GEO_TRANSLATE_ROTATE', 'GEO_TRANSLATE_ROTATE_WITH_DL'):
                    v = [num(x) for x in a[1:7]]
                    n = mul(m, mul(move(*v[:3]), turn(*v[3:])))
                    if len(a) > 7:
                        dl(a[7], a[0], n)
                elif cmd in ('GEO_ROTATION_NODE', 'GEO_ROTATION_NODE_WITH_DL'):
                    n = mul(m, turn(*(num(x) for x in a[1:4])))
                    if len(a) > 4:
                        dl(a[4], a[0], n)
                elif cmd == 'GEO_ROTATE_Y':
                    n = mul(m, turn(0, num(a[1]), 0))
                elif cmd == 'GEO_BRANCH_AND_LINK':
                    walk(geo_tree(layouts, a[0]), n)
                if cmd == 'GEO_SWITCH_CASE':
                    walk(kids[min(case, len(kids) - 1):][:1], n)
                elif cmd == 'GEO_SHADOW' or not cmd.startswith('GEO_RENDER_RANGE'):
                    ranges = [k for k in kids if k[0] == 'GEO_RENDER_RANGE']
                    near = min(ranges, key=lambda k: num(k[1][0])) if ranges else None
                    walk([k for k in kids if k[0] != 'GEO_RENDER_RANGE' or k is near], n)
                else:
                    walk(kids, n)
        unit = move(0, 0, 0)
        if model[0] == 'dl':
            dl(model[1], model[2], unit)
        else:
            walk(geo_tree(layouts, model[1]), unit)
        return [t for t in out if all(v is not None for v in t['v'])]

    def skin(self, t, p):
        """the texture of a triangle whose corners are at p: (path, u's and v's change with x, y, z and what they are at the origin, its light), or None:
        as tools/import_world.py has it for the levels' polygons. path +: 2 x 2 of it in one, |: what is seen through is dark"""
        st = t['state']
        path = st['texture']
        if not path or path.startswith('?') or st['texgen'] or area(p) < 200:
            return None
        w, h, _ = self.assets.texture(path)
        uv = [[t['v'][k]['uv'][c] * st['tex_scale'][c] / 32 / (w, h)[c] for k in range(3)] for c in (0, 1)]
        if any(st.get(k) and (min(q) < -.2 or max(q) > 1.2) for k, q in (('clamp_s', uv[0]), ('clamp_t', uv[1]))):
            return None
        g = [solve(p, q) for q in uv]
        steep = max(math.sqrt(sum(x * x for x in k[:3])) for k in g)
        if not 0 < steep < 1 / 35:
            return None
        if t['layer'] == 'LAYER_ALPHA' or 'RGBA' in st['combine'] or 'IA' in st['combine']:
            path += '|'
        if steep > 1 / 70:
            path, g = path + '+', [[x / 2 for x in k] for k in g]
        if 'MODULATE' in st['combine']:
            tint = [sum(sum(q[c] for q in self.I.shade_of(t, k, True)[:2]) for k in range(3)) / 3 for c in range(3)]
        else:
            tint = [1.0] * 3 if 'DECAL' in st['combine'] else None
        return path, g, tint

    def flat(self, tris, tolerance=.09, least=0.0, scale=1.0, skins=False):
        """polygons (corners as integers, colour 0-1, seen from both sides), triangles in one plane and of about one colour joined. skins: and of one texture; their
        colours have .skin then: path, u and v at each corner, light"""
        if skins:
            return self.skinned(tris, tolerance, least)
        I, polys = self.I, []
        for t in tris:
            p = [tuple(int(round(x * scale)) for x in v['pos']) for v in t['v']]
            n = I.face_normal(p)
            if n is None:
                continue
            c, _, cov = I.tri_color(t, self.assets, bake=True)
            if cov < .4:
                continue
            polys.append([p, c, not t['state'].get('cull', True), n])
        changed = True
        while changed:
            changed = False
            for i in range(len(polys)):
                j = i + 1
                while j < len(polys):
                    q = join(polys[i], polys[j], tolerance)
                    if q:
                        polys[i] = q
                        del polys[j]
                        changed = True
                    else:
                        j += 1
        return [p for p in polys if area(p[0]) > least]

    def skinned(self, tris, tolerance, least):
        I, polys = self.I, []
        for t in tris:
            p = [tuple(int(round(x)) for x in v['pos']) for v in t['v']]
            n = I.face_normal(p)
            if n is None:
                continue
            c, _, cov = I.tri_color(t, self.assets, bake=True)
            if cov < .4:
                continue
            polys.append([[p, c, not t['state'].get('cull', True), n], self.skin(t, p)])

        def joined(a, b):
            if (a[1] is None) != (b[1] is None):
                return None
            if a[1] is None:
                q = join(a[0], b[0], tolerance)
                return q and [q, None]
            if a[1][0] != b[1][0]:
                return None
            for q in b[0][0]:
                for g, k in zip(a[1][1], b[1][1]):
                    d = at(g, q) - at(k, q)
                    if abs(d - round(d)) > .04:
                        return None
            q = join(a[0], b[0], 9)
            if not q:
                return None
            x, y = area(a[0][0]), area(b[0][0])
            ta, tb = a[1][2], b[1][2]
            return [q, (a[1][0], a[1][1], ta and tb and [(i * x + j * y) / (x + y) for i, j in zip(ta, tb)])]
        changed = True
        while changed:
            changed = False
            for i in range(len(polys)):
                j = i + 1
                while j < len(polys):
                    q = joined(polys[i], polys[j])
                    if q:
                        polys[i] = q
                        del polys[j]
                        changed = True
                    else:
                        j += 1
        out = []
        for (p, c, d, n), s in polys:
            if area(p) > least:
                c = Color(c)
                c.skin = s and (s[0], [tuple(at(g, q) for g in s[1]) for q in p], s[2])
                out.append([p, c, d, n])
        return out

    def collision(self, name):
        """(corners, [(type, a, b, c)])"""
        if not self.cols:
            for top in ('actors', 'levels'):
                for dp, _, fs in os.walk(self.root + '/' + top):
                    for f in fs:
                        if 'collision' in f and '/areas/' not in dp.replace('\\', '/') + '/':
                            for n, b in re.findall(r'Collision\s+(\w+)\[\]\s*=\s*\{(.*?)\};', placed.read(os.path.join(dp, f)), re.S):
                                self.cols[n] = b
                        elif 'collision' in f:
                            for n, b in re.findall(r'Collision\s+(\w+)\[\]\s*=\s*\{(.*?)\};', placed.read(os.path.join(dp, f)), re.S):
                                self.cols[n] = b
        v, t, kind = [], [], None
        for c, a in placed.calls(self.cols[name]):
            if c == 'COL_VERTEX':
                v.append(tuple(self.d.num(x) for x in a))
            elif c == 'COL_TRI_INIT':
                kind = a[0]
            elif c in ('COL_TRI', 'COL_TRI_SPECIAL'):
                t.append((kind,) + tuple(self.d.num(x) for x in a[:3]))
        return v, t


def geo_tree(layouts, name):
    """as n64gfx's, but nodes opened twice are kept"""
    cmds, pos = layouts[name], 0

    def level():
        nonlocal pos
        nodes = []
        while pos < len(cmds):
            cmd, a = cmds[pos]
            pos += 1
            if cmd == 'GEO_CLOSE_NODE':
                return nodes
            if cmd in ('GEO_RETURN', 'GEO_END'):
                continue
            if cmd == 'GEO_OPEN_NODE':
                kids = level()
                (nodes[-1][2] if nodes else nodes).extend(kids)
            elif cmd == 'GEO_BRANCH':
                nodes.extend(geo_tree(layouts, a[1]))
            else:
                nodes.append((cmd, a, []))
        return nodes
    return level()


class Color(list):
    skin = None


def solve(p, q):
    """as tools/import_world.py's: how q changes with x, y, z in the plane of the triangle p, and what it is at the origin"""
    a, b = sub(p[1], p[0]), sub(p[2], p[0])
    aa, ab, bb = (sum(x * y for x, y in zip(m, n)) for m, n in ((a, a), (a, b), (b, b)))
    d = aa * bb - ab * ab
    r, s = q[1] - q[0], q[2] - q[0]
    k, l = (r * bb - s * ab) / d, (s * aa - r * ab) / d
    g = [k * x + l * y for x, y in zip(a, b)]
    return g + [q[0] - sum(x * y for x, y in zip(g, p[0]))]


def at(g, p):
    return g[0] * p[0] + g[1] * p[1] + g[2] * p[2] + g[3]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def area(p):
    s = [0, 0, 0]
    for i in range(1, len(p) - 1):
        c = cross(sub(p[i], p[0]), sub(p[i + 1], p[0]))
        s = [a + b for a, b in zip(s, c)]
    return math.sqrt(sum(x * x for x in s)) / 2


def join(p, q, tol, most=4):
    (a, ca, da, na), (b, cb, db, nb) = p, q
    if da != db or sum(x * y for x, y in zip(na, nb)) < .999 or max(abs(x - y) for x, y in zip(ca, cb)) > tol:
        return None
    for i in range(len(a)):
        for j in range(len(b)):
            if a[i] == b[(j + 1) % len(b)] and a[(i + 1) % len(a)] == b[j]:
                r = [a[(i + 1 + k) % len(a)] for k in range(len(a))] + [b[(j + 2 + k) % len(b)] for k in range(len(b) - 2)]
                k = 0
                while k < len(r) and len(r) > 3:
                    e, f = sub(r[k], r[k - 1]), sub(r[(k + 1) % len(r)], r[k])
                    c = cross(e, f)
                    s = sum(x * y for x, y in zip(c, na)) / (math.sqrt(sum(x * x for x in e) * sum(x * x for x in f)) + 1e-9)
                    if s < -.002:
                        return None
                    if s < .002:
                        del r[k]
                        k = 0
                    else:
                        k += 1
                if len(r) > most:
                    return None
                wa, wb = area(a), area(b)
                return [r, [(x * wa + y * wb) / (wa + wb) for x, y in zip(ca, cb)], da, na]
    return None


if __name__ == '__main__':
    M = Models(sys.argv[1], sys.argv[2])
    seen = {}
    for l in placed.AREAS:
        lev = M.d.split(l)[0]
        for o in M.d.area(l)[0]:
            g = o['geo'] or M.common.get(M.d.value(o['model']))
            k = (o['bhv'], g)
            if g and k not in seen:
                seen[k] = lev
    for (b, g), lev in sorted(seen.items()):
        c = [a[0] for n, a in M.bhv.get(b, []) if n == 'LOAD_COLLISION_DATA']
        try:
            t = M.triangles(lev, g)
            p = M.flat(t)
            size = [(min(v[i] for q in p for v in q[0]), max(v[i] for q in p for v in q[0])) for i in range(3)] if p else ''
            print('%-32s %-30s %4d tris %3d polys %3d corners %s' % (b[3:], g[1][:30], len(t), len(p), len({v for q in p for v in q[0]}), size), end=' ')
            if c:
                v, tt = M.collision(c[0])
                print('| %s %d corners %d tris' % (c[0], len(v), len(tt)), end='')
            print()
        except Exception as e:
            print('%-32s %-30s FAILED %r' % (b[3:], g[1], e))
