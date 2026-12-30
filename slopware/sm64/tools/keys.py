#!/usr/bin/env python3
"""keys.py SCRIPT.keys FRAMES OUT LEVEL: the level, the pad's word for each frame, FFFF at the end.
In the script: FIRST LAST BUTTONS, or FRAME @ X Y Z YAW: Mario is put there (FFFE and four words)"""
import struct
import sys
order = 'RLXA><v^S.YB'
n = int(sys.argv[2])
k = [0] * n                    # a button is one letter of order
put = {}
for l in open(sys.argv[1], encoding='utf-8'):
    f = l.split()
    if len(f) >= 6 and f[1] == '@':
        put[int(f[0])] = [0xFFFE] + [int(x) & 65535 for x in f[2:6]]
    elif len(f) >= 3 and f[0].isdigit():
        for i in range(int(f[0]), min(int(f[1]) + 1, n)):
            for c in f[2]:
                k[i] |= 0x10 << order.index(c)
w = [int(sys.argv[4])] + [x for i in range(n) for x in put.get(i, []) + [k[i]]] + [0xFFFF]
open(sys.argv[3], 'wb').write(struct.pack('<%dH' % len(w), *w))
