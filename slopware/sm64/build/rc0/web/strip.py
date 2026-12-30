"""strip.py GBA files.txt ROM OUT: takes the cartridge's data out of the source files (see refill.py), and counts what is left"""
import re, struct, sys, collections, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import refill as R
gba, listing, romf, out = sys.argv[1:5]
rom = open(romf, 'rb').read(); b = R.pool(rom); print('pool', len(b) >> 10, 'KB')
chars = R.charmap(open(gba + '/sm64/charmap.txt', encoding='utf8').read()); inv = sorted(((v, k) for k, v in chars.items() if len(k) == 1), key=lambda q: -len(q[0]))
N = r'(-?0[xX][0-9a-fA-F]+|-?\d+)'; S = r'\s*,\s*'; stat = collections.Counter()
def num(x): return int(x, 0) if x.lower().lstrip('-').startswith('0x') or x.strip('-') == '0' else int(x)
def s16(*v): return struct.pack('>%dH' % len(v), *(x & 65535 for x in v))
def b36(n):
    s, m = '', abs(n)
    while m: s = '0123456789abcdefghijklmnopqrstuvwxyz'[m % 36] + s; m //= 36
    return ('-' if n < 0 else '') + (s or '0')
class F:
    near = 0
    def find(self, q, step=2):
        """the nearest place behind the last one, else the first"""
        best = None
        for start in (self.near, len(rom), 0):
            at = b.find(q, start)
            while at >= 0 and at % step: at = b.find(q, at + 1)
            if at >= 0: best = at; break
        return best
    def rel(self, at): d = at - self.near; self.near = at; return b36(d)
KIND = [('V', re.compile(r'\s*\{\{\{\s*' + N + S + N + S + N + r'\s*\}\s*,\s*' + N + r'\s*,\s*\{\s*' + N + S + N + r'\s*\}\s*,\s*\{\s*' + N + S + N + S + N + S + N + r'\s*\}\}\},?\s*$'), 16, lambda v: struct.pack('>6H4B', *(x & 65535 for x in v[:6]), *(x & 255 for x in v[6:]))),
        ('C', re.compile(r'\s*COL_VERTEX\(' + N + S + N + S + N + r'\),?\s*$'), 6, lambda v: s16(*v)), ('D', re.compile(r'\s*COL_TRI\(' + N + S + N + S + N + r'\),?\s*$'), 6, lambda v: s16(*v)),
        ('E', re.compile(r'\s*COL_TRI_SPECIAL\(' + N + S + N + S + N + S + N + r'\),?\s*$'), 8, lambda v: s16(*v)),
        ('T', re.compile(r'\s*gsSP1Triangle\(\s*' + S.join([N] * 4) + r'\),?\s*$'), 8, lambda v: bytes([0xBF, 0, 0, 0, v[3], v[0] * 10, v[1] * 10, v[2] * 10])),
        ('U', re.compile(r'\s*gsSP2Triangles\(\s*' + S.join([N] * 8) + r'\),?\s*$'), 16, lambda v: bytes([0xBF, 0, 0, 0, v[3], v[0] * 10, v[1] * 10, v[2] * 10, 0xBF, 0, 0, 0, v[7], v[4] * 10, v[5] * 10, v[6] * 10]))]
ROW = re.compile(r'\s*' + N + r'(\s*,\s*' + N + r')*\s*,?\s*(?://[^\n]*)?$'); ARR = re.compile(r'\b(?:([su])(8|16|32)|(RoomData)|PaintingData|Movtex|Trajectory|MacroObject)\s+\w+\[[^\]]*\](?:\[[^\]]*\])*\s*=\s*\{')
from ours import ours
def runs(f, kind, items, size, src):
    """items: the bytes of each line; as few pieces as can be: all places of the next few lines, the one that goes on for longest"""
    out, i = '', 0
    while i < len(items):
        best = (0, 0, None)
        for few in (6, 2, 1):
            q = b''.join(items[i:i + few]); at = b.find(q); seen = 0
            while at >= 0 and seen < 400:
                if at % 2 == 0:
                    n = min(few, len(items) - i)
                    while i + n < len(items) and b.startswith(items[i + n], at + n * size): n += 1
                    best = max(best, (n, -abs(at - f.near), at)); seen += 1
                at = b.find(q, at + 1)
            if best[0]: break
        n, _, at = best
        if not n: out += src[i]; stat['missed ' + kind] += 1; i += 1; continue
        out += '\x01%s%s %d\x01' % (kind, f.rel(at), n); stat['found ' + kind] += n; i += n
    return out
