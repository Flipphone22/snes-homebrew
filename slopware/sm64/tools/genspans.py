#!/usr/bin/env python3
"""genspans.py OUT.S: the code that fills a polygon's lines, one piece for each line of the picture.

A line's pixels are pushed: the stack pointer is the right end in the window at $6000, Y the colour twice,
the data bank the colour once. D is the page with the edges (render.S): L(r) holds the pixel left of the
line, R(r) the last one. The line after the last has 254 as its length, which leads out."""
import sys
H = 92
L = lambda r: 0x5D - r
R = lambda r: 0x60 + r
BM = 0xC0
o = ['// From tools/genspans.py', '.globl span_entries, spans_done']
e = o.append


def page(r):
    return 0x60 + (r % 64 >> 1)


for r in range(H):
    e('.Lrow%d:' % r)
    if r == 64:
        e('  lda <%d\n  sta >0x002225' % BM)
    if r % 2 == 0:
        e('  lda #%d\n  xba' % page(r))
    e('.Lgo%d:' % r)
    e('  lda <%d' % R(r))
    if r % 2:
        e('  eor #128')
    e('  tcs\n  sec\n  sbc <%d' % L(r))
    if r % 2:
        e('  eor #128')
    e('  lsr\n  bcc 1f\n  phb\n1:\n  asl\n  tax')
    e('  jmp (mos16(.Ltab%d-%d), x)' % (r, page(r) << 8))
    e('  .rept 64\n  phy\n  .endr')
    e('.Lend%d:' % r)
e('.Lrow%d:\n  jmp spans_done' % H)
for r in range(H):          # lines that a polygon begins with and the one before did not prepare
    if r % 2 or r > 64:
        e('.Lin%d:' % r)
        if r > 64:
            e('  lda <%d\n  sta >0x002225' % BM)
        e('  lda #%d\n  xba\n  jmp .Lgo%d' % (page(r), r))
    else:
        e('.set .Lin%d, .Lrow%d' % (r, r))
for r in range(H):          # a whole line; or inside out, from beyond the right edge to beyond the left one: nothing
    e('.Lfull%d:\n  lda <%d\n  inc\n  beq 1f\n  jmp mos16(.Lend%d)\n1:\n  jmp mos16(.Lend%d-64)' % (r, L(r), r, r))
for r in range(H):
    e('.Ltab%d:' % r)
    for w in range(128):
        e('  .short mos16(%s)' % ('spans_done' if w == 127 else '.Lfull%d' % r if w == 64 else '.Lend%d-%d' % (r, w) if w <= 64 else '.Lend%d' % r))
e('span_entries:')
for r in range(H):
    e('  .short mos16(.Lin%d)' % r)

o.append('')
open(sys.argv[1], 'w', newline='\n').write('\n'.join(o))
