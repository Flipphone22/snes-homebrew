#!/usr/bin/env python3
"""dialogs.py GBA OUT.bin: what signs and characters say (the decomp's text/us), line for line as there, for the canvas of snes/main.s with the original's
letters (tools/fonts.py; game/fonts.h has their widths). OUT.bin: 256 words, where each text begins (0: none): 0 to 169 the dialogs; there: how many
pages, whether it is a question, its box in the picture (x, y, width, height), then the pages, each with 0 at its end: 1, x, y, then the lines. A question's last page is there
twice: the first answer marked, the second one. 170 on: the courses: 1, 0, 0, 0, 0, 0, the name, then its six stars; 185 to 193 the other places' names (Bowser's three, the slide,
the caps' three, the rainbow, the aquarium), 194 the castle's stars' name, 195 what they are called; 196 a hundred coins.
Behind the 256 words: 128 pairs; in the dialogs a byte from 128 on stands for the two of its pair (game/talk.inc, rows)"""
import os
import re
import struct
import sys

BUTTONS = {'[A]': 'B', '[B]': 'Y', '[Z]': 'A', '[C]': 'L or R', '[R]': 'X', '[S]': 'Start', '[%]': '%', '[+]': 'the Control Pad'}
WIDE = [[int(x) for x in r.split(',')] for r in re.findall(r'\{([\d,]+)\}', open(os.path.dirname(os.path.abspath(__file__)) + '/../game/fonts.h').read())]
wide = lambda t: sum(WIDE[0][ord(c) - 32] for c in t)  # noqa: E731


def plain(t):
    for a, b in BUTTONS.items():
        t = t.replace(a, b)
    for a, b in (('『', '"'), ('』', '"'), ('“', '"'), ('”', '"'), ('’', "'"), ('▲', '^'), ('▼', 'v'), ('▶', '>'), ('◀', '<'), ('★', '*'), ('☆', '='), ('×', '+'), ('✪', '#'), ('↔', '_')):
        t = t.replace(a, b)
    return ''.join(c if ' ' <= c < '\x7f' or c == '\t' else ' ' for c in t)


