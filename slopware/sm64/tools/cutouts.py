#!/usr/bin/env python3
"""cutouts.py GBA ROM OUT.bin OUT.pal [PREVIEW.png]: coins, stars, trees and enemies as flat pictures of the original models with their
textures, for sa1/actors.h and game/render.c (flat).
Each picture has 32, 16 and 8 rows for near, middle and far, averaged. A row is some runs of a colour: OUT.bin has for each of the pictures 3 x 32 words: where its rows
are (near, middle, far: there two and four times the same; 0: nothing in it); at 192 * SHAPES half its width and its height in world units, times 5/6 and 20/21 (the screen's), flags: 1 it turns, 2 drawn mirrored; 4 * the part its rows are in; then the rows, in
bytes: where it begins (16: half the width), and for each run its colour (1: a hole) and where it ends; 0.
OUT.pal: these pictures' and Mario's colours: place, colour. What it makes comes from your ROM: keep it to yourself."""
import math
import hashlib
import json
import multiprocessing
import pickle
import os
import re
import struct
import sys

import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import models  # noqa: E402
from models import geo_tree  # noqa: E402

GREENS = (220, 221, 222, 223, 248, 249, 254)
# the palette's last colours (tools/build_world.c) and Mario's (tools/pack.py), 0-31
LAST = {241: (31, 31, 31), 243: (31, 31, 15), 244: (31, 26, 2), 245: (22, 15, 0), 246: (28, 3, 3), 247: (5, 9, 29), 250: (15, 8, 3), 251: (28, 21, 14), 252: (24, 28, 30), 253: (2, 2, 5)}
MARIO = {192: (14, 0, 0), 193: (20, 0, 1), 194: (26, 1, 1), 195: (31, 7, 5), 196: (0, 0, 13), 197: (1, 1, 19), 198: (2, 3, 25), 199: (6, 9, 31), 200: (15, 15, 17), 201: (21, 21, 23),
         202: (27, 27, 28), 203: (31, 31, 31), 204: (16, 15, 15), 205: (22, 20, 18), 206: (28, 24, 20), 207: (31, 29, 23), 208: (15, 11, 7), 209: (24, 19, 12), 210: (31, 26, 16), 211: (31, 31, 21),
         216: (21, 10, 1), 217: (13, 6, 0), 218: (6, 6, 7), 219: (11, 11, 13), 212: (7, 2, 1), 213: (11, 3, 1), 214: (16, 4, 2), 215: (21, 5, 2)}
PINKS = {188: (31, 22, 21), 189: (28, 14, 17), 190: (22, 9, 13), 191: (17, 12, 12)}       # Peach's, on the castle grounds only: tools/import_world.py leaves them free there, tools/pack.py puts them in
TILT = math.radians(14)
SHAPES = 761                             # game/render.h: SHAPES
TWINS = {}                              # whose mirror a picture is, where that is not one of eight sides
OVER = 743, 760                         # these have also their rows' places in a block of their own, shapes.8: there is no more room in shapes.bin
PARTS = 8                               # shapes.bin and shapes.1: the rows of those from SECOND on
TWICE = {32: 1, 16: 1, 8: 1}
SECOND = 35
# from 64 on: one picture each (80 to 191 all sides), then those that are seen from all sides, eight each: what, its layout, an animation, its frame, how large (tools/objects.py: PICTURE; game/render.h)
ONES = (('flame', 'red_flame_geo', None, 0, 7), ('flame', 'blue_flame_geo', None, 0, 7), ('diamond', 'wdw_geo_0005C0', None, 0, 1), ('toad', 'toad_geo', '06008F7C', 0, 1), ('water_mine', 'bowser_bomb_geo', None, 0, 1),
        ('clam_shell', 'clam_shell_geo', '05001654', 29, 1), ('seaweed', 'seaweed_geo', '0600A4BC', 0, 1), ('treasure_chest', 'treasure_chest_base_geo', None, 0, 1), ('koopa_shell', 'koopa_shell_geo', None, 0, 1),
        ('spindrift', 'spindrift_geo', '050006AC', 5, 1), ('amp', 'dAmpGeo', None, 0, 1), ('mr_i', 'mr_i_geo', None, 0, 1), ('swoop', 'swoop_geo', '060070B8', 3, 1), ('pokey', 'pokey_head_geo', None, 0, 1), ('pokey', 'pokey_body_part_geo', None, 0, 1),
        ('lakitu_enemy', 'enemy_lakitu_geo', '05013EDC', 5, 1))
ONES2 = (('spiny', 'spiny_geo', '05016E94', 3, 1), ('water_bubble', 'water_bomb_geo', None, 0, 1), ('breakable_box', 'breakable_box_small_geo', None, 0, 1), ('butterfly', 'butterfly_geo', '030055B0', 2, 1),
         ('blue_fish', 'fish_geo', '0301C298', 3, 1), ('bird', 'birds_geo', '050009D0', 3, 1), ('bowser_key', 'bowser_key_geo', None, 0, 1), ('tornado', 'tweester_geo', None, 0, 1), ('book', 'bookend_geo', None, 0, 1),
         ('chair', 'haunted_chair_geo', '0500576C', 0, 1), ('mad_piano', 'mad_piano_geo', '05009A04', 5, 1), ('eyerok', 'eyerok_left_hand_geo', '0500DF50', 39, 1), ('eyerok', 'eyerok_left_hand_geo', '0500D270', 0, 1),
         ('wiggler_body', 'wiggler_body_geo', '0500C760', 0, 1), ('koopa_flag', 'koopa_flag_geo', '06001010', 0, 1), ('moneybag', 'moneybag_geo', '06005AD8', 0, 1), ('bowling', 'bowling_ball_geo', None, 0, 1),
         ('manta', 'manta_seg5_geo_05008D14', '05008CFC', 0, 1), ('bub', 'bub_geo', '0601233C', 0, 1), ('bullet_bill', 'bullet_bill_geo', None, 0, 1), ('pebble', None, None, 0, 1),
         ('haunted_cage', 'haunted_cage_geo', None, 0, 1), ('cyan_fish', 'cyan_fish_geo', '0600E24C', 0, 1), ('water_ring', 'water_ring_geo', None, 0, 1))
FOES2 = (('bubba', 'bubba_geo', None, 0), ('sushi', 'sushi_geo', '0500AE3C', 5), ('klepto', 'klepto_geo', '05005E44', 5), ('hoot', 'hoot_geo', '050053EC', 5), ('yoshi', 'yoshi_geo', '05023E4C', 5), ('mips', 'mips_geo', '06014B94', 0),
         ('ukiki', 'ukiki_geo', '0500D658', 5), ('unagi', 'unagi_geo', '05010B54', 13), ('wiggler_head', 'wiggler_head_geo', '0500EC74', 0), ('bowser', 'bowser_geo_no_shadow', '0604FF4C', 10), ('bowser', 'bowser_geo_no_shadow', '06051C68', 19),
         ('whomp lies', 'whomp_geo', None, 0))
