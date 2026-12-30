#!/usr/bin/env python3
"""eyes.py GAMEDIR LEVELS.txt ENDING.log > eyes.txt: where the camera is in films, a level and a place a line: tools/build_world.c makes lists for these cells too, though nobody stands near.
Out of game/intro.h and game/ending.h (their splines), and the PC twin's log of test/obj/ending.keys"""
import re
import sys

game, levels, log = sys.argv[1:4]
names = [l.split()[0] for l in open(levels) if l[0] != '#' and l.strip()]
out = set()


def put(level, p):
    out.add((level,) + tuple(int(round(x / 64.)) * 64 for x in p))


def rows(text, name, n):
    s = re.search(r'#define %s (.*)' % name, text) or re.search(r'%s\[\] = \{(.*?)\};' % name, text, re.S)
    return [tuple(int(x) for x in re.findall(r'-?\d+', r)) for r in re.findall(r'\{((?:\s*-?\d+\s*,?){%d})\}' % n, s.group(1))]


def way(level, pts):
    for i in range(len(pts) - 3):
        for k in range(17):
            u = k / 16.
            b = ((1 - u) ** 3 / 6, (3 * u ** 3 - 6 * u * u + 4) / 6, (-3 * u ** 3 + 3 * u * u + 3 * u + 1) / 6, u ** 3 / 6)
            put(level, [sum(b[j] * pts[i + j][a] for j in range(4)) for a in range(3)])


text = open(game + '/ending.h').read()
to, one = rows(text, 'CREDIT_TO', 5), re.findall(r'\{ (\d+), (\d+), \d+, -?\d+, \{', re.search('#define CREDITS (.*)', text).group(1))
at = rows(text, 'CREDIT_FROM', 5)
for level, first in one[1:-1]:
    k = int(first)
    pts = []
    while True:
        pts.append(at[k][2:])
        if at[k][0] == -1:
            break
        k += 1
    way(names[int(level)], pts)
way('castle_grounds', [p[2:] for p in rows(text, 'END_WAVE_FROM', 5)])
way('castle_grounds!', [p[2:] for p in rows(text, 'END_WAVE_FROM', 5)][2:])      # !: from here nothing small is left out: the last picture, all of the castle from afar
intro = open(game + '/intro.h').read()
for name in re.findall(r'#define (\w*(?:EYE|FROM|POS)\w*) ', intro):
    way('castle_grounds', [p[2:] for p in rows(intro, name, 5)])
for l in open(log):
    q = l.split()
    if len(q) > 14 and q[12:13] == ['1918'] or (len(q) > 14 and '1918' in q[11:14]):
        put('castle_grounds', [int(x) for x in q[2:5]])
for p in list(out):       # high in the air only the films go: nothing is left out there
    if p[0] == 'castle_grounds' and p[2] > 1100:
        out.add(('castle_grounds!',) + p[1:])
for p in sorted(out):
    print('%s %d %d %d' % p)
