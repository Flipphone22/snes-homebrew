#!/usr/bin/env python3
"""checksaved.py disassembly: functions that change a callee-saved register ($56-$5F) without saving it
first, or whose last instructions before a return do not put it back"""
import re
import sys
name, body, bad = None, [], 0


def check():
    global bad
    w = {r: [i for i, (o, a) in enumerate(body) if o in ('sta', 'stx', 'sty', 'stz', 'inc', 'dec', 'asl', 'lsr', 'rol', 'ror') and a in ('$%x' % r, '$%x' % (r + 1))]
         for r in range(0x56, 0x60, 2)}
    for r, l in w.items():
        if not l:
            continue
        reads = [i for i, (o, a) in enumerate(body) if a == '$%x' % r and o in ('lda', 'ldx', 'ldy', 'pei')]
        if not reads or reads[0] > l[0]:
            print('%s: $%x written before it is saved' % (name, r)); bad += 1
        for i, (o, a) in enumerate(body):
            if o == 'rtl' and not any(j in l for j in range(i - 40, i)):
                print('%s: $%x maybe not restored' % (name, r)); bad += 1
                break


for line in open(sys.argv[1]):
    m = re.match(r'[0-9a-f]+ <(.*)>:', line)
    if m:
        if name: check()
        name, body = m.group(1), []
        continue
    m = re.match(r'\s+[0-9a-f]+:\s+(?:[0-9a-f]{2} )+\s*(\w+)\s*(\S*)', line)
    if m:
        body.append((m.group(1), m.group(2)))
check()
