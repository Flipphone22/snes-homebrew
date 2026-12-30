#!/usr/bin/env python3
"""differ.py DIR FRAMES OUT.ppm PC.pic: the last picture of a scripted run (test/play.sh): SA-1, PC, and where they differ"""
import sys
W, H = 128, 92
n = int(sys.argv[2])
ram = open(sys.argv[1] + '/bwram.bin', 'rb').read()
a = ram[0x10000 + n % 3 * 0x4000:][:W * H]
b = open(sys.argv[4], 'rb').read()[(n - 1) * W * H:n * W * H]
cg = open(sys.argv[1] + '/cgram.bin', 'rb').read()
pal = [bytes(((cg[2 * i] | cg[2 * i + 1] << 8) >> s & 31) << 3 for s in (0, 5, 10)) for i in range(256)]
rows = [y for y in range(H) if a[y * W:y * W + W] != b[y * W:y * W + W]]
print(sum(x != y for x, y in zip(a, b)), 'pixels differ, lines', rows[:20])
for y in rows[:6]:
    x = [x for x in range(W) if a[y * W + x] != b[y * W + x]]
    print(' line', y, 'from', x[0], 'to', x[-1], 'SA-1', a[y * W + x[0]], 'PC', b[y * W + x[0]])
out = bytearray()
for y in range(H * 3):
    for p in range(3):
        for x in range(W * 3):
            i = y // 3 * W + x // 3
            out += pal[a[i]] if p == 0 else pal[b[i]] if p == 1 else (b'\xff\0\0' if a[i] != b[i] else b'\0\0\0')
open(sys.argv[3], 'wb').write(b'P6 %d %d 255\n' % (W * 9, H * 3) + out)
