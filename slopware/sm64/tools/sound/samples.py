"""The original's samples out of its cartridge: every sound of every bank, decoded. sounds[address in the tbl] = Sample (tools/sound/notelog.c names them the same)"""
import struct

import numpy as np

CTL, TBL = 5748512, 5846368


class Sample:
    pass


def decode(d, book, order, npred):
    """VADPCM: 9 bytes, 16 samples"""
    out = []
    hist = [0, 0]
    for i in range(0, len(d) - 8, 9):
        scale, pred = d[i] >> 4, d[i] & 15
        a, b = book[pred % npred]
        res = [((x ^ 8) - 8) << scale for q in d[i + 1:i + 9] for x in (q >> 4, q & 15)]
        for h in (0, 8):
            # the original's: from the last two of the eight before, and what is new in these eight
            p, q = hist
            r = res[h:h + 8]
            o = []
            for k in range(8):
                s = a[k] * p + b[k] * q + (r[k] << 11)
                for j in range(k):
                    s += b[k - 1 - j] * r[j]
                o.append(max(-32768, min(32767, s >> 11)))
            out += o
            hist = o[-2:]
    return np.array(out, np.int16)


def load(path):
    r = open(path, 'rb').read()
    u32 = lambda a: struct.unpack_from('>I', r, a)[0]
    got, banks = {}, []
    n = struct.unpack_from('>H', r, CTL + 2)[0]

    def sound(at, b, base, name):
        o, tune = struct.unpack_from('>If', r, at)
        if not o:
            return None
        _, addr, loop, book, size = struct.unpack_from('>5I', r, b + o)
        key = addr + base
        if key not in got:
            s = Sample()
            order, npred = struct.unpack_from('>2i', r, b + book)
            c = struct.unpack_from('>%dh' % (8 * order * npred), r, b + book + 8)
            size -= size % 9
            s.data = r[TBL + key:TBL + key + size]
            s.book = [(c[16 * i:16 * i + 8], c[16 * i + 8:16 * i + 16]) for i in range(npred)]
            s.order, s.npred = order, npred
            s.start, s.end, s.count = struct.unpack_from('>3I', r, b + loop)
            s.names, s.tunings, s._pcm = set(), set(), None
            got[key] = s
        got[key].names.add(name)
        got[key].tunings.add(round(tune, 4))
        return key

    for i in range(n):
        h = CTL + u32(CTL + 4 + 8 * i)
        base = u32(TBL + 4 + 8 * i)
        b = h + 16
        ni, nd = u32(h), u32(h + 4)
        for j in range(ni):
            o = u32(b + 4 + 4 * j)
            if o:
                for k in range(3):
                    sound(b + o + 8 + 8 * k, b, base, '%02X.%d%s' % (i, j, 'lnh'[k]))
        for j in range(nd):
            o = u32(b + u32(b) + 4 * j)
            if o:
                sound(b + o + 4, b, base, '%02X.d%d' % (i, j))
    s = Sample()                        # the player's own sawtooth, 64 samples a cycle
    s._pcm = np.concatenate([np.arange(32) * 1023, np.arange(32) * 1023 - 32737]).astype(np.int16)
    s.start, s.end, s.count, s.data, s.names, s.tunings = 0, 64, 0xFFFFFFFF, b'', {'saw'}, {1}
    got[0x80000080] = s
    return got


def pcm(s):
    if s._pcm is None:
        s._pcm = decode(s.data, s.book, s.order, s.npred)[:s.end if s.end else None]
    return s._pcm
