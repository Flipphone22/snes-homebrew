#!/usr/bin/env python3
"""exits.py GBA OUT.h: where Mario comes out of each area with a star (the decomp's warp node 0xF0) and when he dies (0xF1): area, how (game/game.c), x, y, z, yaw; area -1: nowhere"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import placed
HOW = dict(bhvPaintingStarCollectWarp=5, bhvAirborneStarCollectWarp=6, bhvLaunchStarCollectWarp=4, bhvPaintingDeathWarp=7, bhvAirborneDeathWarp=8, bhvLaunchDeathWarp=9, bhvDeathWarp=10)
d = placed.Decomp(sys.argv[1])
all_ = {a: d.area(a) for a in placed.AREAS}


def name(level, area):
    n = 'castle_inside' if level == 'LEVEL_CASTLE' else level[6:].lower()
    n += str(area) if area > 1 else ''
    return placed.AREAS.index(n) if n in placed.AREAS else None


out, notes = [], []
for a in placed.AREAS:
    objs, warps = all_[a]
    for node in (0xF0, 0xF1):
        w = next((v for k, v in warps.items() if k == node or k == hex(node)), None)
        i = w and name(w[1], w[2])
        r = (-1, 0, 0, 0, 0, 0)
        if i is not None and w:
            q = [o for o in all_[placed.AREAS[i]][0] if o['bhv'] in HOW and isinstance(o['param'], int) and o['param'] >> 16 & 255 == w[3]]
            if len(q) == 1:
                o = q[0]
                r = (i, HOW[o['bhv']], o['x'], o['y'], o['z'], o['yaw'] & 65535)
            else:
                notes.append('%s %x: %d places for %s' % (a, node, len(q), w))
        elif w:
            notes.append('%s %x: %s is not in the game' % (a, node, w))
        out.append('{ %d, %d, %d, %d, %d, %d }' % r)
open(sys.argv[2], 'w', newline='\n').write('// From tools/exits.py: for each area, with a star and dead\n#define EXITS { \\\n    ' + ', \\\n    '.join(out[i] + ', ' + out[i + 1] for i in range(0, len(out), 2)) + ' }\n')
print('\n'.join(notes))
for i, a in enumerate(placed.AREAS):
    print(i, a, out[2 * i], out[2 * i + 1])
