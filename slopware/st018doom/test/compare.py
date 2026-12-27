#!/usr/bin/env python3
"""compare.py HOST_TRACE ST018_TRACE: the demo on the ST018 against the reference, tic by tic."""
import sys

lines = open(sys.argv[1]).read().split('\n')
host = {}
for t, r in zip(lines[::2], lines[1::2]):
    v = t.split()[1:] + r.split()[1:]
    host[int(v[0])] = [int(x) & 0xFFFFFFFF for x in v]
got = [[int(x) for x in l.split()] for l in open(sys.argv[2]) if l.count(' ') == 9]
bad = stack = n = 0
for g in got:
    stack = max(stack, g[9])
    want = host.get(g[0])
    n += 1
    if want != [x & 0xFFFFFFFF for x in g[:9]]:
        bad += 1
        if bad == 1:
            print('first difference:\n  ST018 %s\n  host  %s' % (g[:9], want))
print('%d of %d tics traced, %d differ; %d B of stack used' % (n, len(host), bad, stack))
sys.exit(bad > 0 or not n)
