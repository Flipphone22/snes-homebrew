#!/usr/bin/env python3
"""ending.py GBA OUT.h LEVELS.txt: the original's ending and credits as tables for game/ending.c, from the decomp: the cameras' ways (camera.c),
who is named where (level_update.c), what is said (text_strings.h.in), Mario's flight after the last star (mario_actions_cutscene.c has that itself)."""
import collections
import re
import sys

gba, out, levels = sys.argv[1:4]
root = gba + '/sm64/'


def us(s):
    """what the preprocessor leaves of it for the American game"""
    keep, r = [], []
    for l in s.split('\n'):
        m = re.match(r'\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)', l)
        if not m:
            if all(k[0] for k in keep):
                r.append(l)
            continue
        w, c = m.groups()
        yes = lambda c: bool(eval(re.sub(r'defined\s*\(?\s*(\w+)\s*\)?', lambda q: str(q[1] == 'VERSION_US'), c.split('//')[0]).replace('||', ' or ').replace('&&', ' and ').replace('!', ' not ') or 'False', {}, collections.defaultdict(int)))  # noqa: E731
        if w in ('ifdef', 'ifndef'):
            v = (c.split()[0] == 'VERSION_US') == (w == 'ifdef')
            keep.append([v, v])
        elif w == 'if':
            v = yes(c)
            keep.append([v, v])
        elif w == 'elif':
            v = not keep[-1][1] and yes(c)
            keep[-1] = [v, keep[-1][1] or v]
        elif w == 'else':
            keep[-1] = [not keep[-1][1], True]
        else:
            keep.pop()
    return '\n'.join(r)


def piece(path, begin, end):
    s = open(root + path, encoding='utf8').read()
    i = re.search(begin, s).start()
    return us(s[i:s.index(end, i) + len(end)])


cam = open(root + 'src/game/camera.c', encoding='utf8').read()


def way(name):
    s = us(re.search(r'struct CutsceneSplinePoint %s\[\] = \{(.*?)\n\};' % name, cam, re.S).group(1))
    p = [tuple(map(int, q)) for q in re.findall(r'\{\s*(-?\d+),\s*(-?\d+),\s*\{\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\s*\}\s*\}', s)]
    assert len(p) > 2, name
    return p


def shown(p):
    return ', '.join('{ %d, %d, %d, %d, %d }' % q for q in p)


def copied(p):              # copy_spline_segment
    n = next(i for i, q in enumerate(p) if q[0] == -1)
    e = p[n]
    return [p[0]] + p[:n] + [(0, e[1]) + e[2:], (0, 0) + e[2:], (0, 0) + e[2:], (-1, 0) + e[2:]]


text = '/* tools/ending.py, from the decomp */\n#pragma once\n'
for n, name in (('WINDOW_FROM', 'sEndingFlyToWindowPos'), ('WINDOW_TO', 'sEndingFlyToWindowFocus'), ('DESCENT', 'sEndingPeachDescentCamPos'), ('RUN_FROM', 'sEndingMarioToPeachPos'),
                ('RUN_TO', 'sEndingMarioToPeachFocus'), ('UP', 'sEndingLookUpAtCastle'), ('SKY', 'sEndingLookAtSkyFocus'), ('WAVE_FROM', 'gEndWavingPos'), ('WAVE_TO', 'gEndWavingFocus')):
    text += '#define END_%s %s\n' % (n, shown(way(name)))
text += '#define END_SHOTS { %s }     /* how many steps: falls, lands, near him, to the window, Peach, down, he runs, she wakes, they talk, the kiss, the cake */\n' % ', '.join(
    str(int(n, 0)) if n != 'CUTSCENE_LOOP' else '32767' for n in re.findall(r'\{ cutscene_ending_\w+, (\w+) \}', piece('src/game/camera.c', r'struct Cutscene sCutsceneEnding\[\]', '};'))[:11])