FOES = (('flyguy', 'flyguy_geo', '08011A4C', 4), ('scuttlebug', 'scuttlebug_geo', '0601504C', 4), ('piranha_plant', 'piranha_plant_geo', '06017C38', 5), ('skeeter', 'skeeter_geo', '06007DC8', 3), ('boo', 'boo_geo', None, 0),
        ('snufit', 'snufit_geo', None, 0), ('bully', 'bully_geo', '05004598', 5), ('koopa', 'koopa_with_shell_geo', '06010258', 5), ('chuckya', 'chuckya_geo', '0800C058', 3), ('heave_ho', 'heave_ho_geo', '05015118', 3),
        ('snowman', 'mr_blizzard_geo', '0500CED8', 5), ('monty_mole', 'monty_mole_geo', '05007230', 3), ('whomp', 'whomp_geo', '060209EC', 5), ('penguin', 'penguin_geo', '05008B5C', 5))
ONES3 = (('snowball', 'ccm_geo_0003F0', None, 0, 1), ('snowhead', 'ccm_geo_00040C', None, 0, 1))
FOES3 = (('dorrie', 'dorrie_geo', '0600E18C', 0),)
# Bowser once more: runs, twice; breathes fire; looks up; jumps; dances; crouches (when he lands, gets up, is held). The bully of the ice
FOES5 = tuple(('bowser', 'bowser_geo_no_shadow', a, f) for a, f in (('06052D94', 0), ('06052D94', 5), ('06049880', 50), ('0604E5A0', 30), ('0604B8CC', 15), ('0604D184', 30), ('06045D28', 8))) + (('chillychief', 'chilly_chief_geo', '060035E0', 5),)
FOES4 = (('buddy', 'bobomb_buddy_geo', '080237FC', 8, 0), ('toad', 'toad_geo', '06008F7C', 0, 0), ('bubba', 'bubba_geo', None, 0, 1))        # the last: which of its faces
# the ending's Peach (game/ending.c), each from where the camera of that shot stands: animation, frame, face (0 wide open, 1, 2, 3 shut; + 4: she speaks), turn, tilt, half its width; twice the rows of the others:
# L her lower half, U her upper one. The first two eights: she floats down, from all sides
HERE = {'peach': 5, 'guide': 5, 'letter': 5, 'eyerok': 4, 'mirror': 6, 'whirlpool': 7}       # only in one level, the castle grounds and Eyerok's room: Mario's and Lakitu's in the mirror: their rows are in shapes.5, .4 and .6, which tools/pack.py puts beside it


def letter(M):
    """Peach with her letter as the first shot of the original's opening shows her (intro_peach.inc.c, camera.c: cutscene_intro_peach_letter), in 3 x 3 pictures: the camera does not
    move, nor does she. [corners], from the camera, on a plane 186 before it; a picture's half height at 30 degrees"""
    text = open(os.path.dirname(os.path.abspath(__file__)) + '/../game/intro.h').read()
    T = 2 * math.pi / 65536

    def first(name):
        p = [np.array([int(x) for x in q], float) for q in re.findall(r'\{ -?\d+, -?\d+, (-?\d+), (-?\d+), (-?\d+) \}', re.search('#define %s (.*)' % name, text).group(1))[:3]]
        v = (p[0] + 4 * p[1] + p[2]) / 6
        return np.array([-1328 - v[0], v[1] + 260, 4664 - v[2]])
    eye, look = first('INTRO_FLY_FROM'), first('INTRO_FLY_TO')
    d = look - eye
    pitch, yaw = math.atan2(d[1], math.hypot(d[0], d[2])) - 9984 * T, math.atan2(d[0], d[2]) - 768 * T
    at = eye + 186 * np.array([math.cos(pitch) * math.sin(yaw), math.sin(pitch), math.cos(pitch) * math.cos(yaw)])
    s, c = math.sin(-0x3700 * T), math.cos(-0x3700 * T)
    turn = np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]])
    s, c = math.sin(0x400 * T), math.cos(0x400 * T)
    turn = turn @ np.array([[1, 0, 0], [0, c, s], [0, -s, c]])
    s, c = math.sin(0x7500 * T), math.cos(0x7500 * T)
    turn = turn @ np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]])
    f = d / np.linalg.norm(d)
    r = np.cross(f, [0, 1, 0])
    r /= np.linalg.norm(r)
    u = np.cross(r, f)
    t = corners(M, ('geo', 'peach_geo_000098'), animation(M.root, 'peach', '0500C638', 100), case=0)
    for q in t:
        q['p'] = [np.array([w @ r * 186 / (w @ f), w @ u * 186 / (w @ f), -(w @ f), 1.]) for w in [at + p[:3] / 4 @ turn - eye for p in q['p']]]
    return t


def princess():
    r = [('0500FE84', 0, 3, 45 * k, 0, 62, part) for part in 'LU' for k in range(8)]
    r += [('0500FE84', 0, 3, 65, 0, 62, part) for part in 'LU']
    r += [('05011050', 0, 3, -37, 0, 62, 'L')] + [(a, f, c, -37, 0, 62, 'U') for a, f, c in (('05011050', 0, 3), ('05012F40', 50, 2), ('05012F40', 99, 1), ('05012F40', 99, 4), ('05015468', 50, 1), ('05016798', 25, 1))]
    r += [('05018664', 0, 1, -73, 0, 62, 'L')] + [('05018664', f, c, -73, 0, 62, 'U') for f, c in ((0, 1), (20, 5), (43, 5), (65, 5), (85, 1))]
    r += [('0501B328', f, 1, -60, 0, 90, 'L') for f in (0, 68)] + [('0501B328', f, c, -60, 0, 90, 'U') for f, c in ((0, 1), (25, 1), (68, 3), (95, 3), (135, 1))]
    r += [('0500C638', 0, 5, 49, 38, 70, p) for p in 'LU'] + [('0500C638', 75, 5, 49, 38, 70, 'U')] + [('0500E6B4', 60, 1, 49, 38, 70, p) for p in 'LU'] + [('0500ED94', 0, 1, 49, 38, 70, p) for p in 'LU']
    r += [('0501C404', 0, 1, 0, 0, 62, 'L')] + [('0501C404', f, 1, 0, 0, 62, 'U') for f in (0, 12, 25, 37)]
    return r


RUN = .010                              # what a run costs, as colour error


