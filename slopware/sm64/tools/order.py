"""order.py READELF OPT.O LINK.LD OUT: the functions' order in the ROM. None may cross the end of a bank, so that a careless order
leaves tens of KB empty. The largest first, each into the bank with the least room that still takes it; sa1/link.ld includes OUT"""
import re, subprocess, sys
readelf, obj, script, out = sys.argv[1:5]
at, length = re.search(r'\brom \(rx\) : ORIGIN = 0x(\w+), LENGTH = 0x(\w+)', open(script).read()).groups()
at, end = int(at, 16), int(at, 16) + int(length, 16)
at += 0x800                         # the tables of what is cleared and copied at the start come before
f = []
for l in subprocess.run([readelf, '--elf-output-style=GNU', '-S', '-W', obj], capture_output=True, text=True, check=True).stdout.splitlines():
    m = re.match(r'\s*\[\s*\d+\]\s+(\.text\.\S+)\s+PROGBITS\s+\w+\s+\w+\s+(\w+)', l)
    if m and int(m[2], 16):
        f.append((int(m[2], 16), m[1]))
banks = []
while at < end:
    to = min(end, (at | 0xFFFF) + 1)
    banks.append([to - at - 32, []])
    at = to
banks[-1][0] -= 12500               # the compiler's own small functions, 11 KB, follow the last
for n, name in sorted(f, reverse=True):
    b = min((b for b in banks if b[0] >= n), key=lambda b: b[0], default=None)
    if b is None:
        sys.exit('order.py: %s, %d bytes, has no room; %d bytes of functions' % (name, n, sum(x for x, _ in f)))
    b[0] -= n
    b[1].append(name)
# the linker goes to the next bank only when a function does not fit: so no small one may stand where a bank has room for it too early
with open(out, 'w') as o:
    for b in banks:
        o.write(''.join('*(%s)\n' % x for x in b[1]) + '. = ALIGN(0x10000);\n' * (b is not banks[-1]))
print('order.py: %d functions, %d bytes; free at the banks\' ends: %s' % (len(f), sum(x for x, _ in f), ' '.join(str(b[0]) for b in banks)))
