#!/usr/bin/env python3
"""genmath.py > vectors.h: what the routines of sa1/math.S should give"""
import random
random.seed(1)
M = 0xFFFFFFFF
s = lambda v: v - (1 << 32) if v & 0x80000000 else v
def r32():
    v = random.getrandbits(32)
    return (s(v) >> random.randrange(32)) & M
def fdiv(a, b):
    if abs(a) >> 14 >= abs(b) or a == -(1 << 31):
        return 0x80000000 if (a < 0) != (b < 0) else 0x7FFFFFFF
    q = (abs(a) << 16) // abs(b)
    return -q if (a < 0) != (b < 0) else q
h = lambda v: v - 65536 if v & 0x8000 else v
def side(a, b, c, d):
    p, q = h(a) * h(b), h(c) * h(d)
    return 0 if p < q else 2 if p == q else 1
def slope(n, d):
    n, d = min(n, d), max(n, d)
    return n * 2048 // d if n != d else 0
def frec(v):
    s = max(0, v.bit_length() - 16)
    return M // (v >> s) >> s if v else 0
edge = [0, 1, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0xFFFF0000, M]
rows = [(a, b) for a in edge for b in edge] + [(r32(), r32()) for _ in range(1500)]
print('static const uint32_t vectors[][18] = {')
for a, b in rows:
    al, bl = a & 0xFFFF, b & 0xFFFF
    t = abs(s(a)) * bl >> 16
    d = b & 0xFF or 1
    q = abs(s(a)) // (abs(s(b)) or 1)
    print('{%s},' % ','.join('%#xu' % (v & M) for v in (
        a, b, s(a) * s(b) >> 16, -t if s(a) < 0 else t, al * bl & 0xFFFF, a * b, al * bl, al // d, al % d,
        a // (b or 1), a % (b or 1), -q if (s(a) < 0) != (s(b) < 0) else q, al // (bl or 1), M // (bl or 1), fdiv(s(a), s(b)), side(al, a >> 16, bl, b >> 16), frec(a), slope(al, bl))))
print('};')
