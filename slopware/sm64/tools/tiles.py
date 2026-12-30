#!/usr/bin/env python3
"""tiles.py DIR LEVEL...: LEVEL.tiles from .texels and .pal: for each texture (up to 64) 4 x 16 of its texels, from where
their mean is nearest to the whole texture's. Surfaces further away are filled with that, as it is, on the screen.
A line is there twice (8 bytes), so that two words can be read from any of its four beginnings."""
import struct
import sys
SHIFT = [0, 2, 1, 3, 1, 3, 0, 2, 3, 1, 2, 0, 2, 0, 3, 1]     # so that no columns are seen
for l in sys.argv[2:]:
    p = sys.argv[1] + '/' + l
    t = open(p + '.texels', 'rb').read()
    pal = struct.unpack('<256H', open(p + '.pal', 'rb').read()[:512])
    rgb = [(c & 31, c >> 5 & 31, c >> 10 & 31) for c in pal]
    out = bytearray()
    n = max(i for i in range(64) if any(t[y << 12 | x << 4 | i >> 3 << 8 | (i & 7) << 1] for x in range(16) for y in range(16))) + 1
    for i in range(n):
        px = [[t[y << 12 | x << 4 | i >> 3 << 8 | (i & 7) << 1] for x in range(16)] for y in range(16)]
        mean = [sum(rgb[c][k] for row in px for c in row) for k in range(3)]
        best = None
        for by in range(16):
            for bx in range(16):
                tile = [[px[(by + y) & 15][(bx + SHIFT[y] + 4 * x) & 15] for x in range(4)] for y in range(16)]
                e = sum((4 * sum(rgb[c][k] for row in tile for c in row) - mean[k]) ** 2 for k in range(3))
                if best is None or e < best[0]:
                    best = (e, tile)
        for row in best[1]:
            out += bytes(row + row)
    open(p + '.tiles', 'wb').write(out)
