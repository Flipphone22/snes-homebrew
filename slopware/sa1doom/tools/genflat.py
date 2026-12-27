#!/usr/bin/env python3
"""genflat.py femto.wad out.S|out.h: for each texture the palette's color nearest to the mean of its texels (wall.S: walls far away)"""
import struct
import sys

wad = open(sys.argv[1], 'rb').read()
count, directory = struct.unpack_from('<2I', wad, 4)
lumps = {}
for i in range(count):
    at, size, name = struct.unpack_from('<2I8s', wad, directory + 16 * i)
    lumps.setdefault(name.rstrip(b'\0'), wad[at:at + size])
pal = [tuple(lumps[b'PLAYPAL'][3 * i:3 * i + 3]) for i in range(256)]
cols = lumps[b'TEXCOLS']
first = struct.unpack_from('<I', cols, 8)[0]
out = []
for t in range((first - 8) // 8):
    offset, mask, shift = struct.unpack_from('<I2H', cols, 8 + 8 * t)
    texels = cols[offset:offset + 128 * ((mask >> shift) + 1)]
    mean = [sum(pal[p][c] for p in texels) / max(1, len(texels)) for c in range(3)]
    out.append(min(range(256), key=lambda p: sum((a - b) ** 2 for a, b in zip(pal[p], mean))))
if sys.argv[2].endswith('.h'):
    text = 'static const unsigned char texflat[] = {%s};\n' % ', '.join(map(str, out))
else:
    text = '.section .rodata.sa1_texflat,"a",@progbits\n.globl texflat\ntexflat:\n' + ''.join('  .short %d\n' % p for p in out)
open(sys.argv[2], 'w').write(text)
if __debug__:
    print('%d textures: %s' % (len(out), out))
