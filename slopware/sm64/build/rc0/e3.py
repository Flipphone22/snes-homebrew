"""the page's tools: a copy of $T with loops that are faster and make the same. python3 e3.py TREE GBA"""
import os, re, sys, shutil
T, W, G = os.environ['T'], *sys.argv[1:3]; HERE = os.path.dirname(os.path.abspath(__file__))
shutil.rmtree(W, ignore_errors=True); os.makedirs(W)
for q in ('tools', 'game', 'snes', 'snd', 'sa1', 'test'): shutil.copytree(T + '/' + q, W + '/' + q, ignore=shutil.ignore_patterns('__pycache__', '*.so', '*.tex.*'))
shutil.copytree(os.environ['P'] + '/ref/snes_spc/snes_spc', W + '/ref/snes_spc/snes_spc', ignore=lambda d, l: [x for x in l if x != 'SPC_DSP.cpp'])
shutil.copy(HERE + '/web/warm.py', W)
for q in ('accel.c', 'accel.py'): shutil.copy(HERE + '/web/' + q, W + '/tools/'); shutil.copy(HERE + '/web/' + q, G + '/tools/'); shutil.copy(HERE + '/web/' + q, W + '/tools/sound/')
for q in (W + '/tools', G + '/tools'): shutil.copy(T + '/tools/sound/brr.c', q)
class E:
    def __init__(self, p, src=None): self.p = p; self.s = open(src or p, encoding='utf8').read()
    def r(self, a, b, n=1): assert self.s.count(a) == n, (self.p, a, self.s.count(a)); self.s = self.s.replace(a, b); return self
    def __enter__(self): return self
    def __exit__(self, *a): open(self.p, 'w', encoding='utf8').write(self.s) if not a[0] else None
REAL = os.environ['O'] + '/gba'
with E(G + '/tools/n64gfx.py', REAL + '/tools/n64gfx.py') as f:           # a file is read once
    f.r('class Symbols:', '_read = {}\n\n\nclass Symbols:')
    f.r('''        self.files.add(rel)
        src = open(''', '''        self.files.add(rel)
        key = os.path.abspath(os.path.join(self.root, rel))
        if key not in _read:
            keep = self.vtx, self.lights, self.gfx, self.tex
            self.vtx, self.lights, self.gfx, self.tex = {}, {}, {}, {}
            self._load(rel)
            _read[key] = self.vtx, self.lights, self.gfx, self.tex
            self.vtx, self.lights, self.gfx, self.tex = keep
        for mine, its in zip((self.vtx, self.lights, self.gfx, self.tex), _read[key]):
            mine.update(its)

    def _load(self, rel):
        src = open(''')
with E(G + '/tools/import_rom.py', REAL + '/tools/import_rom.py') as f:
    f.r('def mio0_decode(buf, off):\n', '_blocks = {}\n\n\ndef mio0_decode(buf, off):\n    if (id(buf), off) not in _blocks:\n        import accel\n        if buf[off:off + 4] != b"MIO0":\n            raise ValueError("no MIO0 block at 0x%x" % off)\n        _blocks[id(buf), off] = accel.mio0(buf, off), buf\n    return _blocks[id(buf), off][0]\n\n\ndef mio0_slow(buf, off):\n')
    f.r('    for lv in LEVELS:\n        d = convert_level', '    for lv in ():             # only Mario is asked for\n        d = convert_level')