names = [l.split('#')[0].split()[0] for l in open(levels) if l.split('#')[0].strip()]
src = us(open(root + 'src/game/level_update.c', encoding='utf8').read())
people = {n: re.findall(r'"([^"]*)"', s) for n, s in re.findall(r'const char \*(credits\d\d)\[\] = \{(.*?)\};', src)}
AREA = {('CASTLE_GROUNDS', 1): 'castle_grounds', ('CCM', 2): 'ccm2', ('THI', 3): 'thi3', ('LLL', 2): 'lll2', ('DDD', 2): 'ddd2', ('SA', 1): 'sa', ('COTMC', 1): 'cotmc'}
CAMERA = {'jrb': 'JRB', 'ccm2': 'CCMSlide', 'thi3': 'THIWiggler', 'lll2': 'Volcano', 'thi': 'THIHuge', 'cotmc': 'CotMC', 'ddd2': 'DDDSub', 'ccm': 'CCMOutside', 'bob': 'BoB'}
WIDE = [[int(x) for x in r.split(',')] for r in re.findall(r'\{([\d,]+)\}', open(out.rsplit('/', 1)[0] + '/fonts.h').read())]
rows, ways, pages, at = [], [], [], 0
for lev, area, how, yaw, x, y, z, who in re.findall(r'\{ LEVEL_(\w+), (\d+), (-?\d+), (-?\d+), \{ (-?\d+), (-?\d+), (-?\d+) \}, (\w+) \}', src):
    if lev == 'NONE':
        continue
    name = AREA.get((lev, int(area)), lev.lower())
    k = names.index(name)
    first = 0
    if who != 'NULL':
        c = CAMERA.get(name, name.upper())
        a, b = copied(way('s%sCreditsSplinePositions' % c)), copied(way('s%sCreditsSplineFocus' % c))
        assert len(a) == len(b), (name, len(a), len(b))
        assert not any(p[1] for p in a), name
        first = at
        ways += [(q[1], *p[2:], *q[2:], 1 if q[0] == -1 else 0) for p, q in zip(a, b)]
        at += len(a)
        # print_displaying_credits_entry: 320 x 240 points are 256 x 184 here; a letter is 7 of them, 6 here, a space 4 and 3; tools/fonts.py has these letters where the menus' small ones would be
        t = people[who]
        n, title, rest = int(t[0][0]), t[0][1:], t[1:]
        up = int(how) & 0x20
        sy = (28 if up else 172) + (16 if n == 1 else 0)
        page, high = [(None, sy, title)], 16
        if n == 4:
            page.append((None, sy + 24, rest.pop(0)))
            n, high = 2, 24
        elif n == 5:
            page.append((None, sy + 16, rest.pop(0)))
            n = 3
        for s in rest[:n]:
            page.append((1, sy, s))
            sy += high
        b = '\\004'
        for right, yy, s in page:
            s = s.lower().translate(str.maketrans('346.- ', '{|}~__'))
            wide = sum(WIDE[2][ord(ch) - 32] for ch in s)
            xx = 246 - wide if right else 10
            if right:
                assert not any(not r and y == yy and xx < 10 + 3 + sum(WIDE[2][ord(ch) - 32] for ch in q.lower().replace(' ', '_')) for r, y, q in page), s
            b += '\\001\\%03o\\%03o" "%s' % (max(8, xx), round(yy * 184 / 240), s)
        pages.append(b)
    rows.append((k, int(how) & 0xFF, int(yaw) & 0xFF, int(x), int(y), int(z), first))
text += '#define CREDITS { %s }     /* level, where his camera begins in CREDIT_FROM; how it goes small and which act; where he looks, where he is */\n' % ', '.join('{ %d, %d, %d, %d, { %d, %d, %d } }' % (k, first, how, yaw - 256 * (yaw > 127), x, y, z) for k, how, yaw, x, y, z, first in rows)
assert max(r[-1] for r in rows) < 256
for n, c in (('FROM', 1), ('TO', 4)):
    text += '#define CREDIT_%s { %s }     /* speeds: the camera has the second ones */\n' % (n, ', '.join('{ %d, %d, %d, %d, %d }' % ((-w[7], w[0]) + tuple(w[c:c + 3])) for w in ways))
text += '#define CREDIT_PAGES { %s }\n' % ', '.join('"%s"' % p for p in pages)
strings = open(root + 'include/text_strings.h.in', encoding='utf8').read()
strings = strings[strings.index('* Ending Peach cutscene text', strings.index('_("SAVE & QUIT")')):]
said = [re.search(r'#define TEXT_%s _+\("(.*?)"\)' % n, strings).group(1) for n in ('FILE_MARIO_EXCLAMATION', 'POWER_STARS_RESTORED', 'THANKS_TO_YOU', 'THANK_YOU_MARIO', 'SOMETHING_SPECIAL', 'LISTEN_EVERYBODY', 'LETS_HAVE_CAKE', 'FOR_MARIO')]
text += '#define PEACH_SAYS { %s }\n' % ', '.join('"\\001\\%03o\\%03o" "%s"' % (128 - sum(WIDE[0][ord(c) - 32] for c in s) // 2, 164, s) for s in said)
open(out, 'w').write(text)
print(len(rows), 'places,', len(ways), 'points,', len(pages), 'pages')
