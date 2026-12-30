#!/usr/bin/env python3
"""import_world.py GBA ROM OUT.c LEVEL...: the levels' look with textures, for tools/build_world.c

Like sm64-gba's import_rom.py (which it uses), but the colours are divided: FLAT colours for
everything, and the rest of the 192 for the texels of textures that are used near. Every texture becomes 32 x 32, 16 x 16, 8 x 8 and 4 x 4 texels
in 16 colours, the same for all levels; a level has variants of them for clearly different light: 16 colours of its palette each. For each triangle: which
texture, and its u and v as linear functions of the position in the world (periods of the texture).
What it makes comes from your ROM: keep it to yourself."""
import hashlib
import math
import os
import pickle
import sys

import numpy as np

gba, romfile, outfile = sys.argv[1:4]
SCENES = os.environ.get('SCENES', '')     # tools/objects.py's
LEVELS = sys.argv[4:]
sys.path.insert(0, gba + '/tools')
import import_rom as I  # noqa: E402
import n64gfx  # noqa: E402
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import movtex  # noqa: E402
import placed  # noqa: E402
placed.only_us(n64gfx)

FLAT = 72
DEEP = 240      # the colour below the horizon, that of the lava that is everywhere below: from afar it need not be drawn (game/render.c)
PLAIN = ('lll', 'bitfs')    # there it has no texture near by either: too slow, so that nothing would be left for the platforms
SIGN = 'wooden_signpost_front'
LAVA = ('lll', 'lll2', 'bitfs', 'bowser_2')
MOST = 44
TEXELS = 192 - FLAT
decomp = gba + '/sm64'
rom, order = I.normalize_rom(open(romfile, 'rb').read())
ver, sha = I.identify(rom, decomp)
assets = I.Assets(rom, ver, decomp)


# Objects that the decomp shows by code are left out (pyramid's top, trees), as are ones it does not know
_tree = n64gfx.geo_tree


def geo_tree(layouts, geo):
    try:
        return _tree(layouts, geo)
    except KeyError:
        return None


def static_dls(nodes, lod, out=None):
    """as n64gfx's; but what turns to the camera is left out, and nodes with only code in them are passed"""
    out = [] if out is None else out
    ranges = [n for n in nodes or [] if n[0] == 'GEO_RENDER_RANGE']
    pick = ranges and (min if lod == 'near' else max)(ranges, key=lambda n: n64gfx.num(n[1][0]))
    for node in nodes or []:
        cmd, args, kids = node
        if cmd == 'GEO_RENDER_RANGE' and node is not pick or 'BILLBOARD' in cmd:
            continue
        if cmd == 'GEO_DISPLAY_LIST':
            out.append((args[0], args[1]))
        static_dls(kids, lod, out)
    return out


_run = n64gfx.run_dl
_inside = []


def run_dl(syms, name, state, emit, layer=None):
    """n64gfx's; each triangle knows the display list it was called with"""
    top = not _inside
    if top:
        _inside.append(name)

    def tell(t):
        t['dl'] = _inside[0]
        emit(t)
    try:
        _run(syms, name, state, tell if top else emit, layer)
    finally:
        if top:
            _inside.pop()


n64gfx.run_dl = run_dl
n64gfx.static_dls = static_dls
n64gfx.geo_tree = geo_tree


def area_of(name):
    """ccm2: the second area of ccm; but bowser_1 is a level"""
    if name[-1] in '234' and os.path.isdir('%s/levels/%s' % (decomp, name[:-1])):
        return name[:-1], int(name[-1])
    return name, 1


def means(points, weights, k, rounds=14):
    """k-means as import_rom.py's, with numpy: k x 3 centres, the points' numbers"""
    p, w = np.asarray(points, float), np.asarray(weights, float)
    if len(p) <= k:
        return p.copy(), np.arange(len(p))
    c = [p[np.argmax(w)]]
    d = ((p - c[0]) ** 2).sum(1)
    while len(c) < k:
        c.append(p[np.argmax(d * np.sqrt(w))])
        d = np.minimum(d, ((p - c[-1]) ** 2).sum(1))
    c = np.array(c)
    for _ in range(rounds):
        a = ((p[:, None] - c[None]) ** 2).sum(2).argmin(1)
        for j in range(k):
            m = a == j
            if w[m].sum() > 0:
                c[j] = (p[m] * w[m, None]).sum(0) / w[m].sum()
    return c, ((p[:, None] - c[None]) ** 2).sum(2).argmin(1)