with E(W + '/tools/objects.py') as f:         # shapes as big as each other: Python's order of a set of bytes is another each time; RC0's is in ship/meshes.txt
    f.r("    if len(names) > 1:              # eight worlds", """    here = os.environ.get('BUILT')
    if here and os.environ.get('SHARE'):
        for n in names:
            pickle.dump(built(n)[1], open(here + '/' + n, 'wb'), 4)
        return
    if here:
        for n in names:
            ALL[n].__dict__.update(pickle.load(open(here + '/' + n, 'rb')))
    elif len(names) > 1:              # eight worlds""")
    f.r("        for m, k in sorted(times.items(), key=lambda q: -len(q[0]) * (q[1] - 1)):", '''        mark = lambda m: __import__('hashlib').md5(m).hexdigest()[:8]
        lf = os.path.expanduser('~/sm64sa1/ship/meshes.txt')
        if os.environ.get('MESHES'):
            was = open(os.environ['MESHES'], 'rb').read()
            open(lf, 'w').write(' '.join(mark(m) for m in sorted((m for m, k in times.items() if k > 1 and m in was), key=was.find)))
        rank = {h: i for i, h in enumerate(open(lf).read().split())}
        for m, k in sorted(times.items(), key=lambda q: (-len(q[0]) * (q[1] - 1), rank.get(mark(q[0]), 9999), q[0])):''')
with E(W + '/tools/fonts.py') as f:           # refilled numbers are hexadecimal
    f.r("W = [int(x) for x in re.findall(r'\\d+',", "W = [int(x, 0) for x in re.findall(r'0x[0-9a-fA-F]+|\\d+',")
with E(W + '/tools/cutouts.py') as f:                        # only the points around the triangle
    f.r("            px = np.array(px, float).reshape(th, tw, 4) / 255", "            if tex not in TEXELS:\n                TEXELS[tex] = np.array(px, float).reshape(th, tw, 4) / 255\n            px = TEXELS[tex]")
    f.r("def render(M, tris,", "TEXELS = {}\n\n\ndef render(M, tris,")
    i, j = f.s.index("    return kept('d' + hashlib"), f.s.index("def main():")      # the name of a picture: what it is made of, as it lies in the list (before: its numbers printed)
    f.s = f.s[:i] + "    return kept('d' + hashlib.md5(pickle.dumps(picture, 4)).hexdigest(), lambda: drawn(gba, romfile, picture))\n\n\n" + f.s[j:]
    f.r('''        u = ((xs - f[0, 0]) *''', '''        x0, x1, y0, y1 = max(0, int(min(f[:, 0].min(), n)) - 2), min(n, int(max(f[:, 0].max(), 0)) + 3), max(0, int(min(f[:, 1].min(), n)) - 2), min(n, int(max(f[:, 1].max(), 0)) + 3)
        if x0 >= x1 or y0 >= y1:
            continue
        xs, ys, zb, img = XS[y0:y1, x0:x1], YS[y0:y1, x0:x1], ZB[y0:y1, x0:x1], IMG[y0:y1, x0:x1]
        u = ((xs - f[0, 0]) *''')
    f.r("    img, zb = np.zeros((n, n, 4)), np.full((n, n), -1e9)\n    ys, xs = np.mgrid[0:n, 0:n] + .5\n", "    IMG, ZB = np.zeros((n, n, 4)), np.full((n, n), -1e9)\n    YS, XS = np.mgrid[0:n, 0:n] + .5\n")
    f.r('        a = np.zeros((n, n, 4))\n', '        a = np.zeros(ok.shape + (4,))\n').r("        zb[put] = z[put]\n    return img\n", "        zb[put] = z[put]\n    return IMG\n")
    f.r("    done = []\n    with multiprocessing", "    if os.environ.get('WARM'):           # a share of the pictures, for warm.py\n        k, n = map(int, os.environ['WARM'].split(','))\n        for p in [p for p in pictures if not p[5] & 2][k::n]:\n            drawn_once(gba, romfile, p)\n        return\n    done = []\n    with multiprocessing")
    x = "    M = models.Models(gba, romfile)\n    pictures, trees = [], "; y = "    if os.environ.get('WARM'):"
    i, j, m = f.s.index(x), f.s.index(y), f.s.index("def main():")      # the models are read once, for all shares
    body = f.s[i:j]; line = body.split("\n")[1]
    f.s = f.s[:m] + "def listed(gba, romfile, out):\n" + body + "    return pictures, lows, TWINS\n\n\n" + f.s[m:i] + "    trees" + line[line.index(" = [], ") + 1:].replace("= [], ", " = ", 1) + """
    keep = os.path.expanduser('~/sm64sa1/cut/pictures')
    if os.environ.get('WARM') == 'list':
        pickle.dump(listed(gba, romfile, out), open(keep, 'wb'), 4)
        return
    pictures, lows, twins = pickle.load(open(keep, 'rb')); TWINS.update(twins)
""" + f.s[j:]
    f.r('    for _ in range(40):\n        a = ((p', '    old = None\n    for _ in range(40):\n        a = ((p').r("c = np.array([p[a == i].mean(0) if (a == i).any() else c[i] for i in range(k)])\n    return c", "if old is not None and (a == old).all():\n            break\n        old = a\n        c = np.array([p[a == i].mean(0) if (a == i).any() else c[i] for i in range(k)])\n    return c")
