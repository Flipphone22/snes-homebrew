"""closemodel.py: .Lclose, the RUNS loops and .Laround, with their 8 and 16 bit carries, against (fr - i * step) >> 9 & 127 for each pixel"""
import random, sys
random.seed(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
def rows_of(fr, step, rows): return [((fr - i * step) & 0xffff) >> 9 & 127 for i in range(rows)]
def drawn(fr, step, rows):
    last = fr - (rows - 1) * step
    if last < -65536: return None
    q = (last & 0xffff) >> 9 & 127; low = fr >> 9 & 127
    if last < 0: T = list(range(q, 128)) + list(range(0, low + 1)); assert len(T) <= 129, len(T)
    else:
        T = list(range(q, low + 1))
        if low < q: return None                  # more than 128 rows of the texture
    r = len(T) - 1; k = 512 // step; rem = 512 - k * step
    u = fr & 511; more = u // step; u %= step; out = []
    first = more + 1 if r else rows
    if step < 86: assert 0 < first <= 128 and k <= 85 and r <= 255
    else:
        assert r < {5: 28, 4: 34, 3: 45, 2: 66, 1: 128}[k], (step, rows, r)
        if r == 0: return None
    out += [T[r]] * first
    if k > 1: a = u + 256 - step; fix = 255 - step; top = 256; add = rem
    else: a = ((u & 511) << 7) + ((512 - step) << 7); add = (512 - step) << 7; fix = add - 1; top = 65536
    assert 0 <= a < top, (a, step)
    for i in range(r - 1, 0, -1):
        out += [T[i]] * k; a += add
        if a >= top: a = a - top + fix + 1; out += [T[i]]; assert a < top
    if r: left = rows - len(out); assert 0 < left <= (k + 1), (fr, step, rows, left); out += [T[0]] * left
    return out
n = bad = around = 0
def one(fr, step, rows):
    global n, bad, around
    d = drawn(fr, step, rows)
    if d is None: return
    n += 1; around += fr < (rows - 1) * step
    if d != rows_of(fr, step, rows):
        bad += 1
        if bad < 5: print('differs', fr, step, rows)
for step in range(6, 86):
    for rows in range(10, 129):
        for _ in range(12): one(random.randrange(65536), step, rows)
        for fr in (0, 511, 512, 65535, (rows - 1) * step, (rows - 1) * step - 1): one(fr & 65535, step, rows)
print('steps 6 to 85: %d columns, %d go around, %d differ' % (n, around, bad)); n = bad = around = 0
for step in range(86, 513):
    for _ in range(300): one(random.randrange(65536), step, random.randrange(10, 129))
print('steps 86 to 512: %d columns, %d go around, %d differ' % (n, around, bad))
