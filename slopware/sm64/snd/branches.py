"""branches.py OBJ: snd/driver.s once more, with a name for every place, into OBJ: does every branch go where it should? The assembler does not say when one is too far"""
import os
import re
import subprocess
import sys
C = os.environ['TOOLS'] + '/'
lines = open('snd/driver.s').read().split('\n')
at = [(i, m.group(1)) for i, l in enumerate(lines) for m in [re.match(r'(\d+):', l)] if m]
BRANCH = r'\s*(b(?:ra|ne|eq|cc|cs|mi|pl|vc|vs)|cbne|dbnz|bb[sc]\S*)\s+(?:.*,)?\s*(\w+)\s*(?:;.*)?$'
want = []
for i, l in enumerate(lines):
    m = re.match(r'(\d+):', l)
    if m:
        lines[i] = 'L_%d:' % i + l[m.end():]
        continue
    m = re.match(r'(.*\b)(\d+)([fb])\s*(;.*)?$', l)
    if m and not l.startswith('.') and '.byte' not in l:
        there = [k for k, n in at if n == m.group(2) and (k > i if m.group(3) == 'f' else k < i)]
        lines[i] = m.group(1) + 'L_%d' % (there[0] if m.group(3) == 'f' else there[-1])
    m = re.match(BRANCH, lines[i])
    if m:
        want.append((i + 1, m.group(1), m.group(2)))
o = sys.argv[1]
open(o + '.s', 'w', newline='\n').write('\n'.join(lines))
subprocess.run([C + 'clang', '--target=mos', '-mcpu=mosspc700', '-c', '-o', o, o + '.s'], check=True)
sym = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.run([C + 'llvm-nm', o], capture_output=True, text=True).stdout.splitlines() if len(l.split()) == 3}
got, first = [], True
for l in subprocess.run([C + 'llvm-objdump', '-d', '--mcpu=mosspc700', o], capture_output=True, text=True).stdout.splitlines():
    if l.startswith('Disassembly'):
        first = '.far' not in l
    m = re.match(r'\s*([0-9a-f]+): [0-9a-f ]+\t\s*(b\w+|cbne|dbnz)\s.*\$([0-9a-f]+) <', l)
    if m and not (first and int(m.group(1), 16) >= sym['listen']):       # tables
        got.append((m.group(2), int(m.group(3), 16)))
bad = [(w, hex(g[1]), hex(sym[w[2]])) for w, g in zip(want, got) if g[0] != w[1] or g[1] != sym[w[2]]]
print(len(want), 'branches,', len(bad), 'wrong', bad[:5])
sys.exit(len(got) != len(want) or bool(bad))
