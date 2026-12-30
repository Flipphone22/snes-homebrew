#!/usr/bin/env python3
"""compact.py DIR LEVEL...: drops the corners that no polygon in any list has; the renderer has room for 704"""
import struct
import sys
for l in sys.argv[2:]:
    p = sys.argv[1] + '/' + l
    verts, polys, pvs = (open(p + e, 'rb').read() for e in ('.verts', '.polys', '.pvs'))
    boxes = open(p + '.water', 'rb').read()
    levels = {b[5] for b in struct.iter_unpack('<6h', boxes[2:2 + 12 * boxes[0]]) if b[0] < 50}
    seen = {w & 1023 for w, in struct.iter_unpack('<H', pvs) if w != 0xFFFF}
    recs = [list(struct.unpack('<2B3h8Hh3H', polys[i:i + 32])) for i in range(0, len(polys), 32)]
    corners = sorted({v for i, r in enumerate(recs) if i in seen for v in r[5:5 + (r[0] & 15)]})
    new = {v: 8 * i for i, v in enumerate(corners)}
    water, old = 0, verts
    for i, r in enumerate(recs):
        n = r[0] & 15
        r[0] &= ~64
        if r[0] & 128 and r[3] == 16384 and not r[16] and struct.unpack_from('<h', old, r[5] + 2)[0] in levels:
            r[0] |= 64                  # level, at the height of a box of water: Mario is seen through it
            water += 1
        r[5:5 + n] = [new[v] if i in seen else 0 for v in r[5:5 + n]]
        assert not i in seen or r[14] in new
        r[14] = new.get(r[14], 0) if i in seen else 0
    open(p + '.polys', 'wb').write(b''.join(struct.pack('<2B3h8Hh3H', *r) for r in recs))
    if len(corners) * 8 < len(verts):
        open(p + '.verts', 'wb').write(b''.join(verts[v:v + 8] for v in corners))
    print('%-16s %d corners of %d, %d polygons of %d in lists, %d are water' % (l, len(corners), len(verts) // 8, len(seen), len(recs), water))
    if len(corners) > 704 or len(recs) > 1024:
        sys.exit(l + ': too many for the renderer')
