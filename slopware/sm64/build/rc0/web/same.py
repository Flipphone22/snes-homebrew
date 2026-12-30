"""same.py A B files...: the same numbers and words?"""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from ours import ours
from concurrent.futures import ProcessPoolExecutor as P
T = re.compile(r'"(?:[^"\\]|\\.|\\\n)*"|[A-Za-z_]\w*|-?0[xX][0-9a-fA-F]+|-?\d+\.?\d*|[^\s]')
def norm(p):
    t = open(p, 'rb').read().decode('utf8', 'replace').replace('\r', ''); t = re.sub(r'(?m)^\s*#.*$', '', ours(t)) if p.endswith(('.c', '.h', '.in')) else t; t = re.sub(r'/\*.*?\*/|//[^\n]*', '', t, flags=re.S); o = []
    for x in T.findall(t):
        if re.fullmatch(r'-?0[xX][0-9a-fA-F]+|-?\d+', x): x = int(x, 0) if 'x' in x.lower() else int(x)
        if x != ',': o.append(x)
    return o
def one(n):
    a, b = norm(sys.argv[1] + '/' + n), norm(sys.argv[2] + '/' + n); 
    if a == b: return None
    # signs only: the same bits
    k = [(x, y) for x, y in zip(a, b) if x != y]; bits = len(a) == len(b) and all(isinstance(x, int) and isinstance(y, int) and any((x - y) % (1 << w) == 0 for w in (8, 16, 32)) for x, y in k)
    return n, bits, len(a), len(b), k[:3]
if __name__ == '__main__':
    names = [re.sub('.*/sm64sa1/gba/', '', l) for l in open(sys.argv[3]).read().split()]
    with P(8) as p: r = [x for x in p.map(one, names, chunksize=16) if x]
    print(len(names), 'files;', sum(x[1] for x in r), 'differ in signs only;', [x for x in r if not x[1]][:12]); print([x for x in r if x[1]][:3])