with E(W + '/tools/import_world.py') as f:
    f.r('''    for _ in range(rounds):
        a = ((p[:, None] - c[None]) ** 2).sum(2).argmin(1)
''', '''    old = None
    for _ in range(rounds):
        a = ((p[:, None] - c[None]) ** 2).sum(2).argmin(1)
        if old is not None and (a == old).all():
            break
        old = a
''')
with E(W + '/tools/skies.py') as f:
    f.r('''        a = d.argmin(1)
        for k in range(16):''', '''        a = d.argmin(1)
        if old is not None and (a == old).all() and len(np.unique(a)) == 16:
            break
        old = a
        for k in range(16):''').r('    for _ in range(60):\n', '    old = None\n    for _ in range(60):\n')
with E(W + '/tools/head.py') as f:
    f.r('''def cost(a, b): ''', '''def cross(a, b, c):
    ax, ay, az, bx, by, bz = b[0] - a[0], b[1] - a[1], b[2] - a[2], c[0] - a[0], c[1] - a[1], c[2] - a[2]
    return ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx


def cost(a, b): ''')
    f.r("        g = [S[b] if k == a else S[k] for k in f]\n", "        s = [SL[k] for k in f]\n        g = [SL[b] if k == a else SL[k] for k in f]\n")
    f.r("        n0, n1 = np.cross(S[f[1]] - S[f[0]], S[f[2]] - S[f[0]]), np.cross(g[1] - g[0], g[2] - g[0])\n        l = np.linalg.norm(n0) * np.linalg.norm(n1)\n        if l == 0 or n0 @ n1 < .2 * l:",
        "        n0, n1 = cross(*s), cross(*g)\n        l = math.sqrt(n0[0] * n0[0] + n0[1] * n0[1] + n0[2] * n0[2]) * math.sqrt(n1[0] * n1[0] + n1[1] * n1[1] + n1[2] * n1[2])\n        if l == 0 or n0[0] * n1[0] + n0[1] * n1[1] + n0[2] * n1[2] < .2 * l:")
    f.r("heap = []\n", "SL = S.tolist()\nheap = []\n").r("import heapq\n", "import heapq\nimport math\n")
with E(W + '/tools/head2.py') as f:
    f.r("z = np.load(npz)\n", "z = dict(np.load(npz))\n").r("import glob\nimport os\nBIAS", "sys.exit()\nimport glob\nimport os\nBIAS")
with E(W + '/tools/heads.py') as f:
    f.r("def sheet(big, small, to):\n", "def sheet(big, small, to):\n    return\n")
with E(W + '/tools/head2.py') as f: f.r("    for _ in range(frame):\n", "    for _ in range(0):          # there is only that one\n")
with E(W + '/tools/mirror.py') as f:          # the search for the poses was done before: ship/mirror.json
    a, b = f.s.index("sq = (F * F).sum(1)"), f.s.index("name = lambda q:")
    f.s = f.s[:a] + "sq = (F * F).sum(1)\npick = json.load(open(os.path.expanduser('~/sm64sa1/ship/mirror.json')))\nof = np.sqrt(np.maximum(0, sq[:, None] + sq[None, pick] - 2 * F @ F[pick].T)).argmin(1)\n" + f.s[b:]
    a = f.s.index("print('off by"); f.s = f.s[:a] + f.s[f.s.index("low = [", a):]
