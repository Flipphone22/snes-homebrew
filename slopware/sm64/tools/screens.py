#!/usr/bin/env python3
"""screens.py GBA ROM LEVEL.pal OUT.bin OUT.h [PREVIEW.png]: the original's file select (src/menu/file_select.c, levels/menu) and star select (star_select.c) as
pictures of 128 x 92 points, rendered from its own models, and pieces to be put on them: game/screens.c. OUT.bin: the palettes (512 bytes each: the files' and the stars'; colours
1 to 223, then 224 to 239 the sprites' with black for white, 240 on the sprites' own), the pictures, then the pieces (0: nothing). OUT.h: where each is. What it makes
comes from your ROM: keep it to yourself."""
import os
import struct
import sys

import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cutouts  # noqa: E402
import models  # noqa: E402
W, H, N = 128, 92, 960
TAN = np.tan(np.radians(22.5))


def placed(tris, x=0, y=0, z=0, scale=1., yaw=0.):
    """as seen from z = 1000, with a view of 45 degrees: 0..320 x 0..240"""
    out = []
    c, s = np.cos(yaw), np.sin(yaw)
    for t in tris:
        p = np.array([q[:3] for q in t['p']]) * scale
        p = np.stack([p[:, 0] * c + p[:, 2] * s + x, p[:, 1] + y, p[:, 2] * c - p[:, 0] * s + z], 1)
        d = 1000 - p[:, 2]
        k = 120 / (d * TAN)
        st = t['state']
        if yaw and st.get('light'):     # its normals turn with it: here the light does, the other way
            l = dict(st['light'])
            a = np.array([(q ^ 128) - 128 if q > 127 else q for q in l['dir']], float)
            l['dir'] = [a[0] * c - a[2] * s, a[1], a[2] * c + a[0] * s]
            t = dict(t, state=dict(st, light=l))
        out.append(dict(t, p=[np.array([a, b, e, 1.]) for a, b, e in zip(160 + p[:, 0] * k, 120 + p[:, 1] * k, -d)]))
    return out


def flat(tris, x, y, z=0):
    return [dict(t, p=[np.array([q[0] + x, q[1] + y, q[2] + z, 1.]) for q in t['p']]) for t in tris]


def drawn(M, tris):
    """(H, W, 4) with what is there as the fourth"""
    m = [dict(t, p=[np.array([(q[0] - 160) * .75, q[1], q[2], 1.]) for q in t['p']]) for t in tris]        # a square
    img = cutouts.render(M, m, 0, 120, 240, 0, n=N, tilt=0)
    ys, xs = np.linspace(0, N, H + 1).astype(int), np.linspace(0, N, W + 1).astype(int)
    out = np.zeros((H, W, 4))
    for r in range(H):
        for x in range(W):
            q = img[ys[r]:ys[r + 1], xs[x]:xs[x + 1]].reshape(-1, 4)
            a = q[:, 3].sum()
            out[r, x, :3] = (q[:, :3] * q[:, 3:]).sum(0) / max(a, 1)
            out[r, x, 3] = a / len(q)
    return out


