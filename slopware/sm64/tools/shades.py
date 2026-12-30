#!/usr/bin/env python3
"""shades.py DATA LEVELS.txt: DATA/shades.bin: for each level 256 bytes: which of its colours is the nearest to each one behind the original's black boxes (150 of
255 black): game/talk.inc. A picture's points are colours 1 to 239; the others stay"""
import struct
import sys

import numpy as np
d, levels = sys.argv[1:3]
out = bytearray()
for l in open(levels).read().split('\n'):
    if not l.strip() or l.startswith('#'):
        continue
    w = np.array(struct.unpack('<256H', open('%s/%s.pal' % (d, l.split()[0]), 'rb').read()[:512]))
    c = np.stack([w & 31, w >> 5 & 31, w >> 10 & 31], 1).astype(float)
    want = c * 105 / 255
    near = (((want[:, None] - c[None, 1:240]) ** 2) * [.9, 1.4, .7]).sum(2).argmin(1) + 1
    near[240:] = range(240, 256)
    out += bytes(near.astype(np.uint8))
assert len(out) == 45 * 256, len(out)
# then which levels have signs, whose boxes are white (150 of 255, too): 255 or the number of its table; the nearest to white and to black; these tables
which, ends, white = bytearray(), bytearray(), bytearray()
for l in open(levels).read().split('\n'):
    if not l.strip() or l.startswith('#'):
        continue
    n = l.split()[0]
    w = np.array(struct.unpack('<256H', open('%s/%s.pal' % (d, n), 'rb').read()[:512]))
    c = np.stack([w & 31, w >> 5 & 31, w >> 10 & 31], 1).astype(float)
    nearest = lambda want: ((((want[:, None] - c[None, 1:240]) ** 2) * [.9, 1.4, .7]).sum(2).argmin(1) + 1)  # noqa: E731
    ends += bytes(nearest(np.array([[31., 31, 31], [0, 0, 0]])).astype(np.uint8))
    o = open('%s/%s.objs' % (d, n), 'rb').read()
    rows, at = struct.unpack_from('<H', o, 0)[0], struct.unpack_from('<H', o, 14)[0]
    if not any(o[at + 16 * i] == 20 and o[at + 16 * i + 1] != 30 for i in range(rows)):     # SIGNPOST, not a Bob-omb Buddy
        which.append(255)
        continue
    which.append(len(white) // 256)
    near = nearest(c * 105 / 255 + 31 * 150 / 255)
    near[240:] = range(240, 256)
    white += bytes(near.astype(np.uint8))
print('%d levels with signs' % (len(white) // 256))
out += which + ends + white
open(d + '/shades.bin', 'wb').write(out)
