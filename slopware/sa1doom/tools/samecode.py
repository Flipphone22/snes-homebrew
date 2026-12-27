"""samecode.py a.dis b.dis: which instructions differ, function by function, addresses inside code aside"""
import re, sys, collections
def load(n):
    r, f = {}, None
    for l in open(n):
        m = re.match(r'([0-9a-f]+) <(.*)>:', l)
        if m:
            f = r.setdefault(m.group(2), []); continue
        m = re.match(r'\s*[0-9a-f]+:\s*(.*)', l)
        if m and f is not None:
            t = m.group(1).split(';')[0].strip()
            t = re.sub(r'\$[0-9a-f]+ <([^+>]*)(\+[^>]*)?>', r'<\1>', t)
            f.append(re.sub(r'\s+', ' ', t))
    return r
a, b = load(sys.argv[1]), load(sys.argv[2])
c = collections.Counter(); ex = {}
import difflib
for f in a:
    if f not in b: c['missing'] += 1; ex['missing'] = f; continue
    if a[f] != b[f]:
        for t, i, j, k, l in difflib.SequenceMatcher(None, a[f], b[f], False).get_opcodes():
            if t == 'equal': continue
            key = ' / '.join(re.sub(r'\$[0-9a-f]+', 'N', x) for x in a[f][i:j][:3]) + '  ->  ' + ' / '.join(re.sub(r'\$[0-9a-f]+', 'N', x) for x in b[f][k:l][:3])
            key = re.sub('<[^>]*>', '<>', key); c[key] += 1; ex.setdefault(key, (f, a[f][i:j][:3], b[f][k:l][:3]))
for k, n in c.most_common(25): print(n, k, '   e.g.', ex[k])
