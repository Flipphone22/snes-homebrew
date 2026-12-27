#!/usr/bin/env python3
"""arrays.py dir: rewrites the engine's accesses to its big arrays for the 65816, in place.

a[i] is worked out with 32 bits, sign and all; every array here is below 64 KB and no index is
negative, so AT(a, i) (sa1.h) uses 16. p - _g_sectors and p - _g_segs need no 32-bit division."""
import glob
import os
import re
import sys

ARRAYS = '''mobjinfo states _g_sectors _g_maplines _g_segs _g_mapsubsectors _g_mapsides _g_sides tlthings
tlslotthing tllist tlblockfirst loadrefs sleeprec weaponinfo textureheight _g_subsecsector _g_blocklinks
_g_blockmap _g_seclinefirst _g_seclines _g_secadjacentfirst _g_secadjacent _g_linebits _g_secbits
_g_secthings sprites blockers w_ammo w_maxammo w_arms w_keyboxes st_rects _g_thingPool st_bits st_over xtoviewangleTable viewangletoxTable
solidcol floorclip ceilingclip finesineTable finetangentTable'''.split()
INDEX = re.compile(r'(?<![\w.>])(%s)\[' % '|'.join(ARRAYS))
DIFF = re.compile(r'\s*-\s*(_g_sectors|_g_segs)\b(?!\s*\[)')


def close(s, i, a, b):
    """The place of what closes the bracket at i"""
    n = 0
    while True:
        n += (s[i] == a) - (s[i] == b)
        if n == 0:
            return i
        i += 1


def index(s):
    at = 0
    count = 0
    while True:
        m = INDEX.search(s, at)
        if not m:
            return s, count
        line = s[s.rfind('\n', 0, m.start()) + 1:m.start()]
        # a declaration: a type or * right before the name
        if re.match(r'\s*(static|extern|const)\b[^=(]*$', line) or re.search(r'\bextern\b', line) or re.match(r'\s*(static\s+|const\s+)*\w+\s*\*?\s*$', line) and not re.match(r'\s*(return|else|case)\s*$', line) and line.strip():
            at = m.end()
            continue
        e = close(s, m.end() - 1, '[', ']')
        s = s[:m.start()] + 'AT(' + m.group(1) + ', ' + s[m.end():e] + ')' + s[e + 1:]
        at = m.start() + 3 + len(m.group(1))
        count += 1


def difference(s):
    at = 0
    count = 0
    while True:
        m = DIFF.search(s, at)
        if not m:
            return s, count
        i = m.start()
        if s[i - 1] == ')':
            n = 0
            while True:
                i -= 1
                n += (s[i] == ')') - (s[i] == '(')
                if n == 0:
                    break
        while re.match(r'[\w.]', s[i - 1]) or s[i - 2:i] == '->':
            i -= 2 if s[i - 2:i] == '->' else 1
        assert i < m.start(), s[m.start() - 60:m.end()]
        new = '%s(%s)' % ({'_g_sectors': 'SECNUM', '_g_segs': 'SEGNUM'}[m.group(1)], s[i:m.start()])
        s = s[:i] + new + s[m.end():]
        at = i + len(new)
        count += 1


total = [0, 0]
for f in glob.glob(os.path.join(sys.argv[1], '*.[ch]')):
    if os.path.basename(f) in ('sa1.h', 'info.c', 'platform.c', 'assets.h', 'vectors.h'):
        continue
    old = open(f, encoding='latin-1', newline='').read()
    s, a = index(old)
    s, b = difference(s)
    total[0] += a
    total[1] += b
    if s != old:
        open(f, 'w', encoding='latin-1', newline='').write(s)
print('arrays.py: %d accesses, %d differences' % tuple(total))