with E(W + '/tools/lists.c') as f:            # what can be seen was found before: ship/seen, ship/lists
    f.r('if (!q || fread(likely, 1, 2048, q) != 2048) {', 'if (!getenv("SEENIN") && (!q || fread(likely, 1, 2048, q) != 2048)) {').r('return 1; } fclose(q); }\n    { char *d', 'return 1; } if (q) fclose(q); }\n    { char *d')
    f.r('    raw = load("raw", &rawn); memcpy', '    if (getenv("SEENIN")) { np = 0; nl = 0; goto known; }\n    raw = load("raw", &rawn); memcpy')
    f.r('    P = load("polys0", &n);', '    known: P = load("polys0", &n);').r('if (!getenv("ASIS")) { int en, *e', 'if (!getenv("ASIS") && nl) { int en, *e')
    f.r('    for (i = 0; i < np; i++) if (map[i]) for (k = 0; k < (P[24 * i] & 15); k++) (wets', '''    if (getenv("SEENIN")) { FILE *s = fopen(getenv("SEENIN"), "rb"); u16 w[2]; fread(w, 2, 2, s); if (w[0] != np) { printf("%s: FAILED %d polygons, not %d\\n", name, np, w[0]); return 1; } while (fread(w, 2, 1, s)) map[w[0]] = 1; fclose(s); }
    if (getenv("SEENOUT")) { FILE *s = fopen(getenv("SEENOUT"), "wb"); u16 w = np; fwrite(&w, 2, 1, s); for (i = w = 0; i < np; i++) w += map[i] != 0; fwrite(&w, 2, 1, s); for (i = 0; i < np; i++) if (w = i, map[i]) fwrite(&w, 2, 1, s); fclose(s); }
    for (i = 0; i < np; i++) if (map[i]) for (k = 0; k < (P[24 * i] & 15); k++) (wets''')
    f.r('order[i] = i;\n', 'order[i] = i;\n    if (getenv("SEENIN")) { char p[400]; FILE *q; int o, c = 0; char *had = calloc(np, 1); sprintf(p, "%s.order", getenv("SEENIN")); q = fopen(p, "rb"); while (q && fread(&o, 4, 1, q)) { order[c++] = o; had[o] = 1; } for (i = 0; i < np; i++) if (!had[i]) order[c++] = i; if (q) fclose(q); } else\n')
    f.r('    fclose(fr);\n', '    fclose(fr); if (getenv("SEENIN")) return 0;\n    if (getenv("SEENOUT")) { char p[400]; FILE *q; sprintf(p, "%s.order", getenv("SEENOUT")); q = fopen(p, "wb"); fwrite(source, 4, firstmark, q); fclose(q); return 0; }\n')
with E(W + '/tools/sound/convert.py') as f:
    f.r('return int(np.clip(round(freq * m.rate * 4096), 1, 0x3FFF))', 'return int(max(1, min(0x3FFF, round(freq * m.rate * 4096))))')
with E(W + '/tools/sound/notes.py') as f:     # an envelope is known by its address: another one in each log on the PC, but in the page the same in several
    f.r("int(q['env'][0])", "(name, int(q['env'][0]))")
