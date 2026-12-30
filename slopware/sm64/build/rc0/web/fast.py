"""fast.py: what the tools ask for again and again, once; and their slow loops, compiled (web/accel.c). The same sums in the same order: the results are the same bits"""
import math, pickle, re
import numpy as np
import accel
try: from shim import KEEP          # lasts from one job to the next in a worker
except ImportError: KEEP = {}


def keep(key, make):
    """as good as new each time: a copy"""
    b = KEEP.get(key)
    if b is None:
        r = make(); KEEP[key] = pickle.dumps(r, 4)
        return r
    return pickle.loads(b)


def once(key, make):
    """the same one each time: only for what nobody changes"""
    if key not in KEEP: KEEP[key] = make()
    return KEEP[key]


# ---- sources
_macro = re.compile(r'\b([A-Z][A-Z0-9_]+)\s*\('); _mark = re.compile(r'[(),]'); _paren = re.compile(r'[()]')


def args(s):
    out, depth, at = [], 0, 0
    if '(' not in s and ')' not in s: return [x.strip() for x in s.split(',')]
    for m in _mark.finditer(s):
        c = m.group()
        if c == ',':
            if not depth: out.append(s[at:m.start()].strip()); at = m.end()
        else: depth += 1 if c == '(' else -1
    return out + [s[at:].strip()]


def calls(src):
    i, n = 0, len(src)
    while True:
        m = _macro.search(src, i)
        if not m: return
        depth, j = 1, n
        for p in _paren.finditer(src, m.end()):
            depth += 1 if p.group() == '(' else -1
            if not depth: j = p.end(); break
        yield m.group(1), args(src[m.end():j - 1])
        i = j


# ---- textures
_5551 = {}


def decode(raw, fmt, w, h, slow):
    if fmt != 'rgba16': return slow(raw, fmt, w, h)
    v = np.frombuffer(bytes(raw[:2 * w * h]), '>u2').tolist(); t = _5551
    for q in set(v):
        if q not in t: t[q] = slow(bytes((q >> 8, q & 255)), fmt, 1, 1)[0]
    return [t[q] for q in v]


_px = {}


def pixels(tex):
    """a decoded texture as numbers"""
    a = _px.get(id(tex[2]))
    if a is None: a = _px[id(tex[2])] = np.array(tex[2], float).reshape(-1, 4), tex[2]
    return a[0]


_B = None


def tri_color(tri, assets, bake, shade_of, samples):
    """import_rom.py's, its samples side by side"""
    global _B
    if _B is None: _B = [np.array(q) for q in zip(*samples)]
    b0, b1, b2 = _B; mix = lambda a, b, c: b0 * a + b1 * b + b2 * c
    st = tri['state']; sh = [shade_of(tri, k, bake) for k in range(3)]; tex = None; n = len(b0)
    if st['texture'] and not st['texture'].startswith('?') and not st['texgen']: tex = assets.texture(st['texture'])
    comb = st['combine']
    sa = [mix(*(sh[k][0][c] for k in range(3))) for c in range(3)]; sd = [mix(*(sh[k][1][c] for k in range(3))) for c in range(3)]
    alpha = None
    if tex is not None:
        w, h, _ = tex; uv = [v['uv'] for v in tri['v']]
        s = np.floor(mix(uv[0][0], uv[1][0], uv[2][0]) * st['tex_scale'][0] / 32).astype(np.int64); t = np.floor(mix(uv[0][1], uv[1][1], uv[2][1]) * st['tex_scale'][1] / 32).astype(np.int64)
        s = np.minimum(np.maximum(s, 0), w - 1) if st.get('clamp_s') else s % w
        t = np.minimum(np.maximum(t, 0), h - 1) if st.get('clamp_t') else t % h
        q = pixels(tex)[t * w + s] / 255; tc, ta = [q[:, 0], q[:, 1], q[:, 2]], q[:, 3]
    if tex is None or 'SHADE' in comb and 'MODULATE' not in comb and 'BLEND' not in comb: ca, cd = sa, sd
    elif 'DECAL' in comb: ca, cd, alpha = tc, [np.zeros(n)] * 3, ta
    elif 'BLEND' in comb: ca, cd = [sa[c] + (tc[c] - sa[c]) * ta for c in range(3)], [sd[c] * (1 - ta) for c in range(3)]
    else:
        ca, cd = [sa[c] * tc[c] for c in range(3)], [sd[c] * tc[c] for c in range(3)]
        if 'RGBA' in comb or 'IA' in comb or tri['layer'] == 'LAYER_ALPHA': alpha = ta
    if alpha is not None: ca, cd = [x * alpha for x in ca], [x * alpha for x in cd]
    last = np.add.accumulate(np.array(ca + cd + [alpha if alpha is not None else np.ones(n)]), axis=1)[:, -1].tolist()
    amb, dif, cov = last[:3], last[3:6], last[6]
    if not st['lighting'] and 'TRANSPARENT' in (tri['layer'] or ''): cov *= sum(v['c'][3] for v in tri['v']) / (3 * 255.0)
    if cov <= 0: return [0.0] * 3, [0.0] * 3, 0.0
    return [x / cov for x in amb], [x / cov for x in dif], cov / n


