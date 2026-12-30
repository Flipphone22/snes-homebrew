"""e5.py: at the end of e3.py, after e4.py: what is done once and not for each job, and what a search found (ship/): same results"""
def patch(E, W, G, REAL, HERE):
    import re
    with E(W + '/tools/models.py') as f:            # the parsed sources: once for a worker (their caches only grow); the corners' places as new
        f.r("space = dict(vars(n64gfx), KEPT=[None] * 32)", "space = self.space = dict(vars(n64gfx), KEPT=[None] * 32)")
        f.r("def sub(a, b):\n", "Fresh = Models\n\n\ndef Models(gba, romfile):\n    M = placed.fast.once(('Models', gba, romfile), lambda: Fresh(gba, romfile))\n    M.space['KEPT'][:] = [None] * 32\n    if not hasattr(M, 'plain'):\n        M.plain = [(q, dict(vars(q))) for q in (M.I, M.N)]\n    for q, was in M.plain:        # heads.py has a shade_of of its own there: the next one is to find the usual one\n        vars(q).update(was)\n    return M\n\n\ndef sub(a, b):\n")
        m = re.search(r'^class Color\b.*?\n(?=\S)', f.s, re.M | re.S)       # the same class for all jobs: what is kept makes them
        f.s = f.s[:m.end()] + "Color = placed.fast.once('Color', lambda: Color)\n\n\n" + f.s[m.end():]
    with E(W + '/tools/sound/notes.py') as f:        # the sums for all notes at once
        f.r("    for k in range(32):\n        m = n[at[k]:at[k + 1]]\n", "    A = {q: np.ascontiguousarray(n[q]) for q in ('fresh', 't', 'layer', 'freq')}\n    env_, vel_ = n['adsr'] / 32700., n['vel'] * 2.023 / 32768\n    amp_ = n['vel'] * (n['adsr'] * 4.3498e-5) ** 2 / 32768\n    for k in range(32):\n        z = int(at[k])\n        m = n[at[k]:at[k + 1]]\n")
        f.r("np.flatnonzero((m['fresh'] == 1) | (np.diff(m['t'], prepend=-9) > 1))", "np.flatnonzero((A['fresh'][z:at[k + 1]] == 1) | (np.diff(A['t'][z:at[k + 1]], prepend=-9) > 1))")
        f.r("            q = m[i:j]\n", "            q, s_ = m[i:j], slice(z + int(i), z + int(j))\n")
        f.r("np.flatnonzero(q['layer'] == 255)", "np.flatnonzero(A['layer'][s_] == 255)")
        f.r("o.env = q['adsr'] / 32700.", "o.env = env_[s_]")
        f.r("o.amp = q['vel'] * (q['adsr'] * 4.3498e-5) ** 2 / 32768", "o.amp = amp_[s_]")
        f.r("o.vel = q['vel'] * 2.023 / 32768 ", "o.vel = vel_[s_] ")
        f.r("o.freq = q['freq']", "o.freq = A['freq'][s_]")
    with E(W + '/tools/dialogs.py') as f:            # only the pages that have changed are counted again
        f.r("    while len(pairs) < 128:\n        c = collections.Counter()\n        for l in small.values():\n            c.update(q for q in zip(l, l[1:]) if 10 not in q and 37 not in q)\n        best = max(sorted(c), key=lambda q: c[q])\n        for k, l in small.items():\n",
            "    count = lambda l: collections.Counter(q for q in zip(l, l[1:]) if 10 not in q and 37 not in q)\n    each, c = {k: count(l) for k, l in small.items()}, collections.Counter()\n    for q in each.values():\n        c.update(q)\n    while len(pairs) < 128:\n        most = max(c.values())\n        best = min(q for q, n in c.items() if n == most)\n        for k, l in small.items():\n            if best not in each[k]:\n                continue\n")
        f.r("            small[k] = o\n", "            small[k] = o\n            c.subtract(each[k])\n            each[k] = count(o)\n            c.update(each[k])\n")
    with E(W + '/tools/titles.py') as f:
        f.r("    boxes = [px]\n    while len(boxes) < n:\n        k = max(range(len(boxes)), key=lambda i: boxes[i].var(0).max() * len(boxes[i]) ** .5)\n        b = boxes.pop(k)\n",
            "    boxes = [px]\n    size = lambda b: b.var(0).max() * len(b) ** .5\n    sizes = [size(px)]\n    while len(boxes) < n:\n        k = max(range(len(boxes)), key=sizes.__getitem__)\n        b = boxes.pop(k); sizes.pop(k)\n")
        f.r("        boxes += [b[:len(b) // 2], b[len(b) // 2:]]\n", "        boxes += [b[:len(b) // 2], b[len(b) // 2:]]; sizes += [size(q) for q in boxes[-2:]]\n")
        f.r("near = ((px[:, None] - col[None]) ** 2).sum(2).argmin(1)\n", "near = models.placed.fast.nearest(px, col) if px.shape[1] == 3 else ((px[:, None] - col[None]) ** 2).sum(2).argmin(1)\n")
        f.r("    return np.round(col * 31).astype(int), ((px[:, None] - col[None]) ** 2).sum(2).argmin(1)\n", "    return np.round(col * 31).astype(int), models.placed.fast.nearest(px, col) if px.shape[1] == 3 else ((px[:, None] - col[None]) ** 2).sum(2).argmin(1)\n")
    with E(W + '/tools/lz.py') as f:
        f.r("def pack(b):\n", "def pack(b):\n    import accel, numpy as np\n    b = bytes(b)\n    out = np.zeros(len(b) + len(b) // 100 + 64, np.uint8)\n    return out[:accel.call('lz', b, len(b), out, back=(2,))].tobytes()\n\n\ndef pack_slow(b):\n")
    with E(W + '/tools/poses.py') as f:              # which poses stay whole, and which one another is made from: ship/poses.json
        a = "    def costs(i):\n"
        i, j = f.s.index(a), f.s.index("    out, at = bytearray(), {}\n    for i in sorted(base):")
        body = f.s[i:j]
        f.s = (f.s[:i] + "    import json\n    known = os.path.expanduser('~/sm64sa1/ship/poses.json')\n    if os.path.exists(known) and not os.environ.get('POSES_RECORD'):\n        base, of = json.load(open(known))\n        base, of = set(base), dict(of)\n    else:\n        known = None\n"
               + ''.join('    ' + l + '\n' if l else '\n' for l in body.rstrip('\n').split('\n')) + "        if os.environ.get('POSES_RECORD'):\n            json.dump([sorted(map(int, base)), [[int(a), int(b)] for a, b in sorted(of.items())]], open(os.environ['POSES_RECORD'], 'w'))\n" + f.s[j:])
        f.r("    # and back again\n    for i in range(n):\n", "    # and back again\n    for i in range(0 if known else n):\n")
    with E(W + '/tools/mario.py') as f:              # which corners go into which others, and how little a move is not seen: ship/mario.json
        f.r("import numpy as np\n", "import json\nimport numpy as np\n\nKNOWN, TELL = os.path.expanduser('~/sm64sa1/ship/mario.json'), []\nKNOWN = json.load(open(KNOWN)) if os.path.exists(KNOWN) and not os.environ.get('MARIO_RECORD') else None\n")
        f.r("P = [np.array([pose(i, f) for f in range(max(1, frames[i]))]) for i in range(count)]\n", '''

def poses(anim, many):
    """pose() for all of an animation's frames at once"""
    o = struct.unpack_from('<I', A, 8 + 8 * anim)[0]
    flags, div, _, _, _, _, values, index = struct.unpack_from('<6h2I', A, o)
    at, f = o + index, np.arange(many)
    v = []
    for k in range(63):
        n, first = struct.unpack_from('<2H', A, at + 4 * k)
        v.append(np.array([struct.unpack_from('<h', A, o + values + 2 * (first + i))[0] for i in range(min(n, many))])[np.minimum(f, n - 1)])
    none = np.zeros(many, int)
    if flags & 8: v[0] = v[2] = none
    elif flags & 16: v[1] = none
    elif flags & 64: v[0] = v[1] = v[2] = none
    mul = 189 / div if div else 1
    rs, ts = [], []
    for p in range(20):
        a = np.stack(v[3 + 3 * p:6 + 3 * p], 1) * np.pi / 32768
        (sx, sy, sz), (cx, cy, cz) = np.sin(a).T, np.cos(a).T
        r = np.array([[cy * cz, cy * sz, -sy], [sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy], [cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy]]).transpose(2, 0, 1)
        lt = OFFSET[p] + (np.stack(v[:3], 1) * mul if p == 0 else np.zeros((many, 3)))
        if PARENT[p] < 0: rs.append(r); ts.append(lt * 0.25)
        else:
            q = rs[PARENT[p]]
            rs.append(np.matmul(r, q)); ts.append(np.matmul(lt[:, None], q)[:, 0] * 0.25 + ts[PARENT[p]])
    rs, ts = np.array(rs).transpose(1, 0, 2, 3), np.array(ts).transpose(1, 0, 2)
    V, R = VERTS[:, :3] * 0.25, rs[:, VERTS[:, 3]]
    return V[:, 0, None] * R[:, :, 0] + V[:, 1, None] * R[:, :, 1] + V[:, 2, None] * R[:, :, 2] + ts[:, VERTS[:, 3]]


P = [poses(i, max(1, frames[i])) for i in range(count)]
if os.environ.get('SAME'):
    old = [np.array([pose(i, f) for f in range(max(1, frames[i]))]) for i in range(count)]
    print('SAME', sum((a == b).all() for a, b in zip(old, P)), 'of', count, max(abs(a - b).max() for a, b in zip(old, P)), file=sys.stderr)
''')
        f.r("for t, m in zip(tris, mat):\n    n, w = planes(t)\n", "for t, m in () if KNOWN else zip(tris, mat):\n    n, w = planes(t)\n")
        f.r("    for e in {(t[i], t[j]) for t in tl for i in range(3) for j in range(3) if i != j}:\n", "    for e in () if KNOWN else {(t[i], t[j]) for t in tl for i in range(3) for j in range(3) if i != j}:\n")
        f.r("    u, v = best\n    if cache[best] >= 1e30: break\n", "    if KNOWN: best = KNOWN['folds'][len(TELL)]\n    u, v = best\n    TELL.append([int(u), int(v)])\n    if not KNOWN and cache[best] >= 1e30: break\n")
        f.r("lo, hi = 0.0, 64.0\nfor _ in range(12):\n", "lo, hi = 0.0, KNOWN['limit'] if KNOWN else 64.0\nfor _ in range(0 if KNOWN else 12):\n")
        f.r("R, table = records(hi)\n", "if os.environ.get('MARIO_RECORD'): json.dump(dict(folds=TELL, limit=hi), open(os.environ['MARIO_RECORD'], 'w'))\nR, table = records(hi)\n")
    with E(W + '/tools/cutouts.py') as f:            # each worker its share of the list, and of a picture only what is asked for later: three sizes
        f.r("def smaller(img, n):\n", "def smaller(img, n):\n    if hasattr(img, 'sizes'):\n        return img.sizes[n]\n")
        i, j = f.s.index("    if os.environ.get('WARM') == 'list':\n"), f.s.index("    for k in range(355, 361):\n        done[k] = done[k][:2]")
        f.s = f.s[:i] + """    import fast
    if os.environ.get('WARM') == 'list':
        pictures, lows, twins = listed(gba, romfile, out)
        pickle.dump(([(p[0], p[5]) for p in pictures], lows, twins), open(keep, 'wb'), 4)
        real, n = [(i, p) for i, p in enumerate(pictures) if not p[5] & 2], 8
        for k in range(n):
            pickle.dump(real[len(real) * k // n:len(real) * (k + 1) // n], open(keep + '.%d' % k, 'wb'), 4)
        return
    if os.environ.get('WARM'):           # a share of the pictures, for warm.py
        k, n = map(int, os.environ['WARM'].split(','))
        assert n == 8
        small = []
        for i, p in pickle.load(open(keep + '.%d' % k, 'rb')):
            q = drawn(gba, romfile, p)
            small.append((i, (q[0], fast.Small({m: smaller(q[1], m) for m in (32, 16, 8)}, hashlib.md5(q[1].tobytes()).digest())) + q[2:]))
        pickle.dump(small, open(keep + '.done%d' % k, 'wb'), 4)
        return
    pictures, lows, twins = pickle.load(open(keep, 'rb')); TWINS.update(twins)
    done = dict(q for k in range(8) for q in pickle.load(open(keep + '.done%d' % k, 'rb')))
    done = [(p[0], None, 0, 0, p[1]) if p[1] & 2 else done[i] for i, p in enumerate(pictures)]
""" + f.s[j:]
        i = f.s.index("            key = hashlib.md5(repr((c.tobytes()"); j = f.s.index("\n", i)
        f.s = f.s[:i] + f.s[j + 1:]
        f.r("lines = kept(key, lambda: runs(c, a, own_pal, cost))", "lines = runs(c, a, own_pal, cost)")
    with E(G + '/tools/import_rom.py') as f:
        m = re.search(r'^def decode_texture\((.*?)\).*?:\n', f.s, re.M)
        n = [q.split(':')[0].split('=')[0].strip() for q in m[1].split(',')]; print('decode_texture', n)
        f.s = f.s[:m.start()] + 'def decode_texture(%s):\n    import fast\n    return fast.decode(%s, decode_slow)\n\n\n' % (m[1], ', '.join(n)) + f.s[m.start():m.end()].replace('decode_texture', 'decode_slow') + f.s[m.end():]
    with E(W + '/tools/sound/instr.py') as f:        # how good each set of samples could be: ship/sound.json's q
        f.r("DONE, TELL, SHAPES = None, [], ", "QUALITY, QTELL = None, []\nDONE, TELL, SHAPES = None, [], ")
        f.r("    global DONE\n", "    global DONE, QUALITY\n")
        f.r("    DONE = iter(q['fits'])\n", "    DONE = iter(q['fits'])\n    QUALITY = iter(q['q']) if 'q' in q and not os.environ.get('QUALITY_RECORD') else None\n")
        f.r("def tell(who, **more):\n", "def tell(who, **more):\n    if os.environ.get('QUALITY_RECORD'):\n        import json\n        json.dump(QTELL, open(os.environ['QUALITY_RECORD'] + '/%s.q' % who, 'w'))\n")
    with E(W + '/tools/sound/convert.py') as f:
        f.r("        lo, hi, best = .02, most, None\n        for _ in range(16):\n            q = (lo * hi) ** .5 if _ else hi\n", "        lo, hi, best = .02, most, None\n        known = next(instr.QUALITY) if instr.QUALITY is not None else None\n        for _ in range(1 if known else 16):\n            q = known or ((lo * hi) ** .5 if _ else hi)\n")
        f.r("        self.q = lo\n", "        self.q = lo\n        instr.QTELL.append(float(lo))\n")