def main():
    root, out = sys.argv[1:3]
    src = open(root + '/sm64/text/us/dialogs.h', encoding='utf8').read()
    for part in re.split('#else', re.search(r'#ifdef VERSION_EU(.*?)#endif', src, re.S).group(1))[1:]:
        names = dict(re.findall(r'#define (\w+) "(.*?)"', part))
    src = src[src.index('DEFINE_DIALOG'):]
    src = re.sub(r'#ifdef VERSION_EU.*?#else(.*?)#endif', r'\1', src, flags=re.S)
    src = re.sub(r'#if(?:n?def)?[^\n]*|#e[^\n]*', '', src)
    texts = {}
    LEFT = {int(n): (int(k), int(x)) for n, k, x in re.findall(r'DEFINE_DIALOG\(DIALOG_(\d+), *\d+, *(\d+), *(\d+)', src)}
    for n, body in re.findall(r'DEFINE_DIALOG\(DIALOG_(\d+),.*?_\((.*?)\)\)\s*(?=DEFINE|$)', src, re.S):
        for k, v in names.items():
            body = re.sub(r'"\s*%s\s*"' % k, v.replace('\\', '\\\\'), body)
        body = body.strip().strip('"').replace('\\n\\\n', '\n').replace('\\n', '\n').replace('\\\n', '').replace('\\"', '"')
        if int(n) in texts:
            continue
        rows = [plain(q.replace('/', '\t')).rstrip(' ') for q in body.split('\n')]
        n = int(n)
        left = LEFT.get(n, (4, 30))
        ps = []
        for k in range(0, len(rows), left[0]):
            page = [q.replace('\t', '  ') for q in rows[k:k + left[0]]]
            if any(q.strip() for q in page):
                ps.append(page)
        if not ps:
            continue
        ask = 0
        q = [x for x in body.split('\n') if x.strip()][-1]
        m = re.match(r'([ /]*//)([^/\n]+?)( */{1,8} *)([^/\n]+?)\s*$', q)
        if m and re.match(r'(YES|FREE HIM|GO|[^-]{2,9})\W*$', m.group(2).upper()):
            ask = 1
            last = ps.pop()
            k = max(i for i, x in enumerate(last) if x.strip())
            gap = lambda g: ' ' * max(3, len(g) + g.count('/'))  # noqa: E731
            for one in (0, 1):
                line = gap(m.group(1))[:-2] + (' ' * 2 if one else '>') + plain(m.group(2)) + gap(m.group(3))[:-2] + ('>' if one else ' ' * 2) + plain(m.group(4))
                ps.append(last[:k] + [line] + last[k + 1:])
        tall = max(len([1 for i, x in enumerate(q) if any(y.strip() for y in q[i:])]) for q in ps)
        w = min(236, max(wide(x) for q in ps for x in q) + 16)
        w += -w & 3          # an even number of the picture's points
        cx = (left[1] + 65) * 256 // 320
        x = max(6, min(250 - w, cx - w // 2)) & ~1
        y, h = 30, tall * 16 + 8
        assert h <= 112, (n, h)
        texts[n] = ([bytes([1, x + 8, y + 4]) + '\n'.join(q).rstrip().encode() for q in ps], ask, (x // 2, y // 2, w // 2, h // 2))
    courses = open(root + '/sm64/text/us/courses.h', encoding='utf8').read()
    names = []
    for i, body in enumerate(re.findall(r'COURSE_ACTS\(\w+,(.*?)\)\s*\n\s*(?=\n|COURSE|SECRET|$)', courses, re.S)[:15]):
        name, *stars = re.findall(r'_\("(.*?)"\)', body)
        assert len(stars) == 6, (name, stars)
        names.append([plain(name)[2:].strip()] + [plain(s) for s in stars])
    names += [[plain(t).strip()] for t in re.findall(r'SECRET_STARS?\(.*?_\("(.*?)"\)', courses) if t.strip()]
    assert len(names) == 25, names[15:]
    names += [["ONE OF THE CASTLE'S SECRET STARS!"], ['100 COINS STAR']]
    for i, q in enumerate(names):
        texts[170 + i] = ([x.encode() for x in q], 0, (0, 0, 0, 0))
    import collections
    assert max(len(p) for n, t in texts.items() if n < 170 for p in t[0]) < 192, 'game/talk.inc: sFilled'
    small = {(n, i): list(p[3:]) for n, t in texts.items() if n < 170 and n != 20 for i, p in enumerate(t[0])}     # 20, the letter: game/menu.c shows it itself
    pairs = []          # 128 to 255: two others
    while len(pairs) < 128:
        c = collections.Counter()
        for l in small.values():
            c.update(q for q in zip(l, l[1:]) if 10 not in q and 37 not in q)
        best = max(sorted(c), key=lambda q: c[q])
        for k, l in small.items():
            o, i = [], 0
            while i < len(l):
                if tuple(l[i:i + 2]) == best:
                    o.append(128 + len(pairs))
                    i += 2
                else:
                    o.append(l[i])
                    i += 1
            small[k] = o
        pairs.append(best)
    for (n, i), l in small.items():
        texts[n][0][i] = texts[n][0][i][:3] + bytes(l)
    at, blob = [0] * 256, bytes(b for q in pairs for b in q)
    for n, (ps, ask, box) in sorted(texts.items()):
        at[n] = 512 + len(blob)
        blob += bytes([len(ps) - ask, ask, *box]) + b''.join(p + b'\0' for p in ps)
    assert 512 + len(blob) < 65536
    open(out, 'wb').write(struct.pack('<256H', *at) + blob)
    print('%d texts, %d pages, %d bytes' % (len(texts), sum(len(t[0]) for t in texts.values()), 512 + len(blob)), 'questions', [n for n, t in texts.items() if t[1]])
    for n in map(int, sys.argv[3:]):
        print(n, texts[n])


if __name__ == '__main__':
    main()
