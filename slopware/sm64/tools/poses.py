#!/usr/bin/env python3
"""poses.py: Mario's poses smaller, for tools/pack.py. What he does all the time stays as tools/mario.py made it; another one is
what it has that a whole one has not: half a byte for each number, and the ones that differ by more behind them. The SNES's
processor puts them together (snes/main.s, m_packed; game/render.c, unpack). Nothing is lost.

A whole one: RECORD bytes, up to 8 on. Another: the middle and the radius, 8 bytes; where his head's right, up and ahead are, 9;
nothing, 1; the whole one's place / 8; 106 bytes of halves, 8 = none; 38, a bit for each number that differs by more and each triangle
that has other shades; those numbers and shades. The table of frames has places / 8."""
import hashlib
import os
import re
import struct
import numpy as np

EVERY = '''RUNNING WALKING TIPTOE START_TIPTOE SINGLE_JUMP DOUBLE_JUMP_RISE DOUBLE_JUMP_FALL TRIPLE_JUMP LAND_FROM_SINGLE_JUMP LAND_FROM_DOUBLE_JUMP
BACKFLIP SLIDEFLIP SKID_ON_GROUND TURNING_PART1 TURNING_PART2 GENERAL_FALL DIVE SLIDE_DIVE FAST_LONGJUMP SLOW_LONGJUMP START_WALLKICK SLIDEJUMP
FORWARD_SPINNING BACKWARD_SPINNING GROUND_POUND START_GROUND_POUND IDLE_HEAD_LEFT IDLE_HEAD_RIGHT IDLE_HEAD_CENTER FIRST_PUNCH SECOND_PUNCH
FIRST_PERSON'''.split()


def squeeze(records, table, first, names, V, T):
    """records: bytes, all of one size; table: each frame's record. The bytes, the new table, and from which place / 8 on they are not whole"""
    f = np.frombuffer(b''.join(records), np.uint8).reshape(len(records), -1).astype(int)
    n, size = f.shape
    C, S = f[:, 8:8 + 3 * V], f[:, 8 + 3 * V:8 + 3 * V + T]
    whole = (size + 7) & ~7

    def costs(i):
        d = C[i] - C
        return 164 + ((d < -8) | (d > 7)).sum(1) + (S != S[i]).sum(1) + 4
    M = np.stack([costs(i) for i in range(n)]).astype(float)       # M[i, j]: i, from j
    np.fill_diagonal(M, 9999)
    keep = set()
    for i, name in enumerate(names):
        if name in EVERY:
            keep |= set(table[first[i]:first[i + 1] if i + 1 < len(first) else len(table)])
    base = sorted(keep)
    cur = np.minimum(np.full(n, float(whole)), M[:, base].min(1) if base else 9999)
    cur[base] = whole
    G = M.copy()
    G[base, :] = 9999
    while True:
        gain = np.maximum(cur[:, None] - G, 0).sum(0) - (whole - cur)
        gain[base] = -1
        j = int(gain.argmax())
        if gain[j] <= 0:
            break
        base.append(j)
        cur = np.minimum(cur, G[:, j])
        G[j, :] = 9999
        cur[base] = whole
    base = set(base)
    B = np.array(sorted(base))
    of = {i: int(B[M[i, B].argmin()]) for i in range(n) if i not in base}
    base |= {i for i, j in of.items() if M[i, j] >= whole}
    out, at = bytearray(), {}
    for i in sorted(base):
        at[i] = len(out) // 8
        out += records[i].ljust(whole, b'\0')
    packed = len(out) // 8
    for i in range(n):
        if i in base:
            continue
        j, r = of[i], records[i]
        d = C[i] - C[j]
        far = [k for k in range(3 * V) if not -8 <= d[k] <= 7]
        h = [0 if k in far else int(d[k]) for k in range(3 * V)] + [0, 0]
        h = [x + 8 for x in h]
        for k in far:
            h[k] = 8
        half = bytes(h[4 * (k // 2) + k % 2] | h[4 * (k // 2) + 2 + k % 2] << 4 for k in range(len(h) // 2))
        other = [k for k in range(T) if S[i][k] != S[j][k]]
        mask = sum(1 << k for k in far) + sum(1 << 3 * V + k for k in other)
        rec = r[:8] + r[8 + 3 * V + T:][:9] + bytes(1) + struct.pack('<H', at[j]) + half + mask.to_bytes(38, 'little')
        assert len(rec) == 164 and len(half) == 106
        rec += bytes(int(C[i][k]) for k in far) + bytes(int(S[i][k]) for k in other)
        at[i] = len(out) // 8
        out += rec + bytes(-len(rec) % 8)
    assert len(out) // 8 < 65536
    # and back again
    for i in range(n):
        a = 8 * at[i]
        if at[i] < packed:
            assert out[a:a + size] == records[i]
            continue
        b = 8 * struct.unpack_from('<H', out, a + 18)[0]
        c = bytearray(out[b + 8:b + 8 + 3 * V + T])
        for k in range(0, 3 * V + 2, 4):
            w, = struct.unpack_from('<H', out, a + 20 + k // 2)
            for o, x in ((k, w & 0x0F0F), (k + 2, w >> 4 & 0x0F0F)):
                struct.pack_into('<H', c, o, (struct.unpack_from('<H', c, o)[0] + x - 0x0808) & 0xFFFF)
        p = a + 164
        m = int.from_bytes(out[a + 126:p], 'little')
        for k in range(3 * V + T):
            if m >> k & 1:
                c[k] = out[p]
                p += 1
        assert bytes(out[a:a + 8]) + bytes(c) + bytes(out[a + 8:a + 17]) == records[i][:8 + 3 * V + T + 9]
    print('poses: %d, %d of them whole; %d bytes instead of %d' % (n, len(base), len(out), n * size))
    return bytes(out), [at[x] for x in table], packed


def poses(d, records, table, first, V, T):
    """the same, kept in the directory d until something changes"""
    names = [x[11:] for x in re.findall(r'\*/ (MARIO_ANIM_\w+)', open(d + '/../gba/sm64/include/mario_animation_ids.h').read())]
    key = hashlib.sha1(b''.join(records) + repr((table, first, names)).encode() + open(os.path.abspath(__file__), 'rb').read()).hexdigest()
    kept = d + '/mario.poses'
    if os.path.exists(kept) and os.path.exists(kept + '.key'):
        k = open(kept + '.key').read().split()
        if k[0] == key:
            return open(kept, 'rb').read(), [int(x) for x in k[2:]], int(k[1])
    out, new, packed = squeeze(records, table, first, names, V, T)
    open(kept, 'wb').write(out)
    open(kept + '.key', 'w').write(' '.join(map(str, [key, packed] + new)))
    return out, new, packed
