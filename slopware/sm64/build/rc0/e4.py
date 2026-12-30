"""e4.py: at the end of e3.py: the tools ask web/fast.py for what is slow (same results)"""
def patch(E, W, G, REAL, HERE):
    import shutil, re
    for q in (W + '/tools/', W + '/tools/sound/', G + '/tools/'): shutil.copy(HERE + '/web/fast.py', q)
    with E(G + '/tools/n64gfx.py') as f:
        f.r('_read = {}\n', 'import fast\n_read = {}\n')
        f.r('            self._load(rel)\n            _read[key] = self.vtx, self.lights, self.gfx, self.tex\n',
            "            def fresh():\n                self._load(rel)\n                return self.vtx, self.lights, self.gfx, self.tex\n            _read[key] = fast.keep(('gfx', key, 'open' in globals()), fresh)\n")
    with E(G + '/tools/import_rom.py') as f:
        f.r('def tri_color(tri, assets, bake=False):\n', 'def tri_color(tri, assets, bake=False):\n    import fast\n    return fast.tri_color(tri, assets, bake, shade_of, SAMPLES)\n\n\ndef tri_color_slow(tri, assets, bake=False):\n')
        f.r('            self.cache[path] = (w, h, decode_texture(data, path.split(".")[-2], w, h))', '            import fast\n            self.cache[path] = (w, h, fast.decode(data, path.split(".")[-2], w, h, decode_texture))')
    with E(G + '/tools/import_rom.py') as f:
        f.r('def shade_of(tri, k, bake):\n', '''SHADES = {}


def shade_of(tri, k, bake):
    st, c = tri["state"], tuple(tri["v"][k]["c"][:3])
    l = st["light"] if st["lighting"] else None
    key = (c, bake) if l is None else (c, bake, tuple(l["amb"]), tuple(l["col"]), tuple(l["dir"]))
    if key not in SHADES:
        SHADES[key] = shade_of_(tri, k, bake)
    a, d = SHADES[key]
    return list(a), list(d)


def shade_of_(tri, k, bake):
''')
        f.r('def convert_mario(decomp, assets):\n', 'def convert_mario(decomp, assets):\n    import fast\n    return fast.keep("mario", lambda: convert_mario_(decomp, assets))\n\n\ndef convert_mario_(decomp, assets):\n')
    with E(W + '/tools/objects.py') as f:
        f.r('    def __init__(self, d, name):\n        lev, area = d.split(name)\n        base =', '    def __init__(self, d, name):\n        self.f = placed.fast.keep(("ground", name), lambda: self.floors(d, name))\n\n    def floors(self, d, name):\n        lev, area = d.split(name)\n        base =')
        f.r("rooms[i] if rooms and i < len(rooms) else 0, kind))\n                i += 1\n", "rooms[i] if rooms and i < len(rooms) else 0, kind))\n                i += 1\n        return self.f\n")
    with E(W + '/tools/objects.py') as f:
        f.r("                    corners.append(c['pos'])\n", "                    if c['pos'] not in corners: corners.append(c['pos'])\n")
    with E(W + '/tools/skies.py') as f:
        f.r('        d = ((v[:, None] - c[None]) ** 2).sum(2)\n        a = d.argmin(1)\n', '        a = fast.nearest(v, c)\n')
        f.r('else v[d.min(1).argmax()]', 'else v[((v[:, None] - was[None]) ** 2).sum(2).min(1).argmax()]')
        f.r('        old = a\n', '        old, was = a, c.copy()\n')
        f.r('    rng = np.random', '    import fast\n    rng = np.random')
    with E(W + '/tools/cake.py') as f:
        f.r("""boxes = [flat]
while len(boxes) < 254:
    k = max(range(len(boxes)), key=lambda i: boxes[i].var(0).max() * len(boxes[i]) ** .7 if len(boxes[i]) > 1 else -1)
    q = boxes.pop(k)
""", """boxes = [flat]
size = lambda q: q.var(0).max() * len(q) ** .7 if len(q) > 1 else -1
sizes = [size(flat)]
while len(boxes) < 254:
    k = max(range(len(boxes)), key=sizes.__getitem__)
    q = boxes.pop(k); sizes.pop(k)
""")
        f.r('    boxes += [q[m], q[~m]]\n', '    boxes += [q[m], q[~m]]; sizes += [size(q[m]), size(q[~m])]\n')
    with E(W + '/tools/placed.py') as f:
        f.r("def read(p):\n    return strip(us(open(p).read())) if os.path.exists(p) else ''", "import fast\n\n\ndef read(p):\n    return fast.once(('read', os.path.abspath(p)), lambda: strip(us(open(p).read())) if os.path.exists(p) else '')")
        f.r('def args(s):', 'def args_slow(s):'); f.r('def calls(src):', 'def calls_slow(src):')
        f.r('class Decomp:', 'args, calls = fast.args, fast.calls\n\n\nclass Decomp:')
    with E(W + '/tools/models.py') as f:
        f.r('placed.us(open(os.path.join(dp, f)).read())', "placed.fast.once(('us', os.path.abspath(os.path.join(dp, f))), lambda: placed.us(open(os.path.join(dp, f)).read()))")
    with E(W + '/tools/import_world.py') as f:
        f.r('def shrunk(path):\n', "SHRUNK = {}\n\n\ndef shrunk(path):\n    if path not in SHRUNK:\n        import fast\n        SHRUNK[path] = fast.once(('shrunk', path), lambda: shrunk_(path))\n        name = shrunk_file(path)\n        if not os.path.exists(name): pickle.dump(SHRUNK[path], open(name, 'wb'))\n    return SHRUNK[path]\n\n\ndef shrunk_file(path):\n    path, four = path.rstrip('+'), path.endswith('+')\n    path, holes = path.rstrip('|'), path.endswith('|')\n    return '%s.tex.%s' % (outfile, hashlib.sha256((sha + path + ('holes' if holes else '') + ('four' if four else '')).encode()).hexdigest()[:20])\n\n\ndef shrunk_(path):\n")
        f.r('    c = [p[np.argmax(w)]]\n', '    import fast\n    return fast.kmeans(p, w, k, rounds)\n    c = [p[np.argmax(w)]]\n')
    with E(W + '/tools/cutouts.py') as f:
        f.r('    IMG, ZB = np.zeros((n, n, 4))', '    import fast\n    return fast.render(M, tris, c, s, ct, st, w, h, low, n, flat, TEXELS)\n    IMG, ZB = np.zeros((n, n, 4))')
        f.r("    P = np.array([pal[i] for i in ids]) / 31\n    out = []\n", "    P = np.array([pal[i] for i in ids]) / 31\n    import fast\n    ids.append(None)\n    return [[ids[k] for k in l] for l in fast.rows(c, a, P, cost).tolist()]\n    out = []\n")
        f.r('    for _ in range(40):\n        a = ((p[:, None] - c[None]) ** 2).sum(2).argmin(1)', '    import fast\n    for _ in range(40):\n        a = fast.nearest(p, c)')
    with E(W + '/tools/heads.py') as f:
        f.r('    turned = [None]\n', '    turned, known = [None], {}\n')
        f.r('    def shade(t, k, bake):\n', "    def shade(t, k, bake):\n        light = t['state']['light']\n        key = tuple(light['col']) if light else None, tuple(t['v'][k]['c'][:3])\n        if key not in known: known[key] = shade_(t, k, bake)\n        return known[key]\n\n    def shade_(t, k, bake):\n")
        f.r('            turned[0] = T\n', '            turned[0] = T; known.clear()\n')
    with E(W + '/tools/screens.py') as f:
        f.r('    out = np.zeros((H, W, 4))\n    for r in range(H):', '    import fast\n    return fast.boxes(img, ys, xs)\n    out = np.zeros((H, W, 4))\n    for r in range(H):')
        f.r('    boxes = [px]\n    while len(boxes) < n:\n        k = max(range(len(boxes)), key=lambda i: boxes[i].var(0).max() * len(boxes[i]) ** .5)\n        b = boxes.pop(k)\n',
            '    boxes = [px]\n    size = lambda b: b.var(0).max() * len(b) ** .5\n    sizes = [size(px)]\n    while len(boxes) < n:\n        k = max(range(len(boxes)), key=sizes.__getitem__)\n        b = boxes.pop(k); sizes.pop(k)\n')
        f.r('        boxes += [b[:len(b) // 2], b[len(b) // 2:]]\n', '        boxes += [b[:len(b) // 2], b[len(b) // 2:]]; sizes += [size(q) for q in boxes[-2:]]\n')
        f.r('    return np.concatenate([((q[:, None]', '    import fast\n    return fast.nearest(px, col)\n    return np.concatenate([((q[:, None]')
    with E(W + '/tools/mirror.py') as f:         # which pose each frame is nearest to: ship/mirror.of, a half byte each; made by the PC's mirror.py
        f.r("        V.append(read(i, f)); P.append(corners(V[-1])); W.append(", "        V.append((i, f)); W.append(")
        a, b = f.s.index('P, W = np.array(P)'), f.s.index("json.dump([V[q] for q in pick]")
        f.s = f.s[:a] + "pick = json.load(open(os.path.expanduser('~/sm64sa1/ship/mirror.json')))\nV = {q: read(*V[q]) for q in pick}; P = [corners(V[q])[::2] for q in pick]\nlow = [int(max(-128, min(127, round(q[:, 1].min())))) for q in P]\nopen(data + '/mirror.bin', 'wb').write(struct.pack('<16b', *low) + open(os.path.expanduser('~/sm64sa1/ship/mirror.of'), 'rb').read())\n" + f.s[b:]
    # sound: how many bytes the samples got and which of the chip's envelopes each group of notes has are known (ship/sound.json, made by s140.sh): one round instead of up to 8
    with E(W + '/tools/sound/instr.py') as f:
        f.r('def fit(curve, weight):\n', """DONE, TELL, SHAPES = None, [], [(0x80 | dr << 4 | ar, sl << 5 | sr) for ar in range(5, 16) for sl in range(8) for dr in (range(8) if sl < 7 else [7]) for sr in range(32)]


def known(who):
    \"\"\"what was found for this song: how many bytes, and more\"\"\"
    global DONE
    f = os.path.expanduser('~/sm64sa1/ship/sound.json')
    if os.environ.get('SOUND_RECORD') or not os.path.exists(f):
        return None
    import json
    q = json.load(open(f))[str(who)]
    DONE = iter(q['fits'])
    return q


def tell(who, **more):
    if os.environ.get('SOUND_RECORD'):
        import json
        json.dump(dict(more, fits=TELL), open(os.environ['SOUND_RECORD'] + '/%s.json' % who, 'w'))


def fit(curve, weight):
""")
        f.r('    c, k = _curves()\n    n = len(curve)', '    if DONE is not None:\n        return SHAPES[next(DONE)] + (curve.max(), 0.)\n    c, k = _curves()\n    n = len(curve)')
        f.r('    i = int(np.argmin(e))\n    return int(k[i][0])', '    i = int(np.argmin(e))\n    TELL.append(i)\n    return int(k[i][0])')
    with E(W + '/tools/sound/convert.py') as f:
        f.r('    w = np.array([(lens > k).mean()', '    w = None if instr.DONE is not None else np.array([(lens > k).mean()')
        f.r('            p = np.array([pitch_of(o.freq[min(j + 1, len(o.freq) - 1)], m) for j in first], float)\n',
            '            p = np.clip(np.rint(o.freq[np.minimum(first + 1, len(o.freq) - 1)].astype(float) * m.rate * 4096), 1, 0x3FFF)\n')
        f.r('    budget = size\n    for attempt in range(8):\n', "    found = instr.known(q)\n    budget = found['budget'] if found else size\n    for attempt in range(8):\n        instr.TELL.clear()\n")
        f.r("    os.makedirs(OUT, exist_ok=True)\n    open(OUT + 'song%d.bin' % q, 'wb')", "    instr.tell(q, budget=budget)\n    os.makedirs(OUT, exist_ok=True)\n    open(OUT + 'song%d.bin' % q, 'wb')")
        f.r('    over = collections.Counter()\n    ready = {}\n    for attempt in range(8):\n', """    over = collections.Counter()
    found = instr.known('effects')
    if found:
        budget = found['budget']
        over.update({k: v for k, v in zip(blobs, found['over']) if v})
    ready = {}
    for attempt in range(8):
        instr.TELL.clear()
""")
        f.r("    os.makedirs(OUT, exist_ok=True)\n    open(OUT + 'effects.bin', 'wb')", "    instr.tell('effects', budget=budget, over=[over[k] for k in blobs])\n    os.makedirs(OUT, exist_ok=True)\n    open(OUT + 'effects.bin', 'wb')")
    with E(W + '/tools/sound/notes.py') as f:
        f.r("    out = []\n    for k in range(32):\n        m = n[n['note'] == k]\n", "    out = []\n    n = n[np.argsort(n['note'], kind='stable')]\n    at = np.searchsorted(n['note'], np.arange(33))\n    for k in range(32):\n        m = n[at[k]:at[k + 1]]\n")