def shrunk(path):
    """the texture as 32 x 32, 16 x 16, 8 x 8, 4 x 4 averages in 16 colours for all: colours 16 x 3, numbers 1360, their weights, the mean"""
    path, four = path.rstrip('+'), path.endswith('+')       # +: 2 x 2 of it
    path, holes = path.rstrip('|'), path.endswith('|')
    p = '%s.tex.%s' % (outfile, hashlib.sha256((sha + path + ('holes' if holes else '') + ('four' if four else '')).encode()).hexdigest()[:20])
    if not os.path.exists(p):
        w, h, px = assets.texture(path)
        im = np.array(px, float).reshape(h, w, 4) / 255
        a, im = im[:, :, 3:], im[:, :, :3]
        if holes and a.min() < .5 < a.mean() + .4:       # what is seen through is dark here
            im = im * a + (1 - a) * .45 * (im * a).sum((0, 1)) / max(a.sum(), 1)
        for ax, n in ((0, h), (1, w)):
            if n > 32:
                im = (im.reshape((32, n // 32, w, 3)).mean(1) if ax == 0 else im.reshape((32, 32, n // 32, 3)).mean(2))
            elif n < 32:
                im = np.repeat(im, 32 // n, ax)
        if four:
            im = np.tile((im[::2, ::2] + im[1::2, ::2] + im[::2, 1::2] + im[1::2, 1::2]) / 4, (2, 2, 1))
        every = [im]
        while every[-1].shape[0] > 4:
            t = every[-1]
            every.append((t[::2, ::2] + t[1::2, ::2] + t[::2, 1::2] + t[1::2, 1::2]) / 4)
        pts = np.concatenate([e.reshape(-1, 3) for e in every])
        wt = np.concatenate([np.full(e.shape[0] ** 2, 1024. / e.shape[0] ** 2 * f) for e, f in zip(every, (1, 1, .6, .4))])
        c, a = means(pts, wt, 16)
        c = np.concatenate([c, np.zeros((16 - len(c), 3))])
        n = np.bincount(a, wt, 16)
        pickle.dump((c, a.astype(np.uint8), n / n.sum(), im.reshape(-1, 3).mean(0)), open(p + '.%d' % os.getpid(), 'wb'))
        os.rename(p + '.%d' % os.getpid(), p)
    return pickle.load(open(p, 'rb'))


def solve(p, q):
    """the g in the plane of the triangle p with g . p[i] + c = q[i]: g, c"""
    a = [p[1][i] - p[0][i] for i in range(3)]
    b = [p[2][i] - p[0][i] for i in range(3)]
    aa, ab, bb = (sum(x * y for x, y in zip(m, n)) for m, n in ((a, a), (a, b), (b, b)))
    d = aa * bb - ab * ab
    r, s = q[1] - q[0], q[2] - q[0]
    k, l = (r * bb - s * ab) / d, (s * aa - r * ab) / d
    g = [k * a[i] + l * b[i] for i in range(3)]
    return g, q[0] - sum(g[i] * p[0][i] for i in range(3))


def seam(path, axis):
    """does the texture's end look different from its start, more than neighbours in it do?"""
    c, a = shrunk(path)[:2]
    m = np.array(c)[np.array(a[1024:1280]).reshape(16, 16)]         # the 16 x 16 one
    if axis == 0:
        m = m.transpose(1, 0, 2)
    return np.abs(m[0] - m[15]).mean() > 1.5 * np.abs(m[1:] - m[:-1]).mean() + .01


def dark_start(path, axis):
    """starts in black: its end must keep well away, on steep walls one step for the whole polygon goes far over it"""
    c, a = shrunk(path)[:2]
    m = np.array(c)[np.array(a[1024:1280]).reshape(16, 16)].mean(2)
    if axis == 0:
        m = m.T
    return m[0].mean() < .25 * m.mean()


def inside(tris, verts, edge=.08):
    """A surface with just one period of a texture, whose ends differ: a little away from them, as the coarse copies are rounded over the end"""
    same = {}
    for i, o in enumerate(tris):
        if o['tex'] and not o['tex'].endswith('+'):
            same.setdefault((o['tex'], o['group'], o['room']) + tuple(round(x, 6) for g in o['uv'] for x in g[0]) + tuple(round(g[1], 2) for g in o['uv']), []).append(i)
    count = 0
    for m in same.values():
        left = set(m)
        while left:                     # what hangs together
            part, ids = [left.pop()], set()
            ids |= set(tris[part[0]]['v'])
            more = True
            while more:
                add = [i for i in left if len(ids & set(tris[i]['v'])) >= 2]
                more = bool(add)
                for i in add:
                    left.discard(i)
                    part.append(i)
                    ids |= set(tris[i]['v'])
            new = list(tris[part[0]]['uv'])
            for c in (0, 1):
                g, at = new[c]
                q = [sum(x * y for x, y in zip(g, verts[k])) + at for k in ids]
                lo, hi = min(q), max(q)
                k = math.floor(lo + .01)
                end = edge
                if hi > k + 1.01 or hi - lo < .3 or not (lo < k + edge or hi > k + 1 - edge) or not seam(tris[part[0]]['tex'], c):
                    continue
                if dark_start(tris[part[0]]['tex'], c):
                    end = .2
                a, b = max(lo, k + edge), min(hi, k + 1 - end)
                s = (b - a) / (hi - lo)
                new[c] = ([x * s for x in g], at * s + a - lo * s)
            if new != list(tris[part[0]]['uv']):
                count += 1
                for i in part:
                    tris[i]['uv'] = tuple(new)
    return count


def level(name):
    tris, colors, weights, verts, vindex = [], [], [], [], {}
    lev, place = area_of(name)
    done = set()
    broken = 0
    scene = pickle.load(open('%s/%s.scene' % (SCENES, name), 'rb')) if SCENES else dict(tris=[], cluster={}, meshes=[])
    for t in n64gfx.level_triangles(decomp, lev, place) + movtex.triangles(decomp, lev, place) + scene['tris']:
        if any(v is None for v in t['v']):      # corners that another list would have loaded
            broken += 1
            continue
        p = [[int(round(x)) for x in v['pos']] for v in t['v']]
        key = (t['layer'],) + tuple(sorted(map(tuple, p)))
        if key in done:                 # rooms are there once for each room that they are seen from
            continue
        done.add(key)
        n = I.face_normal(p)
        if n is None:
            continue
        if 'plain' in t:
            t['state'] = dict(cull=not t['double'], texture=None)
        col, _, cov = (t['plain'], None, 1) if 'plain' in t else I.tri_color(t, assets, bake=True)
        if t['layer'] == 'LAYER_ALPHA' and cov < 0.5 or 'TRANSPARENT' in t['layer'] and (cov < 0.6 or t['state'].get('texgen')):      # texgen: the shine on the castle's mirror. The room behind it is there
            continue
        ids = []
        for v in p:
            key = tuple(v)
            if key not in vindex:
                vindex[key] = len(verts)
                verts.append(key)
            ids.append(vindex[key])
        st = t['state']
        e = [[p[k][i] - p[0][i] for i in range(3)] for k in (1, 2)]
        area = 0.5 * math.sqrt(sum((e[0][i] * e[1][j] - e[0][j] * e[1][i]) ** 2 for i, j in ((1, 2), (2, 0), (0, 1))))
        o = {'v': ids, 'flags': ('DECAL' in t['layer']) | (not st.get('cull', True)) << 1, 'n': n, 'area': area, 'tex': None,
             'room': t.get('room', scene['cluster'].get(t.get('dl'), 0)), 'group': t.get('group', 0)}
        path = st['texture']
        if path and not path.startswith('?') and not st['texgen'] and not o['flags'] & 1 and area > 500:
            w, h, _ = assets.texture(path)
            uv = [[t['v'][k]['uv'][c] * st['tex_scale'][c] / 32 / (w, h)[c] for k in range(3)] for c in (0, 1)]
            u, v = solve(p, uv[0]), solve(p, uv[1])
            steep = max(math.sqrt(sum(x * x for x in g[0])) for g in (u, v))
            # one that ends at its edge: only where the polygon stays inside, there is no end here
            out = any(st.get(k) and (min(q) < -.2 or max(q) > 1.2) for k, q in (('clamp_s', uv[0]), ('clamp_t', uv[1])))
            four = SIGN in path                 # 50 units high: more often than every 90 is too fine for 16 bits, so the sheet has four of it
            if four:
                u, v = (([x / 2 for x in g[0]], g[1] / 2) for g in (u, v))
                steep /= 2
            if 0 < steep < 1 / 90 and not out:
                if t['layer'] == 'LAYER_ALPHA' or 'RGBA' in st['combine'] or 'IA' in st['combine']:
                    path += '|'
                if four:
                    path += '+'
                o['tex'], o['uv'] = path, (u, v)
                # its light, apart from what part of the texture it shows
                if 'MODULATE' in st['combine']:
                    o['tint'] = [sum(sum(q[c] for q in I.shade_of(t, k, True)[:2]) for k in range(3)) / 3 for c in range(3)]
                else:
                    o['tint'] = [1.0] * 3 if 'DECAL' in st['combine'] else [min(2.5, col[c] / (shrunk(path)[3][c] + 1e-3)) for c in range(3)]
        tris.append(o)
        colors.append(col)
        weights.append(math.sqrt(area) + 1)
    print('%s: %d surfaces with a texture that ends at their edge' % (name, inside(tris, verts)))
    # the two halves of a rectangle show different parts of its texture: far away, without it, they have one colour for both
    half = {}
    for i, o in enumerate(tris):
        if not o['tex'] or o['group']:
            continue
        p = [np.array(verts[k], float) for k in o['v']]
        k = max(range(3), key=lambda k: ((p[k] - p[k - 2]) ** 2).sum())        # the longest side: k, k + 1
        half.setdefault((frozenset((o['v'][k], o['v'][k - 2])), o['tex']), []).append(i)
    pairs = 0
    for m in half.values():
        if len(m) == 2 and sum(a * b for a, b in zip(tris[m[0]]['n'], tris[m[1]]['n'])) > .99:
            a, b = (tris[i]['area'] for i in m)
            colors[m[0]] = colors[m[1]] = [(x * a + y * b) / (a + b) for x, y in zip(colors[m[0]], colors[m[1]])]
            pairs += 1
    if broken:
        print('%s: %d triangles without corners' % (name, broken), flush=True)
    # water: its boxes' surfaces, seen from both sides, in tiles so that they can be put in order with what stands in it
    through = sum(np.array(c) * w for c, w in zip(colors, weights)) / max(sum(weights), 1)      # what is seen through it, about
    for x0, z0, x1, z1, y, path, alpha, where in movtex.boxes(decomp, lev, place):
        tint = alpha + (1 - alpha) * through / (shrunk(path)[3] + 1e-3)
        tint = np.clip(tint, 0, 2)
        nx, nz = (max(1, round((b - a) / 1600)) for a, b in ((x0, x1), (z0, z1)))
        xs, zs = ([a + (b - a) * i // n for i in range(n + 1)] for a, b, n in ((x0, x1, nx), (z0, z1, nz)))
        for i in range(nx):
            for k in range(nz):
                q = []
                for p in ((xs[i], y, zs[k]), (xs[i], y, zs[k + 1]), (xs[i + 1], y, zs[k + 1]), (xs[i + 1], y, zs[k])):
                    if p not in vindex:
                        vindex[p] = len(verts)
                        verts.append(p)
                    q.append(vindex[p])
                for ids in (q[:3], [q[0], q[2], q[3]]):
                    area = (xs[i + 1] - xs[i]) * (zs[k + 1] - zs[k]) / 2
                    p = [verts[k] for k in ids]
                    uv = [where(q[0], q[2]) for q in p]
                    tris.append({'v': ids, 'flags': 2, 'n': [0.0, 1.0, 0.0], 'area': area, 'tex': path, 'uv': tuple(solve(p, [a[c] for a in uv]) for c in (0, 1)), 'tint': list(tint)})
                    colors.append(list(np.clip(shrunk(path)[3] * tint, 0, 1)))
                    weights.append(math.sqrt(area) + 1)
    # a variant of the texture for each plain colour its triangles have: its mean is that colour, so
    # that where the texture ends in the distance only the pattern ends
    for m in scene['meshes']:           # what moves has its colours among these too
        for c, a in m:
            colors.append(list(c))
            weights.append(math.sqrt(a) + 1)
    fc, fa = means(colors, weights, FLAT, 30)
    if SCENES:
        a, out = [int(x) for x in fa[len(tris):]], []
        for m in scene['meshes']:
            out.append(a[:len(m)])
            a = a[len(m):]
        pickle.dump(out, open('%s/%s.colors' % (SCENES, name), 'wb'))
    use = {}
    lit = [t for t in tris if t['tex']]
    lights = np.zeros((0, 3))
    if lit:
        lights, a = means([t['tint'] for t in lit], [math.sqrt(t['area']) + 1 for t in lit], 14)
        for t, i in zip(lit, a):
            t['light'] = int(i)
    lava = []
    for t, a in zip(tris, fa):
        t['color'] = int(a)
        if name in LAVA and t['tex'] and t['tex'].rstrip('|') == movtex.path_of(decomp, 'TEXTURE_LAVA') and t['n'][1] > .9:
            t['color'] = DEEP
            lava.append((t['area'], shrunk(t['tex'])[3] * t['tint']))
            if name in PLAIN:
                t['tex'] = None
        if t['tex']:
            t['key'] = (t['tex'], t['light'])
            use[t['key']] = use.get(t['key'], 0) + t['area']
    # up to MOST variants: the two of a texture between which least is lost become one, again and again; then the least used textures go
    group = {}
    for k in use:
        group.setdefault(k[0], []).append(k)
    become = {k: k for k in use}
    while sum(map(len, group.values())) > MOST and any(len(g) > 1 for g in group.values()):
        best = None
        for g in group.values():
            for a in range(len(g)):
                for b in range(a):
                    k, q = sorted((g[a], g[b]), key=lambda k: use[k])
                    lost = use[k] ** .7 * (((lights[k[1]] - lights[q[1]]) * shrunk(k[0])[3]) ** 2).sum()
                    if best is None or lost < best[0]:
                        best = lost, k, q
        _, k, q = best
        use[q] += use.pop(k)
        group[k[0]].remove(k)
        become = {a: q if b == k else b for a, b in become.items()}
    keys = sorted(use, key=lambda k: -use[k])[:MOST]
    for k in sorted(use, key=lambda k: -use[k])[MOST:]:
        print(name, 'without', k[0], 'area %d' % use[k], 'on %d' % sum(become[t['key']] == k for t in tris if t.get('key')), 'of doors, signs %d' % sum(become[t['key']] == k and t.get('group', 0) > 0 for t in tris if t.get('key')))
    for t in tris:
        if t.get('key'):
            t['key'] = become[t['key']]
    total = sum(use[k] for k in keys) or 1
    pts, wts = [], []
    for k in keys:
        c, _, n, mean = shrunk(k[0])
        pts.append(np.clip(c * lights[k[1]], 0, 1))
        wts.append(n * (use[k] / total + .004))
    if lava:
        print(name, 'lava', sum(a for a, _ in lava), 'colour', sum(a * np.array(c) for a, c in lava) / sum(a for a, _ in lava) * 31)
    deep = I.rgb15(list(np.clip(sum(a * np.array(c) for a, c in lava) / sum(a for a, _ in lava), 0, 1))) if lava else -1
    base = [list(c) for c in fc] + [[0.0] * 3] * (FLAT - len(fc))
    sky = I.sky_gradient(assets, I.level_background(decomp, lev) or 'water')
    centers = means(np.concatenate(pts), np.concatenate(wts), TEXELS - 4 * (name == 'castle_grounds'))[0] if pts else np.zeros((0, 3))
    allc = np.round(np.concatenate([np.array(base), centers]) * 31) / 31
    luts, off = [], []
    for p, w in zip(pts, wts):
        w, s = w / w.sum(), np.zeros(3)
        light, own = allc @ np.array([.3, .59, .11]), p @ np.array([.3, .59, .11])
        never = np.where((light < own.min() - .5 / 31) | (light > own.max() + .5 / 31), 1., 0.)      # darker or lighter than all of it
        if never.all():
            never[:] = 0
        best = None
        for _ in range(6):              # few colours: move all until the mean is right
            a = (((p[:, None] + s - allc[None]) ** 2).sum(2) + never).argmin(1)
            miss = (w[:, None] * (p - allc[a])).sum(0)
            e = (miss ** 2).sum()
            if best is None or e < best[0]:
                best = (e, a)
            s = s + miss * .7
        luts.append([int(x) for x in best[1]])
        off.append(math.sqrt(best[0]) * 31)
    index = {k: i for i, k in enumerate(keys)}
    for t in tris:
        t['tex'] = index.get(t.get('key'), -1)
    pal = [I.rgb15(list(c)) for c in allc] + [0] * (192 - len(allc))
    ground = {}
    for t in tris:
        if t['n'][1] > 0.7:
            ground[t['color']] = ground.get(t['color'], 0) + t['area']
    print('%-15s %4d corners, %4d triangles, %4d textured (%2.0f%% of the area), %d variants of %d textures, their means %.1f/31 off, at most %.1f' % (name, len(verts), len(tris),
          sum(t['tex'] >= 0 for t in tris), 100 * sum(t['area'] for t in tris if t['tex'] >= 0) / sum(t['area'] for t in tris), len(keys), len({k[0] for k in keys}), sum(off) / max(len(off), 1), max(off, default=0)))
    return dict(deep=deep, verts=verts, tris=tris, pal=pal, sky=[I.rgb15(c) for c in sky], ground=max(ground, key=ground.get) if ground else 0, luts=luts, src=[k[0] for k in keys], ntex=len(keys))


def tried(name):
    try:
        return kept(name)
    except Exception as e:
        import traceback
        print('FAILED', name, repr(e), traceback.format_exc()[-300:].replace('\n', ' | '), flush=True)


def kept(name):
    extra = open('%s/%s.scene' % (SCENES, name), 'rb').read() if SCENES else b''
    h = hashlib.sha256((sha + name + open(__file__).read()).encode() + extra).hexdigest()[:20]
    p = '%s.%s.%s' % (outfile, name, h)
    if not os.path.exists(p):
        d = level(name)
        pickle.dump(d, open(p + '.new', 'wb'))
        os.rename(p + '.new', p)
    return pickle.load(open(p, 'rb'))


from concurrent.futures import ProcessPoolExecutor  # noqa: E402
with ProcessPoolExecutor(int(os.environ.get("JOBS", 14))) as ex:
    done = list(ex.map(tried, LEVELS))
if None in done:
    sys.exit('%d levels failed' % done.count(None))
open(os.path.dirname(outfile) + '/deep.txt', 'w').write(''.join('%s %d\n' % (n, d['deep']) for n, d in zip(LEVELS, done)))    # for tools/pack.py
with open(outfile, 'w') as f:
    number = {}
    if os.environ.get('NUMBERS'):       # what each texture had for its number before, so that levels that are the same need not be made again; and for the next time
        number = {p: i for i, p in enumerate(open(os.environ['NUMBERS']).read().split('\n')) if p}
    f.write('/* tools/import_world.py, SM64 %s: comes from your ROM, do not distribute */\n#include "world.h"\n' % ver)
    for name, d in zip(LEVELS, done):
        f.write('static const short sVerts_%s[][3] = {%s};\n' % (name, ','.join('{%d,%d,%d}' % v for v in d['verts'])))
        f.write('static const struct ImpTri sTris_%s[] = {\n' % name)
        for t in d['tris']:
            u, v = t.get('uv', (([0, 0, 0], 0),) * 2)
            f.write('{{%d,%d,%d},%d,%d,%d,%d,%d,{{%s},{%s}}},\n' % (tuple(t['v']) + (t['color'], t['flags'], t.get('room', 0), t.get('group', 0), t['tex'],
                    ','.join('%.12g' % x for x in u[0] + [u[1]]), ','.join('%.12g' % x for x in v[0] + [v[1]]))))
        f.write('};\nstatic const struct ImpTex sTex_%s[] = {%s};\n' % (name, ','.join('{%d,{%s}}' % (number.setdefault(p, len(number)), ','.join(map(str, q))) for p, q in zip(d['src'], d['luts'])) or '{0}'))
    f.write('const unsigned short gImpMarioPal[32] = {%s};\n' % ','.join(map(str, I.convert_mario(decomp, assets)[2])))
    f.write('const struct ImpLevel gImpLevels[] = {\n')
    for name, d in zip(LEVELS, done):
        f.write('{"%s",sVerts_%s,sTris_%s,sTex_%s,%d,%d,%d,%d,{%s},{%s}},\n' % (name, name, name, name, len(d['verts']), len(d['tris']), d['ntex'], d['ground'],
                ','.join(map(str, d['pal'])), ','.join(map(str, d['sky']))))
    f.write('};\nconst int gNumImpLevels = %d;\n' % len(LEVELS))
# the textures, once each: 680 bytes, 1360 numbers of colours, the first one below: 32 x 32, 16 x 16, 8 x 8, 4 x 4
with open(os.path.dirname(outfile) + '/textures.bin', 'wb') as f:
    for p in sorted(number, key=number.get):
        a = shrunk(p)[1]
        f.write(bytes(int(x) | int(y) << 4 for x, y in zip(a[::2], a[1::2])))
open(os.path.dirname(outfile) + '/textures.txt', 'w').write('\n'.join(sorted(number, key=number.get)))
print('%d textures in all, %d bytes' % (len(number), 680 * len(number)))
