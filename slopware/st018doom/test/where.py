"""Which lumps the fetches of test/profile.lua read: calls a frame."""
import collections, struct, sys
d = open('build/gen/femto_ids.wad', 'rb').read()
n, _, o = struct.unpack_from('<hhi', d, 4)
L = [(o, 'DIRECTORY')]
for i in range(n):
    p, s, nm = struct.unpack_from('<ii8s', d, o + 16 * i)
    L.append((p, nm.rstrip(b'\0').decode()))
L.sort()
c = collections.Counter()
for l in open('build/shots/%s/fetches.txt' % sys.argv[1]):
    a, k = l.split()
    c[[x for x in L if x[0] <= int(a) + 128][-1][1]] += float(k)
print(' '.join('%s:%.0f' % x for x in c.most_common(18)))
