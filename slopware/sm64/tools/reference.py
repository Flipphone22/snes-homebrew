#!/usr/bin/env python3
"""reference.py GBA ROM SCENES TAG OUT.png LEVEL:FRAME...: how a view should look: the level with its whole textures, the original's shading, a
depth buffer and right perspective, at 4 x the game's points and averaged; beside the PC's picture of the same frame (test/view.sh TAG, its .pic
and .log) and how far that is off. TAG a,b: several builds, each against the reference from its own camera.
Mario and what moves are not in it: where the game shows Mario nothing is counted. What it makes comes from your ROM: keep it to yourself."""
import math
import os
import pickle
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

gba, romfile, scenes, tags, out = sys.argv[1:6]
sys.path.insert(0, gba + '/tools')
import import_rom as I  # noqa: E402
import n64gfx  # noqa: E402
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import skies  # noqa: E402
import movtex  # noqa: E402

NAMES = ("bob wf ccm bitdw castle_grounds sl jrb lll thi wdw castle_courtyard bits castle_inside castle_inside2 castle_inside3 bbh hmc ssl ssl2 ssl3 ttm ttc rr "
         "ddd ddd2 bitfs bowser_1 bowser_2 bowser_3 pss totwc cotmc vcutm wmotr sa ccm2 jrb2 lll2 sl2 thi2 thi3 ttm2 ttm3 ttm4 wdw2").split()
W, H, S = 128, 92, 4
decomp = gba + '/sm64'
H64 = os.path.expanduser('~/sm64sa1')


def triangles(name, assets):
    """position 3 x 3, uv 3 x 2 in texels, shade 3 x 3, texture or None, kind of combiner, cull, clamp, layer"""
    cache = '%s/reference2.%s' % (H64, name)
    if os.path.exists(cache):
        return pickle.load(open(cache, 'rb'))
    lev, area = name, 1
    if name[-1] in '234' and os.path.isdir('%s/levels/%s' % (decomp, name[:-1])):
        lev, area = name[:-1], int(name[-1])
    # what import_world.py changes in n64gfx
    src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'import_world.py')).read()
    a, b = src.index('# Objects that the decomp shows by code'), src.index('def area_of')
    exec(compile(src[a:b], 'import_world', 'exec'), dict(n64gfx=n64gfx, I=I))
    res = []
    for t in n64gfx.level_triangles(decomp, lev, area) + movtex.triangles(decomp, lev, area) + pickle.load(open('%s/%s.scene' % (scenes, name), 'rb'))['tris']:
        if any(v is None for v in t['v']):
            continue
        p = [[float(x) for x in v['pos']] for v in t['v']]
        if I.face_normal(p) is None:
            continue
        if 'plain' in t:
            res.append((p, None, [t['plain']] * 3, None, '', not t['double'], (0, 0), 'LAYER_OPAQUE', 1.))
            continue
        st = t['state']
        shade = [[sum(q) for q in zip(*I.shade_of(t, k, True)[:2])] for k in range(3)]
        tex = st['texture'] if st['texture'] and not st['texture'].startswith('?') and not st['texgen'] else None
        uv = [[v['uv'][c] * st['tex_scale'][c] / 32 for c in (0, 1)] for v in t['v']] if tex else None
        alpha = 1.
        if not st['lighting'] and 'TRANSPARENT' in (t['layer'] or ''):
            alpha = sum(v['c'][3] for v in t['v']) / 765.
        res.append((p, uv, shade, tex, st['combine'] or '', st.get('cull', True), (st.get('clamp_s') or 0, st.get('clamp_t') or 0), t['layer'] or '', alpha))
    for x0, z0, x1, z1, y, path, alpha, where in movtex.boxes(decomp, lev, area):
        q, (w, h, _) = [(x0, y, z0), (x0, y, z1), (x1, y, z1), (x1, y, z0)], assets.texture(path)
        for c in ((0, 1, 2), (0, 2, 3)):
            res.append(([list(map(float, q[i])) for i in c], [[a * b for a, b in zip(where(q[i][0], q[i][2]), (w, h))] for i in c], [[1.] * 3] * 3, path, 'MODULATERGB', False, (0, 0), 'LAYER_TRANSPARENT', alpha))
    pickle.dump(res, open(cache, 'wb'))
    return res


