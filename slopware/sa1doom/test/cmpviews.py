"""cmpviews.py log.txt demoN.views: every view a build with -DVIEW_SUM drew against those of the engine's
own C on a PC (hostviews.sh), one after another. The two do not start the demo at the same view: SaDoom
may have one more before the PC's first, or the first ones once more while nothing moves yet."""
import re, sys
a = re.findall(r'\bV([0-9a-f]{4})$', open(sys.argv[1], errors='replace').read(), re.M)
b = [l.strip()[1:] for l in open(sys.argv[2])]
best = None
for before in (0, 1):
    i, j, same, repeats, bad = before, 0, 0, 0, []
    while i < len(a) and j < len(b):
        if a[i] == b[j]:
            same += 1; i += 1; j += 1
        elif i < 10 and i > before and a[i] == a[i - 1]:
            repeats += 1; i += 1
        else:
            bad.append((i, j, a[i], b[j])); i += 1; j += 1
    if best is None or len(bad) < len(best[3]):
        best = before, same, repeats, bad
before, same, repeats, bad = best
print('%d views: %d as the C engine draws them, %d differ (%d before its first, %d repeated)' % (len(a), same, len(bad), before, repeats), bad[:4] or '')
