#!/usr/bin/env python3
"""objcost.py times.txt [FROM]: SA-1 cycles a picture inside the objects' marks (game/objects.h: V in, T out; one T too many ends a picture)"""
import sys
frm = int(sys.argv[2]) if len(sys.argv) > 2 else 250
got, depth, start, sum_, draw, drawn = [], 0, 0, 0, 0, 0
for l in open(sys.argv[1]):
    p = l.split()
    if p[0] == 'V':
        if depth == 0: start = int(p[1])
        depth += 1
    elif p[0] == 'T':
        if depth == 0:
            if int(p[2]) >= frm: got.append((sum_ // 2, drawn // 2, int(p[2])))
            sum_ = draw = drawn = 0
        else:
            depth -= 1
            if depth == 0:
                t = int(p[1]) - start
                if t < 80: draw = 1            # nothing between them: the drawing begins
                sum_ += t
                if draw: drawn += t
got = got[1:]
c = sorted(x[0] for x in got)
n = max(1, len(c) // 20)
print('%d pictures: average %d, worst 5%% average %d, 95%% below %d, most %d; drawing %d of the average, the most at vblank %d with %d' % (len(c), sum(c) / len(c), sum(c[-n:]) / n, c[-n - 1], c[-1], sum(x[1] for x in got) / len(got), max(got)[2], max(got)[1]))
