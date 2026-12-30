#!/usr/bin/env python3
"""make_levels.py GBA OUTDIR LEVEL...: from the decomp's scripts, for every level where Mario starts and what ground it has:
OUTDIR/levels_pc.c with the collision (for tools/dump_levels.c), OUTDIR/levels.c without it (game/levels.c).
Second areas start at the first warp in them that leads there, or on a large floor near the middle."""
import os
import re
import sys
gba, out = sys.argv[1:3]
root = gba + '/sm64/levels/'
def split(name):
    return (name[:-1], int(name[-1])) if name[-1] in '234' and os.path.isdir(root + name[:-1]) else (name, 1)
START = {'wdw2': (-682, -2459, 2901, 180)}   # where the large floor puts the camera into a wall
inc, pc, sa, rooms = '', '', '', ''
for i, name in enumerate(sys.argv[3:]):
    lev, area = split(name)
    s = re.sub(r'/\*.*?\*/', '', open(root + lev + '/script.c').read(), flags=re.S)
    path = 'levels/%s/areas/%d/collision.inc.c' % (lev, area)
    c = open(gba + '/sm64/' + path).read()
    col = re.search(r'Collision (\w+)\[\]', c).group(1)
    blocks = re.findall(r'AREA\(\s*(\d+),(.*?)END_AREA', s, re.S)
    b = [t for a, t in blocks if int(a) == area][0]
    ground = re.search(r'TERRAIN_TYPE\(\s*(\w+)', b).group(1)
    m = re.search(r'MARIO_POS\(\s*(\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)', s)
    w = re.search(r'OBJECT\(\s*\w+,\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*-?\d+,\s*(-?\d+),[^\n]*WARP_NODE_0A[^\n]*bhv\w*Warp', b)
    if m and int(m.group(1)) == area:
        yaw, x, y, z = (int(m.group(k)) for k in (2, 3, 4, 5))
    elif w:
        x, y, z, yaw = (int(v) for v in w.groups())
    else:
        print('%s: a floor as the start' % name)
        v = [tuple(int(k) for k in t) for t in re.findall(r'COL_VERTEX\(\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\)', re.sub(r'/\*.*?\*/', '', c))]
        f, kind = [], ''
        for init, *t in re.findall(r'COL_TRI_INIT\(\s*(\w+)|COL_TRI(?:_SPECIAL)?\(\s*(\d+),\s*(\d+),\s*(\d+)', c):
            kind = init or kind
            if init or 'DEATH' in kind or 'WARP' in kind:
                continue
            p = [v[int(k)] for k in t]
            e, g = ([p[k][j] - p[0][j] for j in range(3)] for k in (1, 2))
            n = [e[1] * g[2] - e[2] * g[1], e[2] * g[0] - e[0] * g[2], e[0] * g[1] - e[1] * g[0]]
            l = sum(q * q for q in n) ** .5
            if l and n[1] / l > .95:
                f.append((min(l, 1e6), [sum(q[j] for q in p) // 3 for j in range(3)]))
        x, y, z = max(f, key=lambda q: q[0] - .1 * (q[1][0] ** 2 + q[1][2] ** 2) ** .5)[1]
        y, yaw = y + 100, 0
    x, y, z, yaw = START.get(name, (x, y, z, yaw))
    yaw = (yaw + 180) % 360 - 180 if yaw > 180 else yaw
    inc += '#include "%s"\n' % path
    r = 'levels/%s/areas/%d/room.inc.c' % (lev, area)
    if os.path.exists(gba + '/sm64/' + r):
        inc += '#include "%s"\n' % r
        rooms += re.search(r'RoomData (\w+)\[\]', open(gba + '/sm64/' + r).read()).group(1) + ', '
    else:
        rooms += '0, '
    row = '    { "%s", %s, { %d, %d, %d }, %d, %s },\n'
    pc += row % (name, col, x, y, z, yaw, ground)
    sa += row % (name, '(const Collision *) %d' % i, x, y, z, yaw, ground)
head = '#include <PR/ultratypes.h>\n#include "sm64.h"\n#include "types.h"\n#include "surface_terrains.h"\n'
n = len(sys.argv) - 3
open(out + '/levels_pc.c', 'w').write(head + '#include "level_misc_macros.h"\n#include "macro_presets.h"\n#include "special_presets.h"\n#include "levels.h"\n' + inc + 'const struct HarnessLevel gHarnessLevels[] = {\n' + pc + '};\nconst s32 gNumHarnessLevels = %d;\nconst RoomData *const gRoomsOf[] = { %s };\n' % (n, rooms))
open(out + '/levels.c', 'w').write('// By tools/make_levels.py: the levels\' starts, from the decomp\'s scripts; their collision comes from tools/dump_levels.c\n' + head + '#include "levels.h"\nconst struct HarnessLevel gHarnessLevels[] = {\n' + sa + '};\nconst s32 gNumHarnessLevels = %d;\n' % n)
