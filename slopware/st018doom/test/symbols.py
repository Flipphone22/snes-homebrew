"""symbols.py NM_OUTPUT FOLDER: ARM cycles a frame by function, from st018run's cycles.txt."""
import bisect, collections, sys
syms = []
for l in open(sys.argv[1]):
    a, t, n = l.split()[:3]
    if t in 'tT' and not n.startswith('$'):
        syms.append((int(a, 16), n))
syms.sort()
starts = [s[0] for s in syms]
f = open(sys.argv[2] + '/cycles.txt')
frames = int(f.readline())
cyc, calls = collections.Counter(), {}
for l in f:
    a, c, x = l.split()
    a = int(a, 16)
    i = bisect.bisect_right(starts, a) - 1
    cyc[syms[i][1]] += int(c)
    if a == starts[i]:
        calls[syms[i][1]] = int(x)
total = sum(cyc.values())
for n, c in cyc.most_common(26):
    print('%-28s %7.1f kcyc %5.1f%% %8.1f calls' % (n, c / frames / 1000, 100 * c / total, calls.get(n, 0) / frames))
import os
if os.path.exists(sys.argv[2] + '/callers.txt'):
    who = []
    for l in open(sys.argv[2] + '/callers.txt'):
        a, c, n = l.split()
        a = int(a, 16)
        i = bisect.bisect_right(starts, a) - 1
        who.append((float(c), '%s+%x' % (syms[i][1], a - starts[i]), float(n)))
    for c, n, size in sorted(who, reverse=True)[:26]:
        print('  from %-32s %7.1f a frame, %4.1f B' % (n, c, size))
