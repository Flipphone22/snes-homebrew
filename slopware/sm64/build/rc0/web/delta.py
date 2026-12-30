"""delta.py ROM FILE OUT ...: files without what is in the cartridge: pieces of it (as it is, or with the bytes of each 2 or 4 the other way round) become their places. web/engine.js: undelta.
OUT: 'DLT1', length, then pieces: how many bytes of its own, how many copied (numbers of 7 bits a byte), and if any: way + 5 * place; those bytes of its own"""
import os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import refill

LEAST = 9


def letters():
    """the cartridge's letters as ours: those of its dialogs; its credits' as ours, small ones and _"""
    a, b = bytearray(256), bytearray(256)
    for first, l in ((0, '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz\'.'), (0x6F, ','), (0x9E, ' -'), (0xE1, '('), (0xE3, ')+&:'), (0xF2, '!'), (0xF4, '?')):
        a[first:first + len(l)] = l.encode()
    for c in range(65, 91): b[c] = c + 32
    b[32] = 95; b[46] = 46
    return bytes(a), bytes(b)


def ways(pool):
    p = np.frombuffer(pool, np.uint8); p = p[:len(p) & ~3]
    return [p, p.reshape(-1, 2)[:, ::-1].reshape(-1), p.reshape(-1, 4)[:, ::-1].reshape(-1)] + [np.frombuffer(p.tobytes().translate(t), np.uint8) for t in letters()]


def words(a, at):
    a = a.astype(np.uint64); r = np.zeros(len(at), np.uint64)
    for k in range(8): r = r << np.uint64(8) | a[at + k]
    return r


class Index:
    def __init__(self, pool):
        self.w = ways(pool); self.t = []
        for a in self.w:
            at = np.arange(0, len(a) - 8, 2 if len(self.t) in (1, 2) else 1, dtype=np.int64); k = words(a, at)
            keep = np.ones(len(k), bool)                # nothing that is only a few values
            for q in (0,): keep &= (k & np.uint64(0xFFFFFFFF)) != (k >> np.uint64(32))
            if len(self.t) > 2:         # letters only
                z = np.concatenate([[0], np.cumsum(a == 0)]); keep &= z[at + 8] == z[at]
            k, at = k[keep], at[keep]; o = np.argsort(k, kind='stable'); self.t.append((k[o], at[o]))


def num(n):
    b = bytearray()
    while n > 127: b.append(n & 127 | 128); n >>= 7
    b.append(n); return bytes(b)


def encode(x, ix, least=LEAST):
    b = np.frombuffer(x, np.uint8); n = len(b); best = np.zeros(n, np.int64); src = np.zeros(n, np.int64); way = np.zeros(n, np.int8)
    if n > 8:
        at = np.arange(n - 8); k = words(b, at)
        for w, (keys, places) in enumerate(ix.t):
            a = ix.w[w]; i = np.searchsorted(keys, k); hit = np.flatnonzero((i < len(keys)) & (keys[np.minimum(i, len(keys) - 1)] == k)); done = -1; j = 0
            while j < len(hit):
                h = int(hit[j])
                if h <= done: j = int(np.searchsorted(hit, done + 1)); continue
                top, where = 0, 0
                for c in range(int(i[h]), min(int(i[h]) + 24, len(keys))):
                    if keys[c] != k[h]: break
                    p = int(places[c]); m = 8; z = min(n - h, len(a) - p)
                    while m < z:
                        s = min(4096, z - m); d = np.flatnonzero(b[h + m:h + m + s] != a[p + m:p + m + s])
                        if len(d): m += int(d[0]); break
                        m += s
                    if m > top: top, where = m, p
                if top > best[h]: best[h], src[h], way[h] = top, where, w
                done = h if top < least else h + top - 8
                j += 1
    out, own, i, copied = bytearray(b'DLT1' + struct.pack('<I', n)), 0, 0, 0
    lit = 0; todo = np.flatnonzero(best >= least)
    for h in todo:
        h = int(h)
        if h < lit: 
            cut = lit - h
            if best[h] - cut < least: continue
            m, p, s = int(best[h]) - cut, int(src[h]) + cut, lit
        else: m, p, s = int(best[h]), int(src[h]), h
        if len(set(x[s:s + m])) < 5: continue           # filling
        out += num(s - lit) + num(m) + num(p * 5 + int(way[h])) + x[lit:s]; lit = s + m; copied += m
    out += num(n - lit) + num(0) + x[lit:]
    return bytes(out), copied


def decode(d, w):
    n, = struct.unpack_from('<I', d, 4); out, i = bytearray(), 8
    def get():
        nonlocal i
        r = s = 0
        while True:
            c = d[i]; i += 1; r |= (c & 127) << s; s += 7
            if c < 128: return r
    while len(out) < n:
        l, m = get(), get(); q = get() if m else 0
        out += d[i:i + l]; i += l
        if m: out += w[q % 5][q // 5:q // 5 + m].tobytes()
    return bytes(out)


if __name__ == '__main__':
    pool = refill.pool(open(sys.argv[1], 'rb').read()); ix = Index(pool)
    for f, o in zip(sys.argv[2::2], sys.argv[3::2]):
        x = open(f, 'rb').read(); d, c = encode(x, ix); assert decode(d, ix.w) == x, f; open(o, 'wb').write(d); print('%-14s %8d bytes, %7d from the cartridge, %8d of its own' % (os.path.basename(f), len(x), c, len(x) - c), flush=True)
