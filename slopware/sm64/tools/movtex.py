"""The decomp's moving textures (src/game/moving_texture.c): lava, quicksand, waterfalls, and the water boxes' surfaces, standing still.
For tools/import_world.py and tools/reference.py. All is read from the decomp."""
import glob
import math
import os
import re

TEX = dict(TEXTURE_WATER='texture_waterbox_water', TEXTURE_MIST='texture_waterbox_mist', TEXTURE_JRB_WATER='texture_waterbox_jrb_water', TEXTURE_LAVA='texture_waterbox_lava',
           TEX_QUICKSAND_SSL='ssl_quicksand', TEX_PYRAMID_SAND_SSL='ssl_pyramid_sand')


def read(p):
    return re.sub(r'//.*|/\*.*?\*/', '', open(p, encoding='utf8', errors='replace').read())


def path_of(decomp, tex):
    for f in (decomp + '/bin/segment2.c', decomp + '/levels/ssl/texture.inc.c'):
        m = re.search(TEX[tex] + r'\[\]\s*=\s*\{\s*#include "([^"]*)\.inc\.c"', read(f))
        if m:
            return m.group(1) + '.png'
    if tex == 'TEX_QUICKSAND_SSL':          # named by its place
        return re.search(r'ssl_quicksand\[\]\s*=\s*\{\s*#include "([^"]*)\.inc\.c"', read(decomp + '/levels/ssl/areas/2/4/model.inc.c')).group(1) + '.png'
    raise KeyError(tex)


def ids(decomp):
    """the header's numbers by name"""
    d = {}
    for m in re.finditer(r'#define (\w*MOVTEX\w*)\s+\(([^)]*)\)', read(decomp + '/src/game/moving_texture.h')):
        d[m.group(1)] = eval(m.group(2), {}, dict(d))
    return d


def called(decomp, lev, area, how):
    s = read('%s/levels/%s/areas/%d/geo.inc.c' % (decomp, lev, area))
    return sorted({int(a, 0) for a in re.findall(r'GEO_ASM\(\s*(\w+),\s*%s\)' % how, s)})


def sources(decomp, lev):
    return '\n'.join(read(p) for p in sorted(glob.glob('%s/levels/%s/areas/*/movtext.inc.c' % (decomp, lev)) + glob.glob('%s/levels/%s/movtext.inc.c' % (decomp, lev))))


def triangles(decomp, lev, area):
    """as n64gfx.level_triangles'"""
    out, num, c, own = [], ids(decomp), read(decomp + '/src/game/moving_texture.c'), sources(decomp, lev)
    for list_, how, size in (('gMovtexNonColored', 'geo_movtex_draw_nocolor', 5), ('gMovtexColored', 'geo_movtex_draw_colored', 8)):
        want = called(decomp, lev, area, how)
        table = re.search(r'struct MovtexObject %s\[\] = \{(.*?)\n\};' % list_, c, re.S).group(1)
        for e in re.findall(r'\{([^{}]*)\}', table):
            f = [x.strip() for x in e.split(',')]
            if f[0] not in num or num[f[0]] not in want:
                continue
            v = re.search(re.escape(f[3]) + r'\[\]\s*=\s*\{(.*?)\n\};', own, re.S).group(1)
            v = [int(x, 0) for m in re.findall(r'MOV_TEX_(?:SPD|TRIS|ROT_TRIS)\(([^)]*)\)', v) for x in m.split(',')][1:]
            dl = re.search(re.escape(f[6]) + r'\[\]\s*=\s*\{(.*?)\n\};', own, re.S).group(1)
            alpha, path, corner = int(f[10], 0), path_of(decomp, f[1]), []
            for i in range(int(f[2])):
                a = v[i * size:i * size + size]
                s, t = (0, 0) if i == 0 else a[-2:]
                corner.append(dict(pos=a[:3], uv=[s * 1024, t * 1024], c=[255, 255, 255, alpha] if size == 5 else [225, 225, 225, alpha]))
            state = dict(cull=True, texture=path, texgen=False, tex_scale=(1, 1), combine='G_CC_MODULATERGB', lighting=False, light=None, clamp_s=0, clamp_t=0)
            for a in re.findall(r'gsSP([12])Triangles?\(([^)]*)\)', dl):
                q = [int(x, 0) for x in a[1].split(',')]
                for k in range(int(a[0])):
                    for t in smaller([corner[i] for i in q[4 * k:4 * k + 3]]):
                        out.append(dict(v=t, layer=f[11], state=state, mov=True))
    return out