# ---- clusters
def kmeans(p, w, k, rounds):
    """import_world.py's means"""
    p = np.ascontiguousarray(p, float); w = np.ascontiguousarray(w, float); c = np.zeros((k, 3)); a = np.zeros(len(p), np.int32)
    accel.call('kmeans', p, w, np.sqrt(w), len(p), k, rounds, c, a, back=(6, 7))
    return c, a.astype(np.intp)


def nearest(p, c):
    p = np.ascontiguousarray(p, float); c = np.ascontiguousarray(c, float); a = np.zeros(len(p), np.int32)
    accel.call('nearest', p, len(p), c, len(c), a, back=(4,)); return a.astype(np.intp)


def rows(c, a, P, cost):
    """cutouts.py's runs: the number of the colour for each point, len(P): none"""
    n, m = a.shape; out = np.zeros((n, m), np.int32); P = np.ascontiguousarray(P, float)
    accel.call('runs', np.ascontiguousarray(c, float), np.ascontiguousarray(a, float), n, m, P, len(P), float(cost), out, back=(7,))
    return out


# ---- pictures
_noimage = np.zeros(4)


def render(M, tris, c, s, ct, st, w, h, low, n, flat, texels):
    rec, px, at, have = [], [], 0, {}
    def image(key, a):
        nonlocal at
        if key not in have: have[key] = at; px.append(a.reshape(-1)); at += a.size
        return have[key]
    for t in tris:
        T = t['state']; r = [q[k] for q in t['p'] for k in range(3)]
        r += [1. if t['face'] else 0., *(t.get('mid', [0, 0, 0]) if t['face'] else (0, 0, 0)), 1. if T.get('cull', True) else 0.]
        for k in range(3): r += [sum(q) for q in zip(*M.I.shade_of(t, k, True)[:2])]
        comb = T['combine'] or ''; tex = T['texture'] if T['texture'] and not T['texture'].startswith('?') and not T['texgen'] else None; mode = opaque = 0
        uv, dim, env, clamp = [0.] * 6, [0., 0., 0.], [0.] * 3, [0., 0.]
        if tex:
            tw, th, p = M.assets.texture(tex)
            if tex not in texels: texels[tex] = np.array(p, float).reshape(th, tw, 4) / 255
            dim = [float(image(tex, texels[tex])), float(tw), float(th)]
            uv = [q['uv'][k] * T['tex_scale'][k] / 32 for q in t['v'] for k in (0, 1)]; clamp = [1. if T.get('clamp_s') else 0., 1. if T.get('clamp_t') else 0.]
            if t.get('env'): mode, env = 1, [float(x) for x in t['env']]; opaque = 1
            elif 'DECAL' in comb: mode = 2; opaque = 1
            elif 'BLEND' in comb: mode = 3
            else: mode = 4; opaque = 'RGBA' in comb or 'IA' in comb or 'ALPHA' in (t['layer'] or '')
            if t.get('see'): opaque = 1
        shine = [-1., 0.]
        if T['texgen'] and T['texture'] and not T['texture'].startswith('?'):
            def bright():
                q = np.array(M.assets.texture(T['texture'])[2], float).reshape(-1, 4)[:, :3] / 255
                return q[np.argsort(q.sum(1))]
            key = '*' + T['texture']
            if key not in texels: texels[key] = bright()
            shine = [float(image(key, texels[key])), float(len(texels[key]))]
        rec.append(r + uv + dim + clamp + [float(mode), 1. if opaque else 0.] + env + shine)
    img = np.zeros((n, n, 4))
    if rec:
        R = np.array(rec, float); assert R.shape[1] == 41
        accel.call('render', R, len(R), np.concatenate(px) if px else _noimage, np.array([c, s, ct, st, float(w), float(h), float(low)]), n, 1 if flat else 0, img, back=(6,))
    return img


def boxes(img, ys, xs):
    """screens.py's drawn: the mean of what is there in each box, and how much of it is"""
    out = np.zeros((len(ys) - 1, len(xs) - 1, 4)); accel.call('boxes', np.ascontiguousarray(img), img.shape[1], np.array(ys, np.int32), len(ys) - 1, np.array(xs, np.int32), len(xs) - 1, out, back=(6,)); return out


class Small:
    """of a picture: its three sizes (tools/cutouts.py, smaller), and what tells it from others"""
    def __init__(self, sizes, mark): self.sizes, self.mark = sizes, mark
    def tobytes(self): return self.mark
