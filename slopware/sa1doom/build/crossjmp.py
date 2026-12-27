# 16-bit jumps and calls between sections of the assembly files, which the linker may put into different banks
import re,glob
for f in glob.glob('sa1/*.S'):
    sec={}; cur='?'; use=[]; stack=[]
    for i,l in enumerate(open(f,encoding='latin1')):
        m=re.match(r'\s*\.section\s+([^,\s]+)',l) or re.match(r'FN (\w+)',l)
        if m: cur=m.group(1) if '.section' in l else '.text.'+m.group(1)
        m=re.match(r'(\.?L?\w+):',l)
        if m: sec.setdefault(m.group(1),cur)
        if l.startswith('FN '): sec.setdefault(l.split()[1],cur)
        m=re.match(r'\s*(jmp|jsr|brl|bra|b\w\w)\s+(\.?L?[A-Za-z_]\w+)\s*(//.*)?$',l)
        if m: use.append((i+1,m.group(1),m.group(2),cur))
    for i,o,t,c in use:
        if t in sec and sec[t]!=c: print(f,i,o,t,'in',sec[t],'from',c)