def strip(name, t):
    f = F(); out, i, width = [], 0, 0
    t = ours(t.replace('\r', ''))
    # lights
    def light(g):
        v = [num(x) for x in re.findall(N, g.group(1))]
        if len(v) != 9: return g.group(0)
        q = bytes(v[:3] + [0] + v[:3] + [0] + v[3:6] + [0] + v[3:6] + [0] + v[6:9] + [0]); at = f.find(q)
        if at is None: stat['missed L'] += 1; return g.group(0)
        stat['found L'] += 1; k = '\x01L%s 1\x01' % f.rel(at); return k
    # a pass by lines, in order, so that what is near stays near
    text, pos = '', 0
    L = re.split(r'(?<=\n)', t); i = 0
    while i < len(L):
        l = L[i]
        if 'gdSPDefLights1(' in l:
            j = i; s = l
            while ');' not in s: j += 1; s += L[j]
            text += re.sub(r'\s*=\s*gdSPDefLights1\((.*?)\);', light, s, flags=re.S); i = j + 1; continue
        g = ARR.search(l)
        if g: width = int(g.group(2)) // 8 if g.group(2) else 1 if g.group(3) else 2
        if width and ROW.match(l) and not g:
            j, items, src, all_ = i, [], [], []
            while j < len(L) and ROW.match(L[j]):
                v = [num(x) for x in re.findall(N, L[j].split('//')[0])]; all_ += v; items.append(b''.join((x & (1 << 8 * width) - 1).to_bytes(width, 'big') for x in v)); src.append(L[j]); j += 1
            q = b''.join(items); at = f.find(q, 1 if width == 1 else 2) if len(q) >= 4 and not (min(all_) < 0 and max(all_) >= 1 << 8 * width - 1) else None
            if at is not None: text += '\x01%s%s %d\x01' % (({1: 'A', 2: 'S', 4: 'I'} if min(all_) < 0 or max(all_) < 1 << 8 * width - 1 and not any('x' in x.lower() for x in src) else {1: 'B', 2: 'H', 4: 'W'})[width], f.rel(at), len(q) // width); stat['found array'] += len(q) // width
            else: text += ''.join(src); stat['missed array'] += len(q) // width
            i = j; continue
        if '};' in l: width = 0
        for k, r, size, enc in KIND:
            if r.match(l):
                j, items, src = i, [], []
                while j < len(L) and (g := r.match(L[j])): items.append(enc([num(x) for x in g.groups()])); src.append(L[j]); j += 1
                text += runs(f, k, items, size, src); i = j; break
        else:
            if re.match(r'\s*(OBJECT|MACRO_OBJECT|SPECIAL_OBJECT|TRAJECTORY_|GEO_|WARP|MARIO_POS|INSTANT_WARP|WHIRLPOOL|MOV_TEX|FLOWING)\w*\s*\(', l) or name.endswith('trajectory.inc.c'):
                def three(g):
                    v = [num(x) for x in re.findall(N, re.sub(r'/\*.*?\*/', '', g.group(0)))]
                    if not any(abs(x) > 1 for x in v) or max(map(abs, v)) > 65535: return g.group(0)
                    for m in range(len(v), 2, -1):
                        at = f.find(s16(*v[:m]))
                        if at is not None: break
                    else: stat['missed place'] += 1; return g.group(0)
                    stat['found place'] += 1; k = [0]; mark = '\x02%s %d\x02' % (f.rel(at), m)
                    def put(h):
                        if h.group(0)[:2] == '/*' or k[0] >= m: return h.group(0)
                        k[0] += 1; return mark if k[0] == 1 else '\x03'
                    return re.sub(r'/\*.*?\*/|' + N, put, g.group(0))
                C = r'\s*(?:/\*.*?\*/\s*)*'
                l = re.sub(r'(?<![\w.])-?\d+(?:' + C + ',' + C + r'-?\d+(?![\w.])){2,}', three, l)
            text += l; i += 1
    def words(g):
        def piece(h):
            w, q, k = h.group(0), b'', 0
            while k < len(w):
                for c, v in inv:
                    if w.startswith(c, k): q += v; k += len(c); break
                else: stat['missed text'] += 1; return w
            at = f.find(q, 1) if len(q) > 2 else None
            if at is None or R.string(b, at, len(q), chars) != w: stat['missed letters'] += len(w); return w
            stat['found letters'] += len(w); return '\x04' + f.rel(at) + ' %d\x04' % len(q)
        return re.sub(r'(?<=")[^"]*(?=")', lambda p: re.sub(r'[^\\\n"\x01-\x04]+', lambda h: h.group(0) if p.group(0)[h.start()-1:h.start()] == '\\' and h.group(0)[0] == 'n' and len(h.group(0)) == 1 else ('n' + piece(re.match('(?s).*', h.group(0)[1:])) if p.group(0)[h.start()-1:h.start()] == '\\' and h.group(0)[0] == 'n' else piece(h)), p.group(0)), g.group(0))
    if '_("' in text and '\x01' not in text: text = re.sub(r'_\((\s*("(?:[^"\\]|\\.|\\\n)*"|[A-Z_]+))+\s*\)', words, text, flags=re.S)
    return text
names = sorted(n for n in set(re.sub('.*/sm64sa1/gba/', '', l) for l in open(listing).read().split()) if not n.startswith('tools/')) + ['sm64/charmap.txt', 'sm64/assets.json']
def job(n):
    stat.clear(); raw = open(gba + '/' + n, 'rb').read()
    try: t = raw.decode('utf8')
    except UnicodeDecodeError: return n, None, {}
    return n, (strip(n, t) if n.endswith(('.c', '.h', '.in')) and '/tools/' not in n else t).encode('utf8'), dict(stat)
if __name__ == '__main__':
    import multiprocessing as mp
    blob, rest, total = b'', [], collections.Counter()
    with mp.get_context('fork').Pool(10) as p:
        for n, e, c in p.imap(job, list(dict.fromkeys(names)), 4):
            if e is None: print('not text', n); continue
            blob += n.encode() + b'\0' + struct.pack('<I', len(e)) + e; rest.append((len(e), n)); total.update(c)
    open(out, 'wb').write(blob); print(dict(total)); print(len(blob) >> 10, 'KB;', sorted(rest)[::-1][:12])
