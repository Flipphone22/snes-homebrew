"""recsim.py fetches.bin [last]: hit rates of a cache of whole records, by the fetches' length."""
import sys, collections
d = open(sys.argv[1], 'rb').read()[-4 * int(sys.argv[2] if len(sys.argv) > 2 else 60000):]
F = [(d[i] | d[i + 1] << 8 | d[i + 2] << 16, d[i + 3]) for i in range(0, len(d) - 3, 4)]
total = sum(380 + 42 * l for _, l in F)
by = collections.defaultdict(list)
for o, l in F:
    by[l].append(o)
print('len  share of fetch time, then hit rate with 16 32 64 128 records (direct mapped), then LRU 64')
for l, os in sorted(by.items(), key=lambda t: -len(t[1]) * (380 + 42 * t[0]))[:12]:
    r = []
    for n in (16, 32, 64, 128):
        t = {}; h = 0
        for o in os:
            k = o // l % n
            h += t.get(k) == o; t[k] = o
        r.append('%.2f' % (h / len(os)))
    lru = collections.OrderedDict(); h = 0
    for o in os:
        if o in lru: h += 1; lru.move_to_end(o)
        else:
            lru[o] = 1
            if len(lru) > 64: lru.popitem(last=False)
    print('%3d  %.3f ' % (l, len(os) * (380 + 42 * l) / total), *r, ' %.2f' % (h / len(os)), len(set(os)))
