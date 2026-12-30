#!/usr/bin/env python3
"""sheet.py OUT.png PICTURES.ppm...: all in one, five in a row"""
import struct
import sys
import zlib
pics = []
for p in sys.argv[2:]:
    d = open(p, 'rb').read()
    head, _, rest = d.partition(b'255\n')
    w, h = map(int, head.split()[1:3])
    pics.append((w, h, rest))
w, h = pics[0][:2]
cols = min(5, len(pics))
rows = (len(pics) + cols - 1) // cols
out = bytearray()
for r in range(rows):
    for y in range(h + 2):
        out.append(0)
        for c in range(cols):
            i = r * cols + c
            out += (pics[i][2][y * w * 3:(y + 1) * w * 3] if i < len(pics) and y < h else bytes(w * 3)) + b'\0' * 6


def chunk(t, b):
    return struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))


open(sys.argv[1], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', cols * (w + 2), rows * (h + 2), 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(bytes(out))) + chunk(b'IEND', b''))
