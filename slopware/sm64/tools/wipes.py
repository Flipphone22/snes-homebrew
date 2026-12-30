#!/usr/bin/env python3
"""wipes.py GBA ROM OUT.bin: the four holes through which the picture goes and comes between two areas (star, circle, Mario, Bowser), from the original's textures: 64
rows each of 4 signed bytes, 128 is the hole's radius: where it begins and ends, and where the notch in it does (the SNES has two windows; none: 0, 0)"""
import re
import sys

import numpy as np
gba, romfile, out = sys.argv[1:4]
sys.path.insert(0, gba + '/tools')
import import_rom as I  # noqa: E402
root = gba + '/sm64'
rom, _ = I.normalize_rom(open(romfile, 'rb').read())
A = I.Assets(rom, I.identify(rom, root)[0], root)
src = open(root + '/bin/segment2.c').read()
data = bytearray()
for name, half in (('star_half', 1), ('circle_half', 1), ('mario', 0), ('bowser_half', 1)):
    m = re.search(r'Texture texture_transition_' + name + r'\[\]\s*=\s*\{\s*#include "([^"]*)\.inc\.c"', src)
    w, h, px = A.texture(m.group(1) + '.png')
    a = np.array(px, float).reshape(h, w, 4)[..., 3] / 255
    if half:
        a = np.concatenate([a[:, ::-1], a], 1)
    assert a.shape == (64, 64), a.shape
    if '-show' in sys.argv:
        print(name)
        for r in a[::2]:
            print(''.join('#' if v > .5 else '.' for v in r))
    for r in a:
        hole = r < .5
        e = [x for x in range(65) if (x and hole[x - 1]) != (x < 64 and hole[x])]    # where it changes
        assert len(e) % 2 == 0
        if not e:
            v = [0, 0, 0, 0]
        else:
            gaps = sorted(((e[i + 1] - e[i], e[i], e[i + 1]) for i in range(1, len(e) - 1, 2)), reverse=True)
            if len(gaps) > 1 and '-show' in sys.argv:
                print('more than one gap', gaps)
            v = [e[0], e[-1]] + (list(gaps[0][1:]) if gaps else [32, 32])
            v = [max(-128, min(127, (x - 32) * 4)) for x in v]
        data += bytes(x & 255 for x in v)
open(out, 'wb').write(data)