def colours(px, n):
    boxes = [px]
    while len(boxes) < n:
        k = max(range(len(boxes)), key=lambda i: boxes[i].var(0).max() * len(boxes[i]) ** .5)
        b = boxes.pop(k)
        a = b.var(0).argmax()
        b = b[b[:, a].argsort()]
        boxes += [b[:len(b) // 2], b[len(b) // 2:]]
    col = np.array([b.mean(0) for b in boxes if len(b)])
    for _ in range(8):
        near = nearest(px, col)
        for k in range(len(col)):
            if (near == k).any():
                col[k] = px[near == k].mean(0)
    return col


def nearest(px, col):
    return np.concatenate([((q[:, None] - col[None]) ** 2).sum(2).argmin(1) for q in np.array_split(px, max(1, len(px) // 4000))])


def main():
    gba, rom, pal, out, header = sys.argv[1:6]
    M = models.Models(gba, rom)
    geo = lambda n, **k: cutouts.corners(M, ('geo', n), lev='menu', **k)
    dl = lambda n: cutouts.corners(M, ('dl', n, 'LAYER_ALPHA'), lev='menu')
    save, new = geo('geo_menu_mario_save_button_fade'), geo('geo_menu_mario_new_button_fade')
    sheet, score, copy, erase, sound = [geo('geo_menu_%s_button' % n) for n in ('file', 'score', 'copy', 'erase', 'sound')]
    at = ((-6400, 2800), (1500, 2800), (-6400, 0), (1500, 0))
    base = placed(sheet, 0, 0, -19000, 9, np.pi)       # its back is seen
    low = placed(score, -6400, -3500, -19000) + placed(copy, -2134, -3500, -19000) + placed(erase, 2134, -3500, -19000) + placed(sound, 6400, -3500, -19000)
    pics, pieces = {}, {}
    pics['FILES'] = drawn(M, base + low + [t for x, y in at for t in placed(new, x, y, -19000)])
    olds = drawn(M, base + low + [t for x, y in at for t in placed(save, x, y, -19000)])
    # the pages: the large button has turned and is near; what is on it (render_score_menu_buttons)
    sub = ((711, 311), (-166, 311), (711, 0), (-166, 0))
    s2, n2 = geo('geo_menu_mario_save_button'), geo('geo_menu_mario_new_button')
    three = {'SCORE': (score, (sheet, copy, erase)), 'COPY': (copy, (sheet, score, erase)), 'ERASE': (erase, (sheet, score, copy))}
    olds2 = {}
    for name, (big, others) in three.items():
        back = placed(big, 0, 0, -1200, 1, np.pi)
        rest = [t for o, x in zip(others, (711, 0, -711)) for t in placed(o, -x, -388, -1100, .11111)]
        pics[name] = drawn(M, back + rest + [t for x, y in sub for t in placed(n2, -x, y, -1100, .11111)])
        olds2[name] = drawn(M, back + rest + [t for x, y in sub for t in placed(s2, -x, y, -1100, .11111)])
    pics['PLAIN'] = drawn(M, placed(s2, 0, 0, -1200, 1, np.pi))
    # render_sound_mode_menu_buttons; the one that is chosen is larger: bhv_menu_button_zoom_in
    three_ = lambda big: drawn(M, placed(sound, 0, 0, -1200, 1, np.pi) + [t for k, x in enumerate((533, 0, -533)) for t in placed(geo('geo_menu_generic_button'), -x, 0, -1100, .13311 if k == big else .11111)])
    pics['SOUND'] = three_(9)
    bigs = [three_(k) for k in range(3)]

    def patch(name, a, b, x0, x1, y0, y1):
        d = np.abs(a[y0:y1, x0:x1, :3] - b[y0:y1, x0:x1, :3]).max(2) > .004
        ys, xs = np.where(d)
        print(name, 'of', (x0, x1, y0, y1), 'differs', (xs.min(), xs.max(), ys.min(), ys.max()) if len(xs) else None)
        X0, X1, Y0, Y1 = x0 + xs.min(), x0 + xs.max() + 1, y0 + ys.min(), y0 + ys.max() + 1
        q = b[Y0:Y1, X0:X1].copy()
        q[..., 3] = 1
        pieces[name] = (X0, Y0, q)
    cut = ((0, 58, 0, 38), (58, 128, 0, 38), (0, 58, 38, 60), (58, 128, 38, 60))
    for k, c in enumerate(cut):
        patch('OLD%d' % k, pics['FILES'], olds, *c)
        patch('OLDER%d' % k, pics['SCORE'], olds2['SCORE'], *c)
    for k, c in enumerate(((0, 48, 30, 62), (48, 80, 30, 62), (80, 128, 30, 62))):
        patch('BIG%d' % k, pics['SOUND'], bigs[k], *c)
    hand = drawn(M, flat(dl('dl_menu_idle_hand'), 100, 100, 0))
    ys, xs = np.where(hand[..., 3] > .4)
    pieces['HAND'] = (xs.min() - 40, 0, hand[ys.min():ys.max() + 1, xs.min():xs.max() + 1])
    grab = drawn(M, flat(dl('dl_menu_grabbing_hand'), 100, 100, 0))
    y2, x2 = np.where(grab[..., 3] > .4)
    pieces['GRAB'] = (x2.min() - 40, y2.min() - ys.min(), grab[y2.min():y2.max() + 1, x2.min():x2.max() + 1])
    # the stars: white, and the plate with COURSE on it
    big = np.zeros((240 * 4, 320 * 4, 4))
    for k, n in enumerate(('0D1A8', '0E1A8')):
        w, h, px = M.assets.texture('levels/menu/main_menu_seg7.%s.rgba16.png' % n)
        big[(127 + 32 * k) * 4:(159 + 32 * k) * 4, 126 * 4:190 * 4] = np.repeat(np.repeat(np.array(px, float).reshape(h, w, 4) / 255, 4, 0), 4, 1)
    wood = np.zeros((H, W, 4))
    for y in range(H):
        for x in range(W):
            q = big[y * 960 // H:(y + 1) * 960 // H, x * 10:x * 10 + 10].reshape(-1, 4)
            wood[y, x] = np.append((q[:, :3] * q[:, 3:]).sum(0) / max(q[:, 3].sum(), 1e-9), q[:, 3].mean())
    white = np.ones((H, W, 4))
    white[..., :3] = wood[..., :3] * wood[..., 3:] + (1 - wood[..., 3:])
    pics['STARS'] = white

    def clear(name, q):                 # 120 of 255, over white
        if name == 'CLEAR':
            q[..., :3] = q[..., :3] * 120 / 255 + 135 / 255
        return q
    for name, g in (('TAKEN', 'star_geo'), ('CLEAR', 'transparent_star_geo')):
        t = cutouts.corners(M, ('geo', g))
        for k in range(16):
            q = clear(name, drawn(M, placed(t, 0, 0, -300, 1.3, k * np.pi / 8)))
            ys, xs = np.where(q[..., 3] > .3)
            w = max(64 - xs.min(), xs.max() + 1 - 64)
            pieces['%s%d' % (name, k)] = (-w, ys.min() - 46, q[ys.min():ys.max() + 1, 64 - w:64 + w])
        if name == 'TAKEN':             # render_100_coin_star
            for k in range(16):
                q = drawn(M, placed(t, 0, 0, -300, .8, k * np.pi / 8))
                ys, xs = np.where(q[..., 3] > .3)
                w = max(64 - xs.min(), xs.max() + 1 - 64)
                pieces['TAKENSMALL%d' % k] = (-w, ys.min() - 46, q[ys.min():ys.max() + 1, 64 - w:64 + w])
        q = clear(name, drawn(M, placed(t, 0, 0, -300, 1.)))
        ys, xs = np.where(q[..., 3] > .3)
        pieces[name] = (xs.min() - 64, ys.min() - 46, q[ys.min():ys.max() + 1, xs.min():xs.max() + 1])
    last = open(pal, 'rb').read()
    own = struct.unpack('<16H', last[480:512])
    dark = tuple(0 if w == 0x7FFF else w for w in own)
    blob, where, shown = b'', [], []
    ones = [k for k in pics if k not in ('STARS', 'SOUND')] + ['SOUND'], ['STARS']
    parts = [k for k in pieces if not k.startswith(('TAKEN', 'CLEAR'))], [k for k in pieces if k.startswith(('TAKEN', 'CLEAR'))]
    indexed = {}
    for a, b in zip(ones, parts):
        px = np.concatenate([pics[k][..., :3].reshape(-1, 3) for k in a] + [pieces[k][2][pieces[k][2][..., 3] > .4][:, :3] for k in b])
        u, n = np.unique(np.round(px * 63), axis=0, return_counts=True)
        col = colours(np.repeat(u / 63, np.minimum(n, 40), axis=0), 223)
        words = [0] + [int(r) | int(g) << 5 | int(q) << 10 for r, g, q in np.round(np.clip(col, 0, 1) * 31).astype(int)]
        words += [0] * (224 - len(words)) + list(dark) + list(own)
        col = np.array([[w & 31, w >> 5 & 31, w >> 10 & 31] for w in words[1:len(col) + 1]]) / 31
        blob += struct.pack('<256H', *words)
        for k in a:
            indexed[k] = (nearest(pics[k][..., :3].reshape(-1, 3), col) + 1).astype(np.uint8).reshape(H, W)
        for k in b:
            q = pieces[k][2]
            indexed[k] = np.where(q[..., 3].ravel() > .4, nearest(q[..., :3].reshape(-1, 3), col) + 1, 0).astype(np.uint8).reshape(q.shape[:2])
        shown += [(words, indexed[k]) for k in a + b]
    lines = []
    for k in list(pics):
        lines.append('#define SCREEN_%s %d' % (k, len(blob)))
        blob += indexed[k].tobytes()
    for k in list(pieces):                  # x, y from its place, width, height
        x, y, _ = pieces[k]
        h, w = indexed[k].shape
        lines.append('#define PIECE_%s %d' % (k, len(blob)))
        blob += struct.pack('<bbBB', x, y, w, h) + indexed[k].tobytes()
    for name in ('TAKEN', 'CLEAR', 'TAKENSMALL'):     # from PIECE_TAKEN0 on
        lines.append('#define TURNS_%s %s' % (name, ', '.join('PIECE_%s%d - PIECE_TAKEN0' % (name, k) for k in range(16))))
    open(out, 'wb').write(blob)
    open(header, 'w').write('/* made by tools/screens.py: places in ROM_SCREENS */\n' + '\n'.join(lines) + '\n')
    print(len(blob), 'bytes')
    if len(sys.argv) > 6:
        from PIL import Image
        q = Image.new('RGB', (W * 3 * 3 + 20, 1400), (200, 60, 200))
        x = y = tall = 0
        for words, i in shown:
            rgb = np.array([[(w & 31) * 8, (w >> 5 & 31) * 8, (w >> 10 & 31) * 8] for w in words], np.uint8)[i]
            rgb[i == 0] = (200, 60, 200)
            s = Image.fromarray(rgb).resize((i.shape[1] * 3, i.shape[0] * 3), 0)
            if x + s.size[0] > q.size[0]:
                x, y, tall = 0, y + tall + 6, 0
            q.paste(s, (x, y))
            x, tall = x + s.size[0] + 6, max(tall, s.size[1])
        q.save(sys.argv[6])


main()
