#!/usr/bin/env python3
"""playlog.py DIR PC_LOG [PICTURES]: a scripted run's pictures against the PC's, and their cost"""
import struct
import sys
d = sys.argv[1]
marks = [l.split() for l in open(d + '/times.txt')]
rows = [l.split() for l in open(d + '/trace.txt') if l.strip()]
want = int(sys.argv[3]) if len(sys.argv) > 3 else 0
rows = rows[:want or None]
mine = []
for r in rows:
    w = [int(x) & 0xFFFFFFFF for x in r]
    h = [v for x in w for v in (x & 0xFFFF, x >> 16)]
    mine.append(['%04x' % x for x in h[:2]] + [str(x - 65536 * (x >> 15)) for x in h[2:5]] + ['%04x' % x for x in h[5:7]] + ['%04x' % x for x in h[8:20]])
pc = [l.split() for l in open(sys.argv[2]) if not l.startswith(('foe', 'clock'))]
frames, cur = [], None
for m in marks:
    if m[0] == 'V':
        cur = [int(m[1])]
    elif m[0] == 'T' and cur:
        cur.append(int(m[1]))
        if len(cur) == 4:
            frames.append(cur)
            cur = None

if frames:
    for name, a, b in (('game', 0, 1), ('picture', 1, 2), ('both', 0, 2)):
        c = sorted((f[b] - f[a]) // 2 for f in frames)
        print('%-8s SA-1 cycles: mean %7d  median %7d  95%% %7d  max %7d' % (name, sum(c) / len(c), c[len(c) // 2], c[int(len(c) * .95)], c[-1]))
bad = [i for i, m in enumerate(mine) if i >= len(pc) or m != pc[i]]
if len(mine) < want:
    print('SHORT: only %d of %d pictures were made, %d of them different' % (len(mine), want, len(bad)))
elif not mine or bad:
    print('%d of %d pictures DIFFERENT, from picture %s on' % (len(bad), len(mine), bad[:1]))
    for i in bad[:2]:
        print(' SA-1', *mine[i], '\n   PC', *(pc[i] if i < len(pc) else ['-']))
else:
    print('all %d pictures the same as on the PC' % len(mine))