def picture(name, view):
    rom, _ = I.normalize_rom(open(romfile, 'rb').read())
    assets = I.Assets(rom, I.identify(rom, decomp)[0], decomp)
    X, Y, Z, yaw, pitch = view
    a, b = yaw * math.pi / 32768, pitch * math.pi / 32768
    w, h = W * S, H * S
    hor = 46 - 122 * math.tan(b)
    k = skies.of_area(decomp, name)
    if k > 10:
        img = np.full((h, w, 3), 0.) if k == 11 else np.tile([24 / 31, 1., 1.], (h, w, 1))
    else:                                   # the box as the original shows it, where the console has it: tools/skies.py
        q, _ = skies.part(skies.box(assets, skies.NAMES[k - 1]))
        y = np.clip(124 + ((np.arange(h) + .5) / S - hor) * skies.T / 92 - .5, 0, 246.99)
        x = ((np.arange(w) + .5) / S - (yaw & 65535) * 640 / 65536) * skies.T / 128 - .5
        y0, x0 = np.floor(y).astype(int), np.floor(x).astype(int)
        fy, fx = (y - y0)[:, None, None], (x - x0)[None, :, None]
        img = sum(q[y0 + i][:, (x0 + j) % skies.T] * (fy if i else 1 - fy) * (fx if j else 1 - fx) for i in (0, 1) for j in (0, 1))
    zb = np.full((h, w), 1e9)
    tris = triangles(name, assets)
    tris = sorted(tris, key=lambda t: ('TRANSPARENT' in t[7], 'DECAL' in t[7] or 'INTER' in t[7]))
    M = np.array([[math.cos(a) / 1.2, 0, -math.sin(a) / 1.2], [-math.sin(a) * math.sin(b) / 1.05, math.cos(b) / 1.05, -math.cos(a) * math.sin(b) / 1.05],
                  [-math.sin(a) * math.cos(b), -math.sin(b), -math.cos(a) * math.cos(b)]])
    texs = {}
    for p, uv, shade, tex, comb, cull, clamp, layer, alpha in tris:
        c = (np.array(p) - [X, Y, Z]) @ M.T
        if (c[:, 2] < 4).all():
            continue
        n = np.cross(c[1] - c[0], c[2] - c[0])
        d = n @ c[0]
        if d == 0:
            continue
        if cull and d < 0:
            continue
        # screen box after cutting at the near plane
        q = []
        for j in range(3):
            e, f = c[j], c[(j + 1) % 3]
            if e[2] >= 4:
                q.append(e)
            if (e[2] >= 4) != (f[2] >= 4):
                q.append(e + (f - e) * (4 - e[2]) / (f[2] - e[2]))
        q = np.array(q)
        sx, sy = 64 + 128 * q[:, 0] / q[:, 2], 46 - 128 * q[:, 1] / q[:, 2]
        x0, x1 = max(0, int(sx.min() * S) - 1), min(w, int(sx.max() * S) + 2)
        y0, y1 = max(0, int(sy.min() * S) - 1), min(h, int(sy.max() * S) + 2)
        if x0 >= x1 or y0 >= y1:
            continue
        gx, gy = np.meshgrid((np.arange(x0, x1) + .5) / S, (np.arange(y0, y1) + .5) / S)
        r = np.stack([(gx - 64) / 128, (46 - gy) / 128, np.ones_like(gx)], -1)
        try:
            inv = np.linalg.inv(c.T)
        except np.linalg.LinAlgError:
            continue
        l = r @ inv.T                   # r = sum l_i c_i: inside where all are >= 0; depth 1 / sum
        s = l.sum(-1)
        with np.errstate(divide='ignore', invalid='ignore'):
            z = 1 / s
            l = l / s[..., None]
        decal = 'DECAL' in layer
        ok = (l >= -1e-6).all(-1) & (s > 0) & (z > 4) & (z < 20000) & (z <= zb[y0:y1, x0:x1] * (1.004 if decal else 1))
        if not ok.any():
            continue
        sh = l[ok] @ np.array(shade)
        A = np.full(len(sh), 1.)
        if tex:
            if tex not in texs:
                tw, th, px = assets.texture(tex)
                texs[tex] = [np.array(px, float).reshape(th, tw, 4) / 255]
                while min(texs[tex][-1].shape[:2]) >= 2:
                    t = texs[tex][-1]
                    texs[tex].append((t[::2, ::2] + t[1::2, ::2] + t[::2, 1::2] + t[1::2, 1::2]) / 4)
            mips = texs[tex]
            th, tw = mips[0].shape[:2]
            U = np.array(uv)
            t = l[ok] @ U
            # texels a point: from the triangle's size
            e = max(np.linalg.norm(U[1] - U[0]) / max(np.linalg.norm(c[1] - c[0]), 1e-6), np.linalg.norm(U[2] - U[0]) / max(np.linalg.norm(c[2] - c[0]), 1e-6))
            lev = np.clip(np.log2(np.maximum(e * z[ok] / 128 / S, 1e-6)) + .5, 0, len(mips) - 1).astype(int)
            col = np.zeros((len(t), 4))
            for m in np.unique(lev):
                k = lev == m
                im = mips[m]
                mh, mw = im.shape[:2]
                u, v = t[k, 0] / tw, t[k, 1] / th
                if clamp[0]:
                    u = np.clip(u, 0, .9999)
                if clamp[1]:
                    v = np.clip(v, 0, .9999)
                col[k] = im[(np.floor(v * mh).astype(int)) % mh, (np.floor(u * mw).astype(int)) % mw]
            if 'SHADE' in comb and 'MODULATE' not in comb and 'BLEND' not in comb:
                pass
            elif 'DECAL' in comb:
                sh, A = col[:, :3], col[:, 3]
            elif 'BLEND' in comb:
                sh = sh + (col[:, :3] - sh) * col[:, 3:]
            else:
                sh = sh * col[:, :3]
                if 'RGBA' in comb or 'IA' in comb or layer == 'LAYER_ALPHA':
                    A = col[:, 3]
        A = A * alpha
        if layer == 'LAYER_ALPHA':
            A = (A > .5) * 1.
        part, zp = img[y0:y1, x0:x1], zb[y0:y1, x0:x1]
        part[ok] = part[ok] * (1 - A[:, None]) + np.clip(sh, 0, 1) * A[:, None]
        zz = zp[ok]
        zz[A > .5] = z[ok][A > .5]
        zp[ok] = zz
    return img.reshape(H, S, W, S, 3).mean((1, 3))


