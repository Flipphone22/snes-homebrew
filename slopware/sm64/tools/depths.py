#!/usr/bin/env python3
"""depths.py BEFORE OUT.h GOAL MEASURED...: how far each area's textures reach (twice the units, 4000 at most), so that a picture costs at most GOAL %% more than
in BEFORE (test/play.sh's output). MEASURED: DEPTH=FILE, the same with that distance everywhere, a later one goes before an earlier one. Areas may be named: OVER=AREA:DEPTH, GOAL=AREA:PERCENT"""
import re
import sys


def read(p):
    r, l = {}, None
    for s in open(p):
        if s.startswith('== level'):
            l = int(s.split()[2])
        m = re.match(r'both .*mean +(\d+)', s)
        if m:
            r[l] = int(m.group(1))
    return r


before, out, goal = read(sys.argv[1]), sys.argv[2], float(sys.argv[3])
cost, fixed, own = {l: {} for l in before}, {}, {}
for a in sys.argv[4:]:
    d, f = a.split('=')
    if d == 'OVER':
        l, v = f.split(':')
        fixed[int(l)] = int(v)
        continue
    if d == 'GOAL':         # an area's own
        l, v = f.split(':')
        own[int(l)] = float(v)
        continue
    for l, c in read(f).items():
        cost[l][int(d)] = (c / before[l] - 1) * 100
r = []
for l in sorted(before):
    p = sorted(cost[l].items())
    best, goal = 0, own.get(l, float(sys.argv[3]))
    for (d, a), (e, b) in zip(p, p[1:]):
        if a <= goal:
            best = e if b <= goal else d + (e - d) * (goal - a) / (b - a)
        if b > goal:
            break
    r.append(fixed.get(l, min(4000, int(best) // 50 * 50)))
open(out, 'w').write('/* tools/depths.py: twice the distance in units to which an area has textures */\n#define DEPTHS { %s }\n' % ', '.join(map(str, r)))
print({l: d // 2 for l, d in enumerate(r) if d < 4000})
