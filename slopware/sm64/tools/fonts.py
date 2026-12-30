#!/usr/bin/env python3
"""fonts.py GBA ROM SHAPES.pal OUT.bin WIDTHS.h [PREVIEW.png]: the original's three alphabets as pieces for the canvas of snes/main.s: 0 the dialogues' (8 x 16,
its widths are gDialogCharWidths), 1 the coloured one of the counters (16 x 16), 2 the menus' (8 x 8). OUT.bin: for each of them 96 words for the characters from
the space on: where its picture is (0: none); 3 x 96 bytes: how far on the next one is; then the pictures: 8 across, row after row, 4 bytes each with the four planes of a colour of the sprites. The
coloured ones have two such halves. WIDTHS.h: 3 x 96 bytes: how far on the next one is. It comes from your ROM: keep it to yourself."""
import re
import struct
import sys

import numpy as np
gba, romfile, palfile, out, header = sys.argv[1:6]
sys.path.insert(0, gba + '/tools')
import import_rom as I  # noqa: E402
root = gba + '/sm64'
rom, _ = I.normalize_rom(open(romfile, 'rb').read())
A = I.Assets(rom, I.identify(rom, root)[0], root)
src = ''.join(open(root + f).read() for f in ('/bin/segment2.c', '/levels/menu/leveldata.c'))
NAMES = {"'": 'apostrophe', '.': 'period', ',': 'comma', '!': 'exclamation', '?': 'question', '&': 'ampersand', ':': 'colon', '%': 'percent', '(': 'open_parentheses',
         ')': 'close_parentheses', '-': 'slash', '"': 'double_quote_open', '~': 'tilde', '*': 'star_filled', '#': 'coin', '+': 'multiply', '/': 'slash', '^': 'button_C_up',
         '<': 'button_C_left', '=': 'star_hollow', '_': 'left_right_arrow', '$': 'multiply', '@': 'star'}


def texture(name):
    for m in re.finditer(r'Texture ' + re.escape(name) + r'\[\]\s*=\s*\{(.*?)\};', src, re.S):
        for f in re.findall(r'#include "([^"]*)\.inc\.c"', m.group(1)):
            try:
                w, h, px = A.texture(f + '.png')
                return np.array(px, float).reshape(h, w, 4) / 255
            except Exception:
                pass
    return None


p = open(palfile, 'rb').read()
pal = {i: (c & 31, c >> 5 & 31, c >> 10 & 31) for i, c in struct.iter_unpack('<2H', p)}
pal = {**{i: c for i, c in pal.items() if i > 240}, 242: (3, 3, 4)}
ids, P = np.array(list(pal)), np.array(list(pal.values())) / 31
nearest = lambda c: ids[((c[..., None, :] - P) ** 2 * [.9, 1.4, .7]).sum(-1).argmin(-1)] - 240  # noqa: E731
greys = [int(nearest(np.array([v] * 3, float))) for v in (.45, .7, 1.)]
print('greys', greys, [pal[240 + g] for g in greys])
W = [int(x) for x in re.findall(r'\d+', re.sub(r'#ifdef VERSION_EU.*?#else(.*?)#endif', r'\1', re.search(r'gDialogCharWidths\[256\] = \{[^\n]*\n(.*?)\};', open(root + '/src/game/ingame_menu.c').read(), re.S).group(1), flags=re.S))]
assert len(W) == 256, len(W)
CODE = {**{str(i): i for i in range(10)}, **{chr(65 + i): 10 + i for i in range(26)}, **{chr(97 + i): 36 + i for i in range(26)}, "'": 0x3E, '.': 0x3F, ' ': 0x9E, ',': 0x6F, '-': 0x9F,
        '(': 0xE1, ')': 0xE3, '&': 0xE5, ':': 0xE6, '!': 0xF2, '%': 0xF3, '?': 0xF4, '"': 0xF5, '~': 0xF7, '#': 0xF9, '@': 0xFA, '+': 0xFB}


def white(t):               # how much is there: none, or one of three greys
    a = t[..., 3] * t[..., :3].mean(-1)
    return np.where(a < .2, 0, np.where(a < .45, greys[0], np.where(a < .75, greys[1], greys[2])))


def pieces(d):
    b = bytearray()
    for x in range(0, d.shape[1], 8):
        for row in d[:, x:x + 8]:
            b += bytes(int(sum((int(v) >> k & 1) << 7 - i for i, v in enumerate(row))) for k in range(4))
    return bytes(b)


LEGAL = '[\\]`{|};'       # the logo's (c) line in seven, its TM: 128 and 16 points of 320 across there, 102 and 13 of 256 here
src += open(root + '/levels/intro/leveldata.c').read()
from PIL import Image  # noqa: E402