def one(job):
    tag, spec = job
    l, f = map(int, spec.split(':'))
    row = open('%s/view%s%d.log' % (H64, tag, l)).read().split('\n')[f].split()
    x, y, z = (int(v) for v in row[2:5])
    yaw, pitch = (int(v, 16) if set(v) <= set('0123456789abcdef') else int(v) for v in row[5:7])
    if pitch >= 32768:
        pitch -= 65536
    pic = np.frombuffer(open('%s/view%s%d.pic' % (H64, tag, l), 'rb').read()[f * W * H:(f + 1) * W * H], np.uint8).reshape(H, W)
    p = '%s/%s/%s.' % (H64, os.environ.get('PALS' + tag.replace('-', '_'), 'data'), NAMES[l])
    pal = np.frombuffer(open(p + ('skypal' if os.path.exists(p + 'skypal') else 'pal'), 'rb').read()[:512], '<u2')
    rgb = np.stack([pal & 31, pal >> 5 & 31, pal >> 10 & 31], -1)[pic] / 31.
    ref = picture(NAMES[l], (x, y, z, yaw, pitch))
    if os.environ.get('CONSOLE'):       # the console's screen instead (test/console.py), icons and sky included
        from PIL import Image
        rgb = np.array(Image.open('%s/%s-%d-%d.png' % (os.environ['CONSOLE'], tag or 'now', l, f)).convert('RGB')).reshape(H, 2, W, 2, 3).mean((1, 3)) / 255.
    mask = ~((pic >= 192) & (pic < 224))
    d = np.sqrt((((rgb - ref) * 255) ** 2).sum(-1))
    return tag, spec, rgb, ref, d[mask].mean()


if __name__ == '__main__':
    from PIL import Image, ImageDraw
    tags, specs = tags.split(','), sys.argv[6:]
    with ProcessPoolExecutor(14) as ex:
        res = {(t, s): r for t, s, *r in ex.map(one, [(t, s) for t in tags for s in specs])}
    Z, cols = int(os.environ.get('ZOOM', 2)), int(os.environ.get('COLS', 2))
    n = len(tags) + 1
    sheet = Image.new('RGB', (cols * (n * (W * Z + 2) + 8), ((len(specs) + cols - 1) // cols) * (H * Z + 14)))
    dr = ImageDraw.Draw(sheet)
    for i, s in enumerate(specs):
        X, Y = i % cols * (n * (W * Z + 2) + 8), i // cols * (H * Z + 14)
        for j, t in enumerate(tags + ['ref']):
            r = res[(tags[-1] if t == 'ref' else t, s)]
            im = np.clip((r[1] if t == 'ref' else r[0]) * 255, 0, 255).astype(np.uint8)
            sheet.paste(Image.fromarray(im).resize((W * Z, H * Z), 0), (X + j * (W * Z + 2), Y + 12))
            dr.text((X + j * (W * Z + 2) + 2, Y), 'reference' if t == 'ref' else '%s %s %s: %.1f off' % (NAMES[int(s.split(':')[0])], s, t or 'now', r[2]), fill=(255, 255, 0))
        print(s, NAMES[int(s.split(':')[0])], ' '.join('%.1f' % res[(t, s)][2] for t in tags))
    print('mean', ' '.join('%.2f' % np.mean([res[(t, s)][2] for s in specs]) for t in tags))
    sheet.save(out)