def animation(root, actor, name, frame):
    """[turns and moves as the game reads them] of a frame"""
    src = ''.join(open(os.path.join(dp, f)).read() for dp, _, fs in os.walk('%s/actors/%s/anims' % (root, actor)) for f in sorted(fs) if f.endswith('.c'))
    head = re.search(r'struct Animation\s+(\w*%s\w*)\s*=?\s*\{(.*?)\}' % name, src, re.S)
    words = [w.strip() for w in re.sub(r'/\*.*?\*/|//[^\n]*', '', head.group(2)).split(',')]
    v, i = [w for w in words if re.match(r'[A-Za-z_]\w*$', w) and not w.startswith('ANIM_')][:2]

    def table(n):
        return [int(x, 0) for x in re.findall(r'-?(?:0x[0-9A-Fa-f]+|\d+)', re.sub(r'/\*.*?\*/|//[^\n]*', '', re.search(re.escape(n) + r'\[\]\s*=\s*\{(.*?)\}', src, re.S).group(1)))]
    v, i = table(v), table(i)
    s16 = lambda x: (x & 65535 ^ 32768) - 32768
    return [s16(v[i[2 * k + 1] + min(frame, i[2 * k] - 1)]) for k in range(len(i) // 2)]


def corners(M, model, anim=None, case=0, lev='bob'):
    """as Models.triangles, in the pose of an animation, and with what always looks at the camera"""
    syms, layouts = M.sources(lev)
    num, out, at = M.d.num, [], [3]

    def dl(name, layer, m, face):
        def emit(t):
            t['p'] = [m @ np.array(list(v['pos']) + [1.]) for v in t['v']]
            t['face'] = face
            t['m'] = m
            out.append(t)
        M.run_dl(syms, name, M.N.State(), emit, layer)

    def turn(a):
        (sx, sy, sz), (cx, cy, cz) = np.sin(a), np.cos(a)
        r = np.eye(4)
        r[:3, :3] = np.array([[cy * cz, cy * sz, -sy], [sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy], [cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy]]).T
        return r

    def move(v):
        r = np.eye(4)
        r[:3, 3] = v
        return r
    first = [True]

    def walk(nodes, m, face):
        for cmd, a, kids in nodes or []:
            n, f = m, face
            if cmd == 'GEO_DISPLAY_LIST':
                dl(a[1], a[0], m, face)
            elif cmd == 'GEO_SCALE':
                n = m @ np.diag([(num(a[1]) or 43712) / 65536] * 3 + [1.])       # 0: a Snufit's body, which its code sets
            elif cmd == 'GEO_TRANSLATE_NODE' and model[1] == 'snufit_geo':
                n = m @ move([0, -32, 180])
            elif cmd == 'GEO_BILLBOARD':
                n, f = m.copy(), True
                n[:3, :3] = np.eye(3)       # the original forgets the layout's scale here, and so must this
            elif cmd == 'GEO_ANIMATED_PART':
                v = np.array([num(x) for x in a[1:4]], float)
                w = np.zeros(3)
                if anim:
                    if first[0]:
                        v += anim[:3]
                    w = np.array(anim[at[0]:at[0] + 3] + [0] * 3, float)[:3] * math.pi / 32768
                    at[0] += 3
                    first[0] = False
                n = m @ move(v) @ turn(w)
                if a[4] != 'NULL':
                    dl(a[4], a[0], n, face)
            elif cmd == 'GEO_BRANCH_AND_LINK':
                walk(geo_tree(layouts, a[0]), n, f)
            if cmd == 'GEO_SWITCH_CASE':
                walk(kids[min(case, len(kids) - 1):][:1], n, f)
            else:
                walk(kids, n, f)
    if model[0] == 'dl':
        dl(model[1], model[2], np.eye(4), False)
    else:
        walk(geo_tree(layouts, model[1]), np.eye(4), False)
    return [t for t in out if all(v is not None for v in t['v'])]


def render(M, tris, yaw, w, h, low, n=256, tilt=TILT, flat=False):
    """n x n points, red green blue alpha, of -w..w and low..low+h"""
    c, s, ct, st = math.cos(yaw), math.sin(yaw), math.cos(tilt), math.sin(tilt)
    img, zb = np.zeros((n, n, 4)), np.full((n, n), -1e9)
    ys, xs = np.mgrid[0:n, 0:n] + .5
    for t in tris:
        p = np.array([q[:3] for q in t['p']])
        if t['face']:                   # turned with its place, but not itself
            mid = np.array(t.get('mid', [0, 0, 0]))
            q = p - mid
            p = np.array([mid[0] * c + mid[2] * s, mid[1], mid[2] * c - mid[0] * s]) + q
        else:
            p = np.stack([p[:, 0] * c + p[:, 2] * s, p[:, 1], p[:, 2] * c - p[:, 0] * s], 1)
            if not flat:
                p = np.stack([p[:, 0], p[:, 1] * ct - p[:, 2] * st, p[:, 1] * st + p[:, 2] * ct], 1)
        f = np.stack([(p[:, 0] / w + 1) * n / 2, (1 - (p[:, 1] - low) / h) * n], 1)
        d = (f[1, 0] - f[0, 0]) * (f[2, 1] - f[0, 1]) - (f[2, 0] - f[0, 0]) * (f[1, 1] - f[0, 1])
        if d == 0 or d > 0 and t['state'].get('cull', True) and not flat:
            continue
        u = ((xs - f[0, 0]) * (f[2, 1] - f[0, 1]) - (f[2, 0] - f[0, 0]) * (ys - f[0, 1])) / d
        v = ((f[1, 0] - f[0, 0]) * (ys - f[0, 1]) - (xs - f[0, 0]) * (f[1, 1] - f[0, 1])) / d
        z = p[0, 2] + u * (p[1, 2] - p[0, 2]) + v * (p[2, 2] - p[0, 2])
        ok = (u >= -1e-9) & (v >= -1e-9) & (u + v <= 1 + 1e-9) & (z > zb)
        if not ok.any():
            continue
        l = np.stack([1 - u - v, u, v], -1)[ok]
        T = t['state']
        col = l @ np.array([[sum(q) for q in zip(*M.I.shade_of(t, k, True)[:2])] for k in range(3)])
        A, comb = np.ones(len(col)), T['combine'] or ''
        tex = T['texture'] if T['texture'] and not T['texture'].startswith('?') and not T['texgen'] else None
        if tex:
            tw, th, px = M.assets.texture(tex)
            px = np.array(px, float).reshape(th, tw, 4) / 255
            uv = l @ np.array([[q['uv'][k] * T['tex_scale'][k] / 32 for k in (0, 1)] for q in t['v']])
            U = np.clip(uv[:, 0], 0, tw - .01) if T.get('clamp_s') else uv[:, 0] % tw
            V = np.clip(uv[:, 1], 0, th - .01) if T.get('clamp_t') else uv[:, 1] % th
            q = px[np.minimum(V.astype(int), th - 1), np.minimum(U.astype(int), tw - 1)]
            if t.get('env'):
                col, A = np.array(t['env']) * q[:, :1], q[:, 3]
            elif 'DECAL' in comb:
                col, A = q[:, :3], q[:, 3]
            elif 'BLEND' in comb:
                col = col + (q[:, :3] - col) * q[:, 3:]
            else:
                col = col * q[:, :3]
                if 'RGBA' in comb or 'IA' in comb or 'ALPHA' in (t['layer'] or ''):
                    A = q[:, 3]
        if tex and t.get('see'):
            A = q[:, 3]
        a = np.zeros((n, n, 4))
        a[ok] = np.concatenate([np.clip(col, 0, 1), (A[:, None] > .5) * 1.], 1)
        if T['texgen'] and T['texture'] and not T['texture'].startswith('?'):      # a reflection: its colours by brightness
            px = np.array(M.assets.texture(T['texture'])[2], float).reshape(-1, 4)[:, :3] / 255
            px = px[np.argsort(px.sum(1))]
            a[ok, :3] = px[np.clip((col.mean(1) - .25) / .75 * (len(px) - 1), 0, len(px) - 1).astype(int)]
        put = a[..., 3] > 0
        img[put] = a[put]
        zb[put] = z[put]
    return img


def smaller(img, n):
    k = len(img) // n
    a = img[..., 3].reshape(n, k, n, k).mean((1, 3))
    c = (img[..., :3] * img[..., 3:]).reshape(n, k, n, k, 3).mean((1, 3)) / np.maximum(a, 1e-9)[..., None]
    return c, a


def far(a, b):
    d = a - b
    y = d @ np.array([.3, .59, .11])
    return y * y * 1.6 + 1.6 * ((d[..., 0] - y) ** 2 + (d[..., 2] - y) ** 2)


def runs(c, a, pal, cost):
    """the best few runs of each row: [[(end, colour or None)]]"""
    ids = list(pal)
    P = np.array([pal[i] for i in ids]) / 31
    out = []
    for r in range(len(c)):
        e = np.zeros((len(P) + 1, len(a)))
        e[:-1] = far(c[r][None], P[:, None]) * np.minimum(1, a[r] * 2) + np.maximum(0, .5 - a[r]) * 1.
        e[-1] = np.maximum(0, a[r] - .42) * 1.
        best, back = np.where(np.arange(len(P) + 1) == len(P), 0, cost), []
        for x in range(len(a)):
            if x:
                k = int(best.argmin())
                change = best[k] + cost
                back.append(np.where(best <= change, np.arange(len(best)), k))
                best = np.minimum(best, change)
            best = best + e[:, x]
        k = int(best.argmin())
        line = [k]
        for b in back[::-1]:
            line.append(int(b[line[-1]]))
        out.append([ids[k] if k < len(P) else None for k in line[::-1]])
    return out


def means(p, k):
    c = p[np.argsort(p.sum(1))][np.linspace(len(p) * .03, len(p) * .97, k).astype(int)]
    for _ in range(40):
        a = ((p[:, None] - c[None]) ** 2).sum(2).argmin(1)
        c = np.array([p[a == i].mean(0) if (a == i).any() else c[i] for i in range(k)])
    return c


def drawn(gba, romfile, picture):
    global MODELS
    M = MODELS = MODELS or models.Models(gba, romfile)
    name, tris, yaw, w, h, turns, flat = picture
    P = np.array([q[:3] for t in tris for q in t['p']])
    if name == 'letter':
        i, j = h
        H = 186 * math.tan(math.radians(15)) / 1.5
        W = H * 128 / 92 * .76              # she is at the right: from -.52 of the half width on
        off = -.52 * 1.5 * H * 128 / 92 + W * i + W / 2
        t = [dict(q, p=[p - np.array([off, 0, 0, 0]) for p in q['p']]) for q in tris]
        return name, render(M, t, 0, W / 2, H, -1.5 * H + H * j, flat=False), 2 * W, 4 * H, turns
    if name == 'peach':
        W, tilt, part = h
        a = math.radians(tilt)
        lo, hi = (0, 97) if not tilt else (-60 * math.sin(a), 195 * math.cos(a) / 2 - 30 * math.sin(a))
        H = hi - lo
        return name, render(M, tris, yaw, W, H, lo if part == 'L' else hi, tilt=a, flat=False), W, H, turns
    scale = {'goomba': 1.5, 'box': 2.}.get(name, 1.)
    lo, hi = P.min(0), P.max(0)
    rad = max(abs(P[:, 0]).max(), abs(P[:, 2]).max()) if not flat else abs(P[:, 0]).max()
    low, high = lo[1] - (0 if flat else rad * .1), hi[1] + (0 if flat else rad * .1)
    img = render(M, tris, yaw, rad, high - low, low, flat=flat)
    ys, xs = np.where(img[..., 3] > 0)  # as large as what is in it
    n = len(img)
    hw = max(abs(xs - n / 2 + .5)) + .5
    W, H = hw / (n / 2) * rad, (ys.max() + 1 - ys.min()) / n * (high - low)
    img = render(M, tris, yaw, W, H, high - (ys.max() + 1) / n * (high - low), flat=flat)
    print(name, 'model %.0f..%.0f x %.0f..%.0f' % (lo[0], hi[0], lo[1], hi[1]), 'half %.0f high %.0f' % (W, H))
    return name, img, w or W * scale, h or H * scale, turns


MODELS = None


CACHE = os.path.expanduser('~/sm64sa1/pictures')


def kept(key, make):
    p = CACHE + '/' + key
    if os.path.exists(p):
        return pickle.load(open(p, 'rb'))
    r = make()
    os.makedirs(CACHE, exist_ok=True)
    pickle.dump(r, open(p + '.%d' % os.getpid(), 'wb'))
    os.rename(p + '.%d' % os.getpid(), p)
    return r


def drawn_once(gba, romfile, picture):
    return kept('d' + hashlib.md5(repr([(q['p'], q.get('env'), *([1] if 'see' in q else []), q['face'], q.get('mid'), str(q['state']), [(v['uv'], str(v)) for v in q['v']]) for q in picture[1]] + [picture[0]] + list(picture[2:])).encode()).hexdigest(), lambda: drawn(gba, romfile, picture))


def main():
    gba, romfile, out, palfile = sys.argv[1:5]
    M = models.Models(gba, romfile)
    pictures, trees = [], ('bubbly', 'spiky', 'snow', 'palm')
    for tint in (None, 'red', 'blue'):
        t = corners(M, ('geo', {None: 'yellow_coin_geo', 'red': 'red_coin_geo', 'blue': 'blue_coin_geo'}[tint]))
        pictures.append(('coin', t, 0, 32, 64, 1, True))
    pictures.append(('star', corners(M, ('geo', 'star_geo')), 0, 50, 95, 1, True))
    for t in trees:
        pictures.append((t, corners(M, ('geo', t + '_tree_geo')), 0, None, None, 0, True))
    for actor, geo, name in (('goomba', 'goomba_geo', '0801DA34'), ('bobomb', 'black_bobomb_geo', '080237FC')):
        t = corners(M, ('geo', geo), animation(M.root, actor, name, 8))
        for k in range(8):              # 0: it looks at the camera; each 45 degrees
            pictures.append((actor, t, k * math.pi / 4, None, None, 0, False))
    pictures.append(('sign', corners(M, ('geo', 'wooden_signpost_geo')), 0, None, None, 0, False))
    t = corners(M, ('geo', 'chain_chomp_geo'), animation(M.root, 'chain_chomp', '06025160', 10))        # its mouth is open
    for k in range(8):
        pictures.append(('chomp', t, k * math.pi / 4, None, None, 0, False))
    pictures.append(('ball', corners(M, ('geo', 'metallic_ball_geo')), 0, None, None, 0, True))
    pictures.append(('buddy', corners(M, ('geo', 'bobomb_buddy_geo'), animation(M.root, 'bobomb', '080237FC', 8)), 0, None, None, 0, False))
    for name, frame in (('0500FE18', 8), ('0500C520', 7)):      # the king: walks; lies on his back
        t = corners(M, ('geo', 'king_bobomb_geo'), animation(M.root, 'king_bobomb', name, frame))
        for k in range(8):
            pictures.append(('king', t, k * math.pi / 4, None, None, 0 if k < 5 else 2, False))     # 5, 6, 7 are 3, 2, 1 mirrored
    for k in range(4):                  # the boxes: wing, metal, vanish, all others
        pictures.append(('box', corners(M, ('geo', 'exclamation_box_geo'), case=k), math.pi / 6, None, None, 0, False))
    pictures.append(('1up', corners(M, ('geo', 'mushroom_1up_geo')), 0, None, None, 0, True))
    pictures.append(('heart', corners(M, ('geo', 'heart_geo')), 0, None, None, 1, True))
    for k in (0, 3, 5, 8):
        pictures.append(('blast', corners(M, ('geo', 'explosion_geo'), case=k), 0, None, None, 0, True))
    for n in ('marios_wing_cap_geo', 'marios_metal_cap_geo', 'marios_cap_geo'):
        pictures.append(('cap', corners(M, ('geo', n)), math.pi / 6, None, None, 0, False))
    def look(name, geo, anim, frame):
        try:
            t = corners(M, ('geo', geo) if geo else ('dl', 'pebble_seg3_dl_0301CB00', 'LAYER_ALPHA'), animation(M.root, name, anim, frame) if anim else None, lev={'diamond': 'wdw', 'snowball': 'ccm', 'snowhead': 'ccm'}.get(name, 'bob'), **(dict(case=1) if name == 'flame' else {}))
            if geo == 'mr_i_geo':
                t += corners(M, ('geo', 'mr_i_iris_geo'))
            if name == 'flame':
                for q in t:
                    q['env'] = (1, .2, 0) if 'red' in geo else (.4, .4, 1)
            if name == 'seaweed':           # bhv_seaweed_bundle_init: four, that lean
                def one(frame, pitch, yaw, roll, wide, tall):
                    (sx, sy, sz), (cx, cy, cz) = np.sin(np.array([pitch, yaw, roll]) * math.tau / 65536), np.cos(np.array([pitch, yaw, roll]) * math.tau / 65536)
                    m = np.array([[cy * cz + sx * sy * sz, cx * sz, -sy * cz + sx * cy * sz], [-cy * sz + sx * sy * cz, cx * cz, sy * sz + sx * cy * cz], [cx * sy, -sx, cx * cy]])      # mtxf_rotate_zxy
                    q = corners(M, ('geo', geo), animation(M.root, name, anim, frame))
                    for r in q:
                        r['p'] = [np.array(list((p[:3] * [wide, tall, wide]) @ m) + [1.]) for p in r['p']]
                    return q
                t = one(0, 5500, 14523, 9600, 1, 1) + one(20, 6102, 41800, 0, .8, .9) + one(45, 8700, 40500, 4100, .8, .8) + one(65, 9500, 57236, 0, 1.2, 1.2)
            if name == 'clam_shell':
                for q in t:
                    q['p'] = [np.array([p[0], p[1] * 1.5, p[2], 1.]) for p in q['p']]
            if name == 'whomp lies':        # on its face
                for q in t:
                    q['p'] = [np.array([p[0], p[2] + 100, -p[1] + 200, 1.]) for p in q['p']]
            if not t:
                raise ValueError('nothing')
            return t
        except Exception as e:
            print('no picture of', name, geo, repr(e)[:100])
            return corners(M, ('geo', 'metallic_ball_geo'))
    for ones, foes in ((ONES, FOES), (ONES2, FOES2), (ONES3, FOES3)):
        for name, geo, anim, frame, scale in ones:
            t = look(name, geo, anim, frame)
            pictures.append((name, t, 0, None, None, 0, any(q['face'] for q in t)))
        for name, geo, anim, frame in foes:
            t = look(name, geo, anim, frame)
            for k in range(8):
                pictures.append((name, t, k * math.pi / 4, None, None, 0 if k < 5 else 2, False))
    pictures.append(('bluestar', corners(M, ('geo', 'transparent_star_geo')), 0, 50, 95, 1, True))      # one that he has already
    # 323: a Bob-omb with its eyes shut, from the front, half left, half right; a Swoop that hangs; Lakitu's cloud; a snowman that has fallen over; the wave round what stands in water
    t = corners(M, ('geo', 'black_bobomb_geo'), animation(M.root, 'bobomb', '080237FC', 8), case=1)
    for k in (0, 1, 7):
        pictures.append(('bobomb', t, k * math.pi / 4, None, None, 0, False))
    t = look('swoop', 'swoop_geo', '060070B8', 3)
    for q in t:
        q['p'] = [np.array([-p[0], -p[1], p[2], 1.]) for p in q['p']]
    pictures.append(('swoop hangs', t, 0, None, None, 0, False))
    t = []
    for k, high in enumerate((11, 8, 12, 8, 9)):
        for q in corners(M, ('geo', 'mist_geo')):
            q['p'] = [np.array([p[0] * 2 / 3 + 50 / 3 * math.sin(k * math.tau / 5), p[1] * 2 / 3 + high * 2 / 3, p[2] + 50 / 3 * math.cos(k * math.tau / 5), 1.]) for p in q['p']]
            q['see'] = 1                    # its texture says where it is
            t.append(q)
    pictures.append(('cloud', t, 0, None, None, 0, True))
    t = look('snowman', 'mr_blizzard_geo', '0500CED8', 5)
    for q in t:
        q['p'] = [np.array([p[1] - 85, -p[0] + 60, p[2], 1.]) for p in q['p']]
    pictures.append(('snowman lies', t, 0, None, None, 0, False))
    t = corners(M, ('geo', 'idle_water_wave_geo'))
    for q in t:
        q['see'] = 1
    pictures.append(('wave', t, 0, None, None, 0, False))
    for name, geo, anim, frame, case in FOES4:
        t = corners(M, ('geo', geo), animation(M.root, {'buddy': 'bobomb'}.get(name, name), anim, frame) if anim else None, case=case)
        for k in range(8):
            pictures.append((name, t, k * math.pi / 4, None, None, 0 if k < 5 else 2, False))
    pictures.append(('buddy', corners(M, ('geo', 'bobomb_buddy_geo'), animation(M.root, 'bobomb', '080237FC', 8), case=1), 0, None, None, 0, False))
    for what, env in (('red', (1, .2, 0)), ('blue', (.4, .4, 1))):       # 355: more of the flames' eight
        for k in (3, 5, 7):
            t = corners(M, ('geo', what + '_flame_geo'), case=k)
            for q in t:
                q['env'] = env
            pictures.append(('flame ', t, 0, None, None, 0, True))
    # 361: what flies about (game/bits.inc): splinters of two colours, twice each; stars of five; the sparkle's and a coin's; a white flake, a leaf, a bubble, a splash, a triangle
    small = [('bit', 'dirt_animation_geo', k, turn) for k in (3, 4) for turn in (0, 1)] + [('bit', 'cartoon_star_geo', k, 0) for k in range(5)] + [('bit', 'sparkles_animation_geo', k, 0) for k in (0, 2, 4, 6, 8)]
    small += [('bit', 'sparkles_geo', k, 0) for k in (0, 2, 4, 6)] + [('bit', 'white_particle_geo', 0, 0), ('bit', 'leaves_geo', 0, 0), ('bit', 'bubble_geo', 0, 0)] + [('bit', 'water_splash_geo', k, 0) for k in (0, 2, 4, 6)] + [('bit', 'dirt_animation_geo', 5, 0)] + [('number', 'number_geo', k, 0) for k in range(1, 8)]
    for name, geo, k, turn in small:
        t = corners(M, ('geo', geo), case=k)
        for q in t:
            if geo == 'dirt_animation_geo':     # one triangle, seen from the front
                p = np.array([v[:3] for v in q['p']])
                x = (p[1] - p[0]) / np.linalg.norm(p[1] - p[0])
                z = np.cross(p[1] - p[0], p[2] - p[0])
                y = np.cross(z / np.linalg.norm(z), x)
                q['p'] = [np.array([(v - p.mean(0)) @ x, (v - p.mean(0)) @ y, 0., 1.]) for v in p]
            if geo == 'cartoon_star_geo' and q['state']['light']:      # their light comes from where they face: we see its colour
                q['state'] = dict(q['state'], light=dict(q['state']['light'], amb=q['state']['light']['col']))
            if turn:
                q['p'] = [np.array([-.77 * p[0] - .64 * p[1], .64 * p[0] - .77 * p[1], p[2], 1.]) for p in q['p']]
        pictures.append((name, t, 0, None, None, 0, True))
    pictures.append(('clam open', look('clam_shell', 'clam_shell_geo', '05001654', 0), 0, None, None, 0, False))
    for k, (anim, frame, face, yaw, tilt, wide, part) in enumerate(princess()):
        t = corners(M, ('geo', 'peach_geo_000098'), animation(M.root, 'peach', anim, frame), case=face)
        for q in t:
            q['p'] = [np.array([p[0] / 4, p[1] / 4, p[2] / 4, 1.]) for p in q['p']]
        root = animation(M.root, 'peach', anim, frame)[:3]
        if anim in ('0500E6B4', '0500ED94'):                # she walks: game/ending.c moves her
            for q in t:
                q['p'] = [np.array([p[0] - root[0] / 4, p[1], p[2] - root[2] / 4, 1.]) for p in q['p']]
        pictures.append(('peach', t, math.radians(yaw), None, (wide, tilt, part), 2 if k < 16 and k % 8 > 4 else 0, False))
    for anim, frame in (('06008F7C', 0), ('06008F7C', 13), ('06009310', 0), ('06009310', 13)):
        pictures.append(('toad', corners(M, ('geo', 'toad_geo'), animation(M.root, 'toad', anim, frame)), 0, None, None, 0, False))
    assert len(pictures) == 449, len(pictures)
    for name, geo, anim, frame in FOES5:
        t = look(name, geo, anim, frame)
        for k in range(8):
            pictures.append((name, t, k * math.pi / 4, None, None, 0 if k < 5 else 2, False))
    t = look('lakitu_cameraman', 'lakitu_geo', '060058E0', 0)
    for k in range(8):
        pictures.append(('guide', t, k * math.pi / 4, None, None, 0 if k < 5 else 2, False))
    t = letter(M)
    for j in range(3):
        for i in range(3):
            pictures.append(('letter', t, 0, None, (i, j), 0, False))
    # 530: the eel: bent the other way; its mouth open; in its hole; in the ship, looking up
    for anim, frame, up in (('05010B54', 40, 0), ('0500FBF4', 35, 0), ('0501280C', 35, 0), ('05010B54', 27, 7600)):
        t = look('unagi', 'unagi_geo', anim, frame)
        s, c_ = math.sin(up * math.tau / 65536), math.cos(up * math.tau / 65536)
        for q in t:
            q['p'] = [np.array([p[0], p[1] * c_ + p[2] * s, p[2] * c_ - p[1] * s, 1.]) for p in q['p']]
        for k in range(8):
            pictures.append(('unagi', t, k * math.pi / 4, None, None, 0 if k < 5 else 2, False))
    # 562: Eyerok's left hand: the fist and the open one, each from before, 45 and 90 degrees to either side; its eye shut; asleep; it wakes; and the right hand: these mirrored, then (ONES2) dying, half open
    TWINS.update({575 + i: 562 + i if i < 13 else 203 + i - 13 for i in range(15)})
    for anim, frame, views, case in (('0500E1D8', 0, (0, 1, 2, 7, 6), 0), ('0500FCCC', 0, (0, 1, 2, 7, 6), 0), ('0500FCCC', 0, (0,), 3), ('050116CC', 0, (2,), 0), ('050116CC', 40, (1,), 0)):
        t = corners(M, ('geo', 'eyerok_left_hand_geo'), animation(M.root, 'eyerok', anim, frame), case=case)
        for k in views:
            pictures.append(('eyerok', t, k * math.pi / 4, None, None, 0, False))
    pictures += [('eyerok', t, 0, None, None, 2, False)] * 15
    # 590: Mario in the castle's mirror: tools/mirror.py's 16 poses, 8 each; and Lakitu there. All with left and right changed
    def changed(t):
        for q in t:
            q['p'] = [np.array([-p[0], p[1], p[2], 1.]) for p in q['p']][::-1]
            q['v'] = q['v'][::-1]
        return t
    poses = [corners(M, ('geo', 'mario_geo'), v) for v in json.load(open(os.path.dirname(out) + '/mirror.poses'))]
    for t in poses:
        light = None
        for q in t:                         # a part that sets no light has the last one's
            light = q['state']['light'] or light
            if light and not q['state']['light']:
                q['state'] = dict(q['state'], light=light)
    for t in poses + [look('lakitu_cameraman', 'lakitu_geo', '060058E0', 0)]:
        t = changed(t)
        for k in range(8):
            pictures.append(('mirror', t, k * math.pi / 4, None, None, 0 if k < 5 else 2, False))
    # 726: the whirlpool in four turns of 45 degrees (its texture is there twice); 730: the bubbles of the lava (envfx_bubbles.c), 100 wide and high
    t = corners(M, ('dl', 'whirlpool_seg5_dl_05013CB8', 'LAYER_TRANSPARENT'))
    for q in t:
        q['see'] = 1
    for k in range(4):
        pictures.append(('whirlpool', t, k * math.pi / 4, None, None, 0, False))
    for at in ('02020', '02820', '03020', '03820', '04020', '04820', '05020', '05820'):
        t = corners(M, ('geo', 'bubble_geo'))
        for q in t:
            q['state'] = dict(q['state'], texture='textures/effect/lava_bubble.%s.rgba16.png' % at)
            q['p'] = [np.array([p[0] * 100 / 32, p[1] * 100 / 32, p[2], 1.]) for p in q['p']]
        pictures.append(('lava bubble', t, 0, None, None, 0, True))
    # 738: Bowser's key as it stands there (its roll is -0x4000) and turns; a book that bites: its mouth shut, open
    t = corners(M, ('geo', 'bowser_key_geo'))
    for q in t:
        q['p'] = [np.array([p[1], -p[0], p[2], 1.]) for p in q['p']]
    pictures.append(('key stands', t, 0, None, None, 1, False))
    for frame in (0, 3):
        pictures.append(('book bites', corners(M, ('geo', 'bookend_part_geo'), animation(M.root, 'bookend', '050023F4', frame)), math.pi, None, None, 0, False))
    assert pictures[203][0] == pictures[204][0] == "eyerok" and pictures[202][0] != "eyerok"
    # 741: the white cloud (mist), the smoke that is left behind, early and late: their textures say where they are
    for geo, k, up in (('mist_geo', 0, 0), ('smoke_geo', 1, -32), ('smoke_geo', 4, -32)):
        t = corners(M, ('geo', geo), case=k)
        for q in t:
            q['see'] = 1
            q['p'] = [np.array([p[0], p[1] + up, p[2], 1.]) for p in q['p']]
        pictures.append(('mist' if up == 0 else 'smoke', t, 0, None, None, 0, True))
    # 744: the water's rings, four; the purple marble; boxes that are not there yet, wing, metal, vanish, and the mark that turns in them
    for k in range(4):
        t = corners(M, ('geo', 'wave_trail_geo'), case=k)
        for q in t:
            q['see'] = 1
        pictures.append(('wave', t, 0, None, None, 0, False))
    pictures.append(('marble', corners(M, ('geo', 'purple_marble_geo')), 0, None, None, 0, True))
    for k in range(3):
        pictures.append(('outline', corners(M, ('geo', 'exclamation_box_outline_geo'), case=k), math.pi / 6, None, None, 0, False))
    pictures.append(('mark', corners(M, ('dl', 'exclamation_box_outline_seg8_dl_08025F08', 'LAYER_ALPHA')), 0, None, None, 0, False))
    for k in range(6):          # and a drop that falls in
        t = corners(M, ('geo', 'small_water_splash_geo'), case=k)
        for q in t:
            q['see'] = 1
        pictures.append(('small splash', t, 0, None, None, 0, False))
    pictures.append(('sand', corners(M, ('dl', 'sand_seg3_dl_0302BCD0', 'LAYER_ALPHA')), 0, None, None, 0, True))      # what a whirlwind takes along
    assert len(pictures) == SHAPES - 1, len(pictures)        # and the last: the burnt one's smoke, BLACK
    # where its lowest point is from where the thing is (what stands on the ground: 0), for those that render_actor_flat puts there
    lows = [0] * SHAPES
    placed = {'guide', 'star', 'bluestar', 'heart', '1up', 'ball', 'chomp', 'king', 'unagi', 'eyerok', 'key stands', 'bowling', 'pebble', 'book bites', 'flame ', 'marble', 'outline', 'mark'} | {o[0] for o in ONES + ONES2 + FOES + FOES2 + FOES3 + ONES3 + FOES4 + FOES5} - {'whomp lies', 'mr_i', 'haunted_cage', 'seaweed', 'clam_shell'}
    for k, p in enumerate(pictures):
        if p[0] in placed or p[0] == 'blast':
            low = -103 if p[0] == 'blast' else min(c[1] for q in p[1] for c in q['p'])
            low *= 7 if p[0] in ('flame', 'flame ') else 1
            lows[k] = 0 if abs(low) < 8 else max(-128, round(low / 4))
            if lows[k] and (k < 2 or pictures[k - 1][0] != p[0]):
                print('low', k, p[0], 4 * lows[k])
    done = []
    with multiprocessing.get_context('fork').Pool(4) as pool:      # the mirrored ones are not drawn: they are their twins'
        done = pool.starmap(drawn_once, [(gba, romfile, p) for p in pictures if not p[5] & 2], 4)
    done = iter(done)
    done = [(p[0], None, 0, 0, p[5]) if p[5] & 2 else next(done) for p in pictures]
    for k in range(355, 361):
        done[k] = done[k][:2] + tuple(x * 7 for x in done[k][2:4]) + done[k][4:]
    for k, o in enumerate(ONES):        # how large
        done[64 + k] = done[64 + k][:2] + tuple(x * o[4] for x in done[64 + k][2:4]) + done[64 + k][4:]
    green = np.concatenate([c[(a > .6)] for name, img, *_ in done if name in trees for c, a in [smaller(img, 32)]])
    green = green[(green[:, 1] > green[:, 0] * 1.05) & (green[:, 1] > green[:, 2] * 1.05)]
    G = np.round(means(green, len(GREENS)) * 31).astype(int)
    print('greens', G.tolist())
    pal = {**LAST, **MARIO, **{i: tuple(int(x) for x in g) for i, g in zip(GREENS, G)}}
    # shapes.bin: struct Size for each (game/render.c), then the rows' places: 32, 16 and 16 (each of 8 twice) words for the three sizes, the same for one and its mirror
    index, sizes, looks, count = [], b'', [], []
    alike = [None if q[4] & 2 else (HERE.get(q[0]), hashlib.md5(q[1].tobytes()).hexdigest()) for q in done]       # the same picture twice: its rows once
    alike = [('over', k) if k >= OVER[0] else a for k, a in enumerate(alike)]
    own, first = len(set(alike) - {None}) - (OVER[1] - OVER[0]), {}
    parts, starts, seens = [bytearray() for _ in range(PARTS + 1)], [8 * SHAPES + 112 * own] + [2] * (PARTS - 1) + [112 * (OVER[1] - OVER[0])], [{} for _ in range(PARTS + 1)]    # no row is at 0
    part = 0
    for number, (name, img, w, h, turns) in enumerate(done):
        if starts[part] + len(parts[part]) > 61000:
            part += 1
        usual, part = part, PARTS if number >= OVER[0] else HERE.get(name, part)
        data, at0, seen = parts[part], starts[part], seens[part]
        if turns & 2:                   # the one it is the mirror of
            twin = TWINS[number] if number in TWINS else number - 2 * (number - (35 if number < 64 else 80 if number < 314 else 314 if number < 395 else 395 if number < 449 else 449 if number < 530 else 530 if number < 590 else 590) & 7) + 8
            sizes += sizes[8 * twin:8 * twin + 4] + bytes([sizes[8 * twin + 4] & 252 | turns]) + sizes[8 * twin + 5:8 * twin + 8]
            looks += looks[3 * twin:3 * twin + 3]
            count += count[3 * twin:3 * twin + 3]
            part = usual
            continue
        if alike[number] in first:
            twin = first[alike[number]]
            sizes += struct.pack('<2HBb', round(w * 5 / 6), round(h * 20 / 21), sizes[8 * twin + 4] & 252 | turns, lows[number]) + sizes[8 * twin + 6:8 * twin + 8]
            looks += looks[3 * twin:3 * twin + 3]
            count += count[3 * twin:3 * twin + 3]
            part = usual
            continue
        first[alike[number]] = number
        words = []
        for n, cost in ((32, RUN * 2), (16, RUN * 2.5), (8, RUN * 3)):
            cost *= {'sign': 2, 'buddy': 3, 'chomp': 1.5, 'king': 2.5, 'box': 2.5, 'blast': 2.5, 'cap': 2, 'peach': .6, 'letter': .4, 'guide': .6, 'unagi': 1.6, 'eyerok': 1.6, 'mirror': 3, 'book bites': .5}.get(name, 1)      # each run costs time: these are large, or two stand where he begins
            if name == 'coin' and n < 32:
                cost *= 2.5
            c, a = smaller(img, n)
            if number >= 64:
                cost *= 1.7
            own_pal = {**pal, **PINKS} if name in ('peach', 'letter') else pal
            key = hashlib.md5(repr((c.tobytes(), a.tobytes(), cost, sorted(own_pal.items()))).encode()).hexdigest()
            lines = kept(key, lambda: runs(c, a, own_pal, cost))
            looks.append((name, img, lines))
            k = 0
            for line in lines:
                x = 0
                while x < n and line[x] is None:
                    x += 1
                if x == n:
                    words += [0] * TWICE[n]
                    continue
                end = max(i for i in range(n) if line[i] is not None) + 1
                rec = [x * 32 // n - 16]
                while x < end:
                    y = x
                    while y < end and line[y] == line[x]:
                        y += 1
                    rec += [1 if line[x] is None else line[x], y * 32 // n - 16]
                    x = y
                    k += 1
                rec = bytes(v & 255 for v in rec) + b'\0'
                if rec not in seen:
                    seen[rec] = len(seen)
                    data += rec
                words += [(part, rec)] * TWICE[n]
            count.append(k / n)
        index.append(words)
        sizes += struct.pack('<2HBbH', round(w * 5 / 6), round(h * 20 / 21), turns | 4 * part, lows[number], 112 * (number - OVER[0]) if part == PARTS else 8 * SHAPES + 112 * (len(index) - 1))
        part = usual
    # the last: burn_smoke, 100 wide: the usual smoke in black. Its rows are at the same places, in a block of their own (shapes.9)
    black = 742
    old = struct.unpack_from('<2HBbH', sizes, 8 * black)
    sizes += struct.pack('<2HBbH', round(50 * 5 / 6), round(100 * 20 / 21), 4 * PARTS + 4, 0, old[4])
    looks += looks[3 * black:3 * black + 3]
    count += count[3 * black:3 * black + 3]
    done.append(done[black])
    assert len(index) == own + OVER[1] - OVER[0] and len(sizes) == 8 * SHAPES, (len(index), own, len(sizes), 8 * SHAPES, len(done))
    was = sum(map(len, parts))          # a row that is another one's end is there once
    for part in range(PARTS + 1):
        parts[part], ends = bytearray(), {}
        burnt = {w[1] for w in index[(old[4] - 8 * SHAPES) // 112] if w and w[0] == part}
        for rec in sorted(seens[part], key=lambda r: (r not in burnt, -len(r), seens[part][r])):
            if rec not in ends:
                for k in range(0, len(rec) - 1, 2):
                    ends.setdefault(rec[k:], starts[part] + len(parts[part]) + k)
                parts[part] += rec
        seens[part] = ends
        if burnt:                       # together, and once more in black
            dark = min(pal, key=lambda i: sum(pal[i]))
            a, b = min(ends[r] for r in burnt), max(ends[r] + len(r) for r in burnt)
            q = bytearray(parts[part][a - starts[part]:b - starts[part]])
            for r in burnt:
                for k in range(1, len(r) - 1, 2):
                    if r[k] != 1:
                        q[ends[r] + k - a] = dark
            assert a == 2           # game/render.c: ROM_SHAPESBLACK_ - 2
            open(out[:-3] + '9', 'wb').write(q)
            print('black: %d bytes from %d on, colour %d' % (len(q), a, dark))
    print('rows: %d bytes, were %d' % (sum(map(len, parts)), was))
    index = [struct.pack('<56H', *[seens[w[0]][w[1]] if w else 0 for w in words]) for words in index]
    open(out, 'wb').write(sizes + b''.join(index[:own]) + parts[0])
    open(out[:-3] + '8', 'wb').write(b''.join(index[own:]) + parts[PARTS])
    for i in range(1, PARTS):
        open(out[:-3] + str(i), 'wb').write(bytes(2) + parts[i])
    assert all(s + len(p) < 65536 for s, p in zip(starts, parts))
    open(palfile, 'wb').write(b''.join(struct.pack('<2H', i, g[0] | g[1] << 5 | g[2] << 10) for i, g in sorted(pal.items())))
    print('%d bytes; runs a row, near middle far: %s' % (sum(s + len(p) for s, p in zip(starts, parts)), ' '.join('%.1f/%.1f/%.1f' % tuple(count[3 * i:3 * i + 3]) for i in range(SHAPES))))
    if len(sys.argv) > 5:
        from PIL import Image
        S = 96
        sheet = np.full(((SHAPES + 11) // 12 * 4 * S, 12 * S, 3), 110, np.uint8)
        for i in range(SHAPES):
            top, left = i // 12 * 4 * S, i % 12 * S
            c, a = smaller(looks[3 * i][1], 32)
            big = np.where(a[..., None] > .5, c * 255, 110).repeat(3, 0).repeat(3, 1)
            sheet[top:top + S, left:left + S] = big
            for j, n in enumerate((32, 16, 8)):
                q = np.array([[(110,) * 3 if v is None else tuple(min(255, int(x * 8.23)) for x in {**pal, **PINKS}[v]) for v in line] for line in looks[3 * i + j][2]])
                sheet[top + (j + 1) * S:top + (j + 2) * S, left:left + S] = q.repeat(S // n, 0).repeat(S // n, 1)
        Image.fromarray(sheet).save(sys.argv[5])


if __name__ == '__main__':
    main()
