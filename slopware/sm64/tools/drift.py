#!/usr/bin/env python3
"""drift.py REFERENCE FIXED: the scripts' logs, floats against 16.16: when the action first differs, and how far apart Mario is"""
import glob
import os
import struct
import sys
f32 = lambda h: struct.unpack('>f', bytes.fromhex(h))[0]
fix = lambda h: struct.unpack('>i', bytes.fromhex(h))[0] / 65536
alln = bad = 0
for p in sorted(glob.glob(sys.argv[1] + '/*.log')):
    rows = [[l.split() for l in open(q, errors='replace') if l[0].isdigit()] for q in (p, sys.argv[2] + '/' + os.path.basename(p))]
    first, far, at, dist = None, 0, 0, []
    for i, (a, b) in enumerate(zip(*rows)):
        d = max(abs(f32(a[k]) - fix(b[k])) for k in (4, 5, 6))
        dist.append(d)
        if first is None and a[1] != b[1]:
            first = i
        if d > far:
            far, at = d, i
    same = sum(a[1] == b[1] for a, b in zip(*rows))
    print('%-24s %5d frames, %5.1f%% in the same action, the first other one: %-5s median distance %.2f, largest %.0f (frame %d)' % (os.path.basename(p)[:-4], len(dist), 100 * same / len(dist), first, sorted(dist)[len(dist) // 2], far, at))
