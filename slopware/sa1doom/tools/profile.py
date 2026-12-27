#!/usr/bin/env python3
"""profile.py cycles.txt nm.txt [n] [function]: SA-1 cycles by function, or by address in one"""
import bisect
import sys

f = open(sys.argv[1])
views = int(f.readline())
syms = {}
for l in open(sys.argv[2]):
    p = l.split()
    if len(p) >= 3 and p[-2] in 'tT':
        syms[int(p[0], 16)] = p[-1]
at = sorted(syms)
total, by, calls, inside = 0, {}, {}, []
only = sys.argv[4] if len(sys.argv) > 4 else None
for l in f:
    pc, c, n = l.split()
    pc, c, n = int(pc, 16), int(c), int(n)
    i = bisect.bisect_right(at, pc) - 1
    name = syms[at[i]] if i >= 0 else '?'
    by[name] = by.get(name, 0) + c
    if pc == at[i]:
        calls[name] = n
    total += c
    if name == only:
        inside.append((pc, c, n))
print('%d views, %d cycles each' % (views, total // views))
if only:
    for pc, c, n in inside:
        print('%06x %9.1f %8.1f' % (pc, c / views, n / views))
else:
    for name, c in sorted(by.items(), key=lambda x: -x[1])[:int(sys.argv[3]) if len(sys.argv) > 3 else 40]:
        print('%5.1f%% %9d %7.1f calls %s' % (100 * c / total, c // views, calls.get(name, 0) / views, name))
