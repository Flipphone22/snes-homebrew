#!/usr/bin/env python3
"""costs.py BEFORE AFTER: two outputs of test/play.sh side by side, SA-1 cycles a picture, and how much more"""
import re, sys
def read(p):
    r, l = {}, None
    for s in open(p):
        if s.startswith('== level'): l = int(s.split()[2]); r[l] = {}
        m = re.match(r'(game|picture|both) .*mean +(\d+)', s)
        if m: r[l][m.group(1)] = int(m.group(2))
    return r
a, b = read(sys.argv[1]), read(sys.argv[2]); bad = 0; t = []
for l in sorted(b):
    if l in a:
        d = (b[l]['both'] / a[l]['both'] - 1) * 100; t.append(d); bad += d > 3
        print('%2d  game %6d %6d  picture %6d %6d  both %7d %7d  %+5.1f%%%s' % (l, a[l]['game'], b[l]['game'], a[l]['picture'], b[l]['picture'], a[l]['both'], b[l]['both'], d, '  <' if d > 3 else ''))
print('more than 3%% above: %d of %d; mean %+.1f%%' % (bad, len(t), sum(t) / len(t)))
