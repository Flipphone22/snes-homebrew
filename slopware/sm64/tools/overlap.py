"""overlap.py < DUMP: from -print-after=machine-cp and mos-copy-opt: the functions in which the compiler's
mos-copy-opt goes wrong. It takes the source of a copy for the copy, also when that copy has overwritten
part of its source: rc22:25 = rc24:27. Prints them; status 1 if there are any."""
import re
import sys


def regs(r):
    m = re.match(r'\$(rs|rd|rc|r[ls]*)(\d+)$', r)
    if not m: return set()
    n, k = {'rc': (1, 1), 'rs': (2, 2), 'rd': (4, 2)}.get(m.group(1), (1, 1))
    return set(range(int(m.group(2)) * k, int(m.group(2)) * k + n))


copies = {}
which = name = None
bad = {}
seen = 0
for l in sys.stdin:
    if 'rror' in l[:200] and 'error' in l: print(l.rstrip()[:300])
    if 'IR Dump After' in l:
        which = 'after' if '(mos-copy-opt)' in l else 'before'
        continue
    m = re.match(r'# Machine code for function (\S+?):', l)
    if m:
        name = m.group(1)
        seen += which == 'after'
        copies[which, name] = []
        continue
    m = re.search(r'(\$r[sd]\d+) = (?:lr-split )?COPY (?:killed )?(?:renamable )?(\$r[sd]\d+)', l)
    if m and name:
        copies[which, name].append(m.groups())
for (w, n), c in copies.items():
    if w == 'before':
        over = [(a, b) for a, b in c if a != b and regs(a) & regs(b)]
        after = copies.get(('after', n), [])
        for a, b in over: # a copy from b that was none before
            new = [x for x in set(after) if x[1] == b and after.count(x) > c.count(x)]
            if new: bad.setdefault(n, []).append((a, b, new))
over = sum(1 for (w, n), c in copies.items() if w == 'before' for a, b in c if a != b and regs(a) & regs(b))
print('%d functions, %d overlapping copies' % (seen, over))
for n, b in bad.items(): print(n, b)
sys.exit(bool(bad))
