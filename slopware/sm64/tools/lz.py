#!/usr/bin/env python3
"""lz.py IN OUT [SPLIT]: for sa1/head.S's lz: a byte, high half: so many bytes as they are, low half: 4 and so many from before (15: more in the next bytes, while they are 255);
the bytes; how far back, 2 bytes, 0: the end. What is behind SPLIT is a second such thing. In front: 2 bytes, where that begins"""
import sys


def pack(b):
    out, i, start, last = bytearray(), 0, 0, {}

    def long(n):
        while n >= 255:
            out.append(255)
            n -= 255
        out.append(n)

    def part(lit, back, n):
        m = n - 4 if back else 0
        out.append(min(15, len(lit)) << 4 | min(15, m))
        if len(lit) > 14:
            long(len(lit) - 15)
        out.extend(lit)
        out.extend(back.to_bytes(2, 'little'))
        if m > 14:
            long(m - 15)

    def best(i):
        top, at = 0, 0
        for j in reversed(last.get(b[i:i + 4], [])[-600:]):
            n = 4
            while i + n < len(b) and b[j + n] == b[i + n] and n < 20000:
                n += 1
            if n > top:
                top, at = n, j
                if n > 200:
                    break
        return top, at

    def learn(i):
        last.setdefault(b[i:i + 4], []).append(i)

    while i < len(b) - 4:
        n, j = best(i)
        if n >= 4:
            learn(i)
            if n < 200 and best(i + 1)[0] > n + 1:
                i += 1
                continue
            part(b[start:i], i - j, n)
            for k in range(i + 1, min(i + n, len(b) - 4)):
                learn(k)
            i += n
            start = i
        else:
            learn(i)
            i += 1
    part(b[start:], 0, 0)
    return bytes(out)


if __name__ == '__main__':
    b = open(sys.argv[1], 'rb').read()
    cut = int(sys.argv[3]) if len(sys.argv) > 3 else len(b)
    one, two = pack(b[:cut]), pack(b[cut:]) if cut < len(b) else b''
    open(sys.argv[2], 'wb').write((len(one) + 2).to_bytes(2, 'little') + one + two)
    print(sys.argv[2].split('/')[-1], len(b), 'to', len(one) + len(two) + 2)
