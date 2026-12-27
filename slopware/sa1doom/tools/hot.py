#!/usr/bin/env python3
"""hot.py cycles.txt sadoom.dis function [n]: the function's n busiest instructions, in order"""
import re, sys
f, n = sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 60
code, on = [], False
for l in open(sys.argv[2], errors='replace'):
    if l.endswith('>:\n'):
        on = '<%s>:' % f in l
    elif on:
        m = re.match(r'\s*([0-9a-f]+):\s+(.*)', l)
        if m: code.append((int(m[1], 16), re.sub(r'\s+', ' ', m[2]).split(' ;')[0]))
cyc = {}
for l in open(sys.argv[1]):
    p = l.split()
    try: cyc[int(p[0], 16)] = (int(p[1]), int(p[2]))
    except (ValueError, IndexError): pass
top = set(sorted((a for a, _ in code), key=lambda a: -cyc.get(a, (0, 0))[0])[:n])
last = None
for i, (a, t) in enumerate(code):
    if a in top:
        if last is not None and last != i - 1: print('   ...')
        print('%06x %10d %8d  %s' % (a, *cyc[a], t)); last = i
