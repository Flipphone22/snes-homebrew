"""checknear.py nm-output file.S...: every symbol the assembly reaches with a 16-bit address (near(x), mos16(x)
or mos_ptr32_lo16(x) as an operand) has to be in RAM. The linker puts what never changes into ROM, and a short
address then reads whatever is at that place in bank $40. Jump tables are read from the program bank: not looked at."""
import re, sys
at = {}
for l in open(sys.argv[1]):
    p = l.split()
    if len(p) == 3:
        at[p[2]] = int(p[0], 16)
bad = seen = 0
for f in sys.argv[2:]:
    t = open(f, errors='replace').read()
    t = re.sub(r'//[^\n]*', '', t)
    names = dict(re.findall(r'^#define\s+(\w+)\s+([^\n]+)', t, re.M))
    text = t + '\n'.join(names.values())
    for i, l in enumerate(text.split('\n'), 1):
        for s in re.findall(r'(?<!#)\b(?:near|mos16|mos_ptr32_lo16)\(\s*([A-Za-z_]\w*)', l):
            if s not in at or 'jmp (' in l or re.search(r'#mos\w*\(\s*' + s, l):
                continue
            seen += 1
            if at[s] >> 16 not in (0x00, 0x40):
                bad += 1
                print('%s:%d: %s is at %06X, not in RAM' % (f, i, s, at[s]))
print('checknear: %d short addresses, %d wrong' % (seen, bad))
sys.exit(bad > 0)