def smaller(v, most=2100):
    """a triangle in pieces that can be put in order with what stands in it"""
    if max(math.dist(v[i]['pos'], v[(i + 1) % 3]['pos']) for i in range(3)) <= most * 1.5:
        return [v]
    m = [dict(pos=[(a + b) // 2 for a, b in zip(v[i]['pos'], v[(i + 1) % 3]['pos'])], uv=[(a + b) / 2 for a, b in zip(v[i]['uv'], v[(i + 1) % 3]['uv'])], c=v[0]['c']) for i in range(3)]
    return [t for q in ([v[0], m[0], m[2]], [m[0], v[1], m[1]], [m[2], m[1], v[2]], [m[0], m[1], m[2]]) for t in smaller(q, most)]


def boxes(decomp, lev, area):
    """x0, z0, x1, z1, y, texture or None, alpha, (x, z) -> u, v in periods for each water box"""
    num, own, c, res = ids(decomp), sources(decomp, lev), read(decomp + '/src/game/moving_texture.c'), []
    want, quads = called(decomp, lev, area, 'geo_movtex_draw_water_regions'), {}
    for m in re.finditer(r'case (\w+):\s*return (\w+);', c):
        if num.get(m.group(1)) not in want or 'MIST' in m.group(1):
            continue
        t = re.search(re.escape(m.group(2)) + r'\[\]\s*=\s*\{(.*?)\n\};', own, re.S)
        for i, name in re.findall(r'\{\s*(\d+)\s*,\s*(\w+)\s*\}', t.group(1)) if t else []:
            d = re.search(re.escape(name) + r'\[\]\s*=\s*\{(.*?)\n\};', own, re.S).group(1)
            quads.setdefault(int(i), []).extend(q for q in d.split('MOV_TEX_END') if 'DEFINE' in q)
    for box in re.findall(r'COL_WATER_BOX\(([^)]*)\)', read('%s/levels/%s/areas/%d/collision.inc.c' % (decomp, lev, area))):
        k, x0, z0, x1, z1, y = (int(v) for v in box.split(','))
        if k >= 50:
            continue
        for d in quads.get(k, []):          # the original draws these, not the box
            get = lambda n: re.search(r'MOV_TEX_%s\(\s*([^)]*?)\s*\)' % n, d).group(1)
            p = [[float(v) for v in q.split(',')] for q in re.findall(r'MOV_TEX_4_BOX_TRIS\(([^)]*)\)', d)]
            scale = float(re.findall(r'MOV_TEX_ROT_S\w+\(\s*(\d+)', d)[1])
            way = -1 if 'COUNTER' in get('ROT') else 1
            uv = [[scale * math.sin(a), scale * math.cos(a)] for a in (0, way * math.pi / 2, math.pi, -way * math.pi / 2)]

            def where(x, z, p=p, uv=uv):    # the corners 0, 1, 3 make the plane
                a, b = (p[1][0] - p[0][0], p[1][1] - p[0][1]), (p[3][0] - p[0][0], p[3][1] - p[0][1])
                e = a[0] * b[1] - a[1] * b[0]
                x, z = x - p[0][0], z - p[0][1]
                s, t = (x * b[1] - z * b[0]) / e, (z * a[0] - x * a[1]) / e
                return [uv[0][i] + s * (uv[1][i] - uv[0][i]) + t * (uv[3][i] - uv[0][i]) for i in (0, 1)]
            xs, zs = [int(q[0]) for q in p], [int(q[1]) for q in p]
            if len(set(xs)) > 2 or len(set(zs)) > 2:
                print('%s: water that is no rectangle' % lev, p)
            res.append((min(xs), min(zs), max(xs), max(zs), y, path_of(decomp, get('DEFINE')), int(get('ALPHA'), 0) / 255, where))
    return res


if __name__ == '__main__':
    d = os.path.expanduser('~/sm64sa1/gba/sm64')
    for l in open(os.path.dirname(os.path.abspath(__file__)) + '/levels.txt'):
        if l[0] != '#':
            n = l.split()[0]
            a = (n[:-1], int(n[-1])) if n[-1] in '234' and os.path.isdir('%s/levels/%s' % (d, n[:-1])) else (n, 1)
            t, b = triangles(d, *a), boxes(d, *a)
            if t or b:
                print(n, len(t), 'triangles', sorted({x['state']['texture'] for x in t}), [(q[:5], q[5] and q[5].split('/')[-1], round(q[6], 2), [round(v, 2) for v in q[7](q[2], q[3])] if q[7] else None) for q in b])