with E(W + '/tools/sound/instr.py') as f:
    # sums in 32 bits, one after the other as the PC's plain BLAS adds them: which envelope is best can hang on the last digit
    f.r("    e = ((c[:, :n] - want.astype(np.float32)) ** 2) @ weight.astype(np.float32)", "    e = np.add.reduce(np.ascontiguousarray((((c[:, :n] - want.astype(np.float32)) ** 2) * weight.astype(np.float32)).T), axis=0)")
    f.r("(a @ a)", "dot(a, a)").r("x[e - n:e] @ x[a - n:a] / np.sqrt((x[e - n:e] @ x[e - n:e]) * (x[a - n:a] @ x[a - n:a]) + 1)", "dot(x[e - n:e], x[a - n:a]) / np.sqrt(dot(x[e - n:e], x[e - n:e]) * dot(x[a - n:a], x[a - n:a]) + 1)")
    # where a looped sample starts again was searched for before: ship/loops.json (RECLOOPS: written)
    f.r("        r = find_loop(x, max(", "        r = LOOPS.get(NOW[0]) or find_loop(x, max(").r("        a, e = r[1], r[2]\n", "        a, e = r[1], r[2]\n        if os.environ.get('RECLOOPS'):\n            print(NOW[0], int(a), int(e), file=open(os.environ['RECLOOPS'], 'a'))\n")
    f.r("def find_loop(", "NOW, LOOPS = [''], {}\n_l = os.path.expanduser('~/sm64sa1/ship/loops.txt')\nif os.path.exists(_l):\n    LOOPS = {l.split()[0]: (0, *map(int, l.split()[1:])) for l in open(_l)}\n\n\ndef find_loop(")
    f.r("def rms(x, w):", "def dot(a, b): return np.add.accumulate(a * b)[-1]\n\n\ndef rms(x, w):")
    a, b = f.s.index("_so = OUT + 'brr.so'"), f.s.index('def encode('); f.s = f.s[:a] + 'import accel\n\n\n' + f.s[b:]
    f.r('_lib.brr_encode(x.ctypes.data_as(ctypes.c_void_p), len(x), loop, out.ctypes.data_as(ctypes.c_void_p))', "accel.call('brr_encode', x, len(x), loop, out, back=(3,))")
    f.s += '''

_make = make


def make(s, x, rate, sec, mid):
    """each once: several can work at them (warm.py)"""
    import hashlib, pickle
    q = float(rate), float(sec), float(mid)
    f = OUT + 'made/' + hashlib.md5(repr((getattr(s, 'key', 'saw'), s.start, s.end, s.count, q)).encode()).hexdigest()
    if not os.path.exists(f):
        os.makedirs(OUT + 'made', exist_ok=True)
        NOW[0] = os.path.basename(f)[:8]
        m = _make(s, x, rate, sec, mid)
        if os.environ.get('RECORD'):
            print(repr((getattr(s, 'key', 0x80000080),) + q), file=open(os.environ['RECORD'], 'a'))
        open(f + '.%d' % os.getpid(), 'wb').write(pickle.dumps(m))
        os.replace(f + '.%d' % os.getpid(), f)
    return pickle.loads(open(f, 'rb').read())
'''
    f.r('_lib.brr_decode(a.ctypes.data_as(ctypes.c_void_p), len(a) // 9, out.ctypes.data_as(ctypes.c_void_p))', "accel.call('brr_decode', a, len(a) // 9, out, back=(2,))").r('import ctypes\n', '')
with E(W + '/tools/sound/samples.py') as f:
    f.r('            s.names, s.tunings, s._pcm = ', '            s.key = key\n            s.names, s.tunings, s._pcm = ')
    f.r('''    """VADPCM: 9 bytes, 16 samples"""\n''', '''    """VADPCM: 9 bytes, 16 samples"""
    import accel
    out = np.zeros(len(d) // 9 * 16, np.int16)
    accel.call('vadpcm', bytes(d), len(d) // 9 * 9, np.array([[*a, *b] for a, b in book], np.int16).reshape(-1), npred, out, back=(4,))
    return out


def decode_slow(d, book, order, npred):\n''')
import e4; e4.patch(E, W, G, REAL, HERE)
import e5; e5.patch(E, W, G, REAL, HERE)
