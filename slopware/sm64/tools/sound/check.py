"""Reads streams as snd/driver.c does: check.py songN.bin BASE: each voice's length, and whether the second round is like the first"""
import struct
import sys


def play(img, base, at, ticks):
    """[(tick, event...)] until so many ticks or its end"""
    u16 = lambda p: struct.unpack_from('<H', img, p - base)[0]
    b = lambda p: img[p - base]
    lo, hi, ins, wait, gate, left, right, insp = struct.unpack_from('<8H', img, 0)
    out, now, copying, back, ln, hold, jumps = [], 0, 0, 0, 0, 0, []
    p = at
    while now < ticks:
        if copying:
            copying -= 1
            if not copying:
                p = back
        c = b(p)
        p += 1
        w = None
        if c < 0x80:
            assert c < hi - lo, (now, 'tone', c)
            out.append((now, 'note', c, hold))
            w = ln
        elif c < 0xC0:
            assert c - 0x80 < gate - wait
            ln, hold = b(wait + c - 0x80), b(gate + c - 0x80)
        elif c < 0xF0:
            assert c - 0xC0 < right - left
            out.append((now, 'vol', b(left + c - 0xC0), b(right + c - 0xC0)))
        elif c == 0xF0:
            w = b(p)
            p += 1
        elif c == 0xF1:
            ln, hold = b(p), b(p + 1)
            p += 2
        elif c == 0xF2:
            out.append((now, 'vol', b(p), b(p + 1)))
            p += 2
        elif c in (0xF3, 0xF9):
            out.append((now, 'slide' if c == 0xF3 else 'pitch', u16(p)))
            p += 2
        elif c == 0xF4:
            assert not copying, (now, 'copy in a copy')
            back, copying, p = p + 3, b(p + 2), u16(p)
        elif c == 0xF5:
            jumps.append(now)
            p = u16(p)
        elif c == 0xF6:
            break
        elif c == 0xF7:
            out.append((now, 'release'))
        elif c == 0xF8:
            out.append((now, 'tempo', b(p)))
            p += 1
        elif c == 0xFB:
            out.append((now, 'note', b(p), hold))
            p += 1
            w = ln
        elif c == 0xFA:
            out.append((now, 'swell'))
        else:
            raise AssertionError((now, 'code', c))
        if w is not None:
            assert w, (now, 'waits for nothing')
            now += w
    return out, now, jumps


if __name__ == '__main__':
    img, base = open(sys.argv[1], 'rb').read(), int(sys.argv[2], 0)
    ends = set()
    for v in range(8):
        at = struct.unpack_from('<H', img, 16 + 2 * v)[0]
        out, now, jumps = play(img, base, at, 40000)
        ends.add(tuple(jumps[:2]))
        per = jumps[1] - jumps[0]
        two = [[x[1:] for x in out if a <= x[0] < b] for a, b in ((jumps[0], jumps[1]), (jumps[1], jumps[1] + per))]
        assert two[0] == two[1] or jumps[1] + per > 40000, v
        print('voice', v, 'notes', sum(x[1] == 'note' for x in out if x[0] < jumps[0]), 'jumps', jumps[:3])
    assert len(ends) == 1, ends