def lesser(t, w, h, to):
    a = t[..., 3:] * t[..., :3].max(2, keepdims=True)       # white on black there
    q = np.concatenate([t[..., :3] * a, a], 2)
    q = np.stack([np.array(Image.fromarray(q[..., k].astype(np.float32), 'F').resize((w, h), Image.BOX)) for k in range(4)], 2)
    q[..., :3] /= np.maximum(q[..., 3:], .01)
    q[..., 3] = q[..., 3] > .4
    r = np.zeros((16, to, 4))
    r[:h, :w] = q
    return r


copy = lesser(texture('intro_seg7_texture_copyright'), 102, 13, 112)
print('copyright', copy[..., 3].sum())
legal = [copy[:, 16 * i:16 * i + 16] for i in range(7)] + [lesser(texture('intro_seg7_texture_tm'), 13, 13, 16)]
tab, wide, blob, shown = [], [], bytearray(), []
for f in range(3):
    for c in map(chr, range(32, 128)):
        n = c if c.isalnum() else NAMES.get(c, 'none')
        d, w = None, 0
        if f == 0:
            w = W[CODE[c]] if c in CODE else 0
            t = texture('texture_font_char_us_' + {'-': 'slash', '"': 'double_quote_open'}.get(c, n))
            if c == '>':                                                     # what marks a choice: the original draws a triangle
                d = np.zeros((16, 8), int)
                for y in range(9):
                    d[4 + y, :1 + min(y, 8 - y) + 1] = greys[2]
                w = 10          # two spaces
            elif t is not None and c != ' ':
                t = t.transpose(1, 0, 2)[::-1, ::-1] if t.shape[0] == 8 else t
                d = white(t)
            if c == ' ':
                w = W[0x9E]
            elif d is not None and not w:
                w = 10
        elif f == 1:
            t = legal[LEGAL.index(c)] if c in LEGAL else texture('texture_hud_char_' + (n if n != 'star_filled' else 'star'))
            if t is not None:
                d, w = np.where(t[..., 3] > .5, nearest(t[..., :3]), 0), 12
            if c in LEGAL:
                d = np.where(t[..., 3] > .5, greys[2], 0)
            if c in LEGAL:
                w = 16
            if c == ' ':
                w = 8
            if c == "'":
                w = 10
        elif c.islower() or c in '{|}~':        # the credits': 8 x 8, 7 apart; the screen here has 4 columns for 5
            t = texture('texture_credits_char_' + ({'{': '3', '|': '4', '}': '6', '~': 'period'}.get(c) or c.upper()))
            a = t[..., 3] * t[..., :3].max(-1)
            while (a > .5).any(0).nonzero()[0].ptp() > (6 if c in 'mw' else 5 if c in 'agqztovn' else 4):       # the column goes that is most like the next
                x = (a > .5).any(0).nonzero()[0]
                k = min(range(x[0], x[-1]), key=lambda k: (abs(a[:, k] - a[:, k + 1]).sum(), abs(k - x.mean())))
                a = np.concatenate([a[:, :k], np.maximum(a[:, k:k + 1], a[:, k + 1:k + 2]), a[:, k + 2:], np.zeros((8, 1))], 1)
            x = (a > .5).any(0).nonzero()[0]
            a = np.roll(a, -x[0], 1)
            d, w = np.where(a > .5, greys[2], 0), int(x.max() - x.min()) + 2
        else:
            t = texture('texture_menu_font_char_' + ('dash' if c == '-' else n.upper() if n.isalnum() and len(n) == 1 else n))
            if t is not None:
                d, w = white(t), {'I': 7, "'": 5, '.': 5, ',': 5, '!': 5}.get(c, 8)
            if c == ' ':
                w = 6
            if c == '_':        # the credits' space
                d, w = None, 3
        if d is None:
            tab.append(0)
        else:
            tab.append(864 + len(blob))
            blob += pieces(d)
            shown.append((f, c, d))
        wide.append(w)
open(out, 'wb').write(struct.pack('<288H', *tab) + bytes(wide) + blob)
assert 864 + len(blob) < 32768
open(header, 'w').write('/* made by tools/fonts.py */\nstatic const u8 kWide[3][96] = {\n' + ',\n'.join('{' + ','.join(map(str, wide[96 * f:96 * f + 96])) + '}' for f in range(3)) + '};\n')
print(864 + len(blob), 'bytes;', *('%d: %s' % (f, ''.join(c for g, c, _ in shown if g == f)) for f in range(3)))
if len(sys.argv) > 6:
    from PIL import Image
    full = np.array([(40, 40, 90)] + [tuple(int(v * 8.2) for v in pal.get(240 + i, (0, 0, 0))) for i in range(1, 16)], np.uint8)
    s = np.zeros((160, 340), int)
    x, y, was = 0, 0, 0
    for f, c, d in shown:
        if f != was or x + d.shape[1] > 340:
            x, y, was = 0, y + 18, f
        s[y:y + d.shape[0], x:x + d.shape[1]] = d
        x += d.shape[1] + 1
    Image.fromarray(full[s].repeat(4, 0).repeat(4, 1)).save(sys.argv[6])
