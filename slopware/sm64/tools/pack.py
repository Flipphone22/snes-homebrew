#!/usr/bin/env python3
"""pack.py DATADIR rommap.h list.txt data.ld image: places the cartridge's data in 8 MB"""
import glob
import os
import re
import struct
import sys

d, header, listing, ld, image = sys.argv[1:6]
items = []


def add(name, path, align=2, cross=False):
    items.append((name, d + '/' + path, 2 if {path, path.split('.')[0]} & set(os.environ.get('SKIP', '').split()) else os.path.getsize(d + '/' + path), align, cross))   # SKIP: for tests of the others


SKY = open(d + '/skies.pal', 'rb').read()             # tools/skies.py
SKIES = [int(x) for x in open(d + '/skies.txt').read().split()]
LEVELS = [l.split()[0] for l in open(os.path.dirname(os.path.abspath(__file__)) + '/levels.txt') if l[0] != '#']
KINDS = 'GRIDF GRIDW CELLS LIST LISTW OBJS MAPS POLYS SURF SURFW'.split()      # in RAM if there was room: tools/squeeze.c
ITEMS, TEXTURES, COUNTS = [], [], []
DEEP = dict(q.split() for q in open(d + '/deep.txt'))        # tools/import_world.py: the lava's colour, below the horizon
CUTPAL = open(d + '/shapes.pal', 'rb').read()
from cutouts import PINKS  # noqa: E402
for i, l in enumerate(LEVELS):
    add('PACK%d' % i, l + '.pack')
    ITEMS.append(struct.unpack('<10I', open(d + '/' + l + '.items', 'rb').read()))
    for k, n in enumerate(KINDS):
        if not ITEMS[i][k]:
            add('%s%d' % (n, i), l + '.' + n.lower())
    b = open(d + '/' + l + '.water', 'rb').read()       # how many boxes, then they
    open(d + '/' + l + '.wet', 'wb').write(b[:2 + 12 * b[0]])
    add('WATER%d' % i, l + '.wet')
    add('PVS%d' % i, l + '.pvs', 2, True)
    p = open(d + '/' + l + '.pal', 'rb').read()
    p = bytearray(p[:448] + SKY[32 * SKIES[i] - 32:32 * SKIES[i]] + p[480:])
    if int(SKIES[i]) == 11 and l != 'bowser_3':     # indoors: what shows through a crack is like the ground, but dark; not black
        g = struct.unpack_from('<H', p, 2 * struct.unpack_from('<H', p, 512)[0])[0]
        p[448:480] = struct.pack('<H', sum((g >> s & 31) * 2 // 5 << s for s in (0, 5, 10))) * 16
    for j in range(0, len(CUTPAL), 4):      # tools/cutouts.py
        p[2 * CUTPAL[j]:2 * CUTPAL[j] + 2] = CUTPAL[j + 2:j + 4]
    if l == 'castle_grounds':
        assert p[376:384] == bytes(8), 'Peach has no colours'
        for j, c in PINKS.items():
            p[2 * j:2 * j + 2] = struct.pack('<H', c[0] | c[1] << 5 | c[2] << 10)
    if int(DEEP[l]) >= 0:
        p[480:482] = struct.pack('<H', int(DEEP[l]))
    open(d + '/' + l + '.skypal', 'wb').write(p)
    add('PAL%d' % i, l + '.skypal')
    t = open(d + '/' + l + '.textures').read().split()
    TEXTURES.append(t[0])
    COUNTS.append(t[1:])
add('ANIMS', 'anims.bin', 2, True)
add('CODES', 'codes.bin')
add('ZTABLE', 'ztable.bin', 0x8000)
TEXTURE_PACKS = len(glob.glob(d + '/textures*.pack'))      # test/world.sh: 64 in each
at = []
for i in range(TEXTURE_PACKS):
    add('TEXTURES%d_' % i, 'textures%d.pack' % i)
    b, o = open(d + '/textures%d.pack' % i, 'rb').read(), 0
    while b[o + 2]:
        at.append(o)
        o += 6 + struct.unpack_from('<H', b, o + 4)[0]
open(d + '/textures.at', 'wb').write(struct.pack('<%dH' % len(at), *at))
add('TEXTUREAT', 'textures.at')
add('SHAPES', 'shapes.bin')
for i in (1, 2, 3):
    add('SHAPES%d_' % i, 'shapes.%d' % i)
add('SHAPESOVER_', 'shapes.8')            # tools/cutouts.py: OVER
add('SHAPESBLACK_', 'shapes.9')           # and the last
add('HERE19', 'shapes.4')               # with level 19, Eyerok's room
add('HERE23', 'shapes.7')               # with level 23, the whirlpool
add('HERE13', 'shapes.6')               # with level 13, the mirror's
add('MIRROR13', 'mirror.bin')           # tools/mirror.py
add('HERE4', 'shapes.5')               # with level 4, the castle grounds: tools/cutouts.py, HERE
import lz
open(d + '/icons.lz', 'wb').write(lz.pack(open(d + '/icons.bin', 'rb').read()))
add('ICONS', 'icons.lz')
add('WIPES', 'wipes.bin')          # tools/wipes.py
for i in range(10):         # tools/crunch.c
    add('SKIES%d_' % i, 'sky%d.pack' % i)
DEMOS = (26, 1, 2, 15, 6, 16, 29)          # tools/demos.py: each beside its level
for i in DEMOS:
    add('DEMO%d' % i, 'demo%d.bin' % i)
add('TALK', 'talk.bin')                 # tools/dialogs.py
add('SHADES', 'shades.bin')             # tools/shades.py
open(d + '/fonts.lz', 'wb').write(__import__('lz').pack(open(d + '/fonts.bin', 'rb').read()))
add('FONTS', 'fonts.lz')               # tools/fonts.py
add('TITLE', 'title.pack')              # tools/titles.py; tools/pages.py, tools/crunch.c
add('HEAD', 'head.bin')                 # tools/head2.py
for i in range(3):           # tools/screens.py: the files' pages, the sound's, the stars'
    add('SCREENS%d_' % i, 'screens%d.pack' % i)
add('CAKE', 'cake.pack')                # tools/cake.py
add('MESHES', 'meshes.bin')             # tools/objects.py: shapes that several levels have
add('ANYWHERE', 'anywhere.bin')            # a grid for tools/objects.py's meshes: everywhere the list at 2
for n, f in (('DYTABLE', 'dytable.bin'), ('STEEP', 'steep.bin'), ('SINES', 'sines.bin'), ('SIXTHS', 'sixths.bin')):
    add(n, f)
SOUNDS = [os.path.basename(f) for f in glob.glob(d + '/sound.*') if not f.endswith('.inc')]      # tools/sound/convert.py
for f in SOUNDS:
    add('SOUND_' + f[6:] + '_', f)
if os.path.exists(d + '/mario.frames'):     # tools/mario.py
    m = bytearray(open(d + '/mario.model', 'rb').read())        # the cap's letter white, the eyes as blue as the overalls: their colours are others' now
    for i in range(int(re.search(r'MARIO_TRIS (\d+)', open(os.path.dirname(os.path.abspath(__file__)) + '/../game/mariomodel.h').read()).group(1))):
        m[8 * i + 6] = {216: 200, 220: 196}.get(m[8 * i + 6], m[8 * i + 6])
        m[8 * i + 7] = 218 if m[8 * i + 6] in (196, 204, 208, 212, 216) else 200       # and as metal: two greys
    open(d + '/mario.model', 'wb').write(m)
    head = open(os.path.dirname(os.path.abspath(__file__)) + '/../game/mariomodel.h').read()
    tris, record, anims, more = (int(re.search('MARIO_%s (\\d+)' % k, head).group(1)) for k in ('TRIS', 'RECORD', 'ANIMS', 'BYTES'))
    f, seen, out, new = open(d + '/mario.frames', 'rb').read(), {}, [], []          # records that are the same are there once
    for i in range(0, len(f), record):
        r = f[i:i + record]
        if r not in seen:
            seen[r] = len(out)
            out.append(r)
        new.append(seen[r])
    from poses import poses
    NEVER = {56, 73, 81, 84, 98, 99, 100, 115, 142}        # animations that no code of the game asks for (MARIO_ANIM_QUICKLY_PUT_CAP_ON, ...): their pictures are left out
    n = (more - 8 * tris - 2 * anims) // 2
    table = [new[x] for x in struct.unpack_from('<%dH' % n, m, 8 * tris + 2 * anims)]
    first = list(struct.unpack_from('<%dH' % anims, m, 8 * tris)) + [n]
    for k in NEVER:
        end = min(x for x in first if x > first[k])
        if not any(first[j] == first[k] for j in range(anims) if j not in NEVER):
            table[first[k]:end] = [table[0]] * (end - first[k])
    kept = sorted(set(table))
    out, table = [out[k] for k in kept], [kept.index(x) for x in table]
    small, table, packed = poses(d, out, table, list(struct.unpack_from('<%dH' % anims, m, 8 * tris)), int(re.search('MARIO_VERTS (\\d+)', head).group(1)), tris)
    # which record a picture has: of each animation the different ones, and for each picture which of these, a byte. Behind each animation's first picture: where its records' numbers begin
    ends = {k: min([x for x in first if x > k]) for k in set(first[:-1])}
    lists, which, base = [], bytearray(n), {}
    for k in sorted(ends):
        mine = list(dict.fromkeys(table[k:ends[k]]))
        assert len(mine) < 256
        base[k] = 2 * len(lists)
        lists += mine
        for i in range(k, ends[k]):
            which[i] = mine.index(table[i])
    tail = 8 * tris + 4 * anims
    corners = bytes(m[more:]) + b'\0' * (len(m) - more & 1)
    m = m[:8 * tris + 2 * anims] + struct.pack('<%dH' % anims, *(base[k] for k in first[:-1])) + corners + struct.pack('<%dH' % len(lists), *lists) + which
    places = {'MARIO_TAIL': tail, 'MARIO_LISTS': tail + len(corners), 'MARIO_WHICH': tail + len(corners) + 2 * len(lists)}
    inc = os.path.dirname(os.path.abspath(__file__)) + '/../game/mariomodel.inc'
    text_ = re.sub(r'MB = \d+', 'MB = %d' % tail, open(inc).read())
    if text_ != open(inc).read():
        open(inc, 'w').write(text_)
    open(d + '/mario.once', 'wb').write(small)
    now = re.sub(r'#define MARIO_(PACKED|TAIL|LISTS|WHICH) .*\n', '', head) + '#define MARIO_PACKED %d\n' % packed + ''.join('#define %s %d\n' % q for q in places.items())
    if now != head:
        open(os.path.dirname(os.path.abspath(__file__)) + '/../game/mariomodel.h', 'w').write(now)
    open(d + '/mario.model.once', 'wb').write(m)
    add('MARIO_FRAMES', 'mario.once', 2, True)
    add('MARIO_MODEL', 'mario.model.once')
    add('BARE', 'bare.bin')
    add('WINGS', 'wings.bin')
    b = open(d + '/heads.bin', 'rb').read()          # tools/heads.py: 63 pictures, each packed by itself, as in bare.bin; and tables, which stay as they are
    pics = [lz.pack(b[i:i + 256]) for i in range(0, 63 * 256, 256)]
    at_ = [126 + sum(map(len, pics[:i])) for i in range(63)]
    open(d + '/heads.pics', 'wb').write(struct.pack('<63H', *at_) + b''.join(pics))
    open(d + '/heads.tables', 'wb').write(b[63 * 256:])
    add('HEADPICS', 'heads.pics')
    add('HEADS', 'heads.tables')

# The program sees C00000-CFFFFF, E00000-FFFFFF always; at D00000 one of the ROM's megabytes 1, 4, 5, 6, 7: the level's.
# F20000-F23FFF: scripts of the tests; F17000-F1FFFF, F24000-FCFFFF (sa1/link.ld), FD-FF the program, where it ends data goes on (tools/mkrom.py looks that nothing overlaps)
ORDERS = (lambda i: (-i[3], i[4], -i[2]), lambda i: (-i[3], not (i[4] and i[2] > 0x10000), -i[2]), lambda i: (-i[3], -i[2]))


def place(items, free):
    """addresses for all, or None and the name that has none"""
    for order in ORDERS:
        got, left = place_as(sorted(items, key=order), free)
        if got is not None:
            break
    return got, left


def place_as(items, free):
    free, got = list(free), {}
    for name, path, size, align, cross in items:
        for k, (a, b) in enumerate(free):
            at = (a + align - 1) // align * align
            if not cross and at >> 16 != (at + size - 1) >> 16:
                at = ((at >> 16) + 1) << 16
            if at + size <= b:
                free[k:k + 1] = [r for r in ((a, at), (at + size, b)) if r[1] > r[0]]
                got[name] = (at, path)
                break
        else:
            return None, name
    return got, free


ALWAYS = [(0xC04900, 0xC06000), (0xC10000, 0xD00000), (0xE00000, 0xF17000), (0xFCC000, 0xFD0000), (0xFDF000, 0xFE0000), (0xFE2800, 0xFF0000)]        # the first: between sa1/link.ld's lines and the font
# What is only read while a level is loaded can be in any of the megabytes: game/items.c, there(). The rest of a level in one with it, or always there
LOAD = re.compile(r'(PACK\d+|TEXTURES\d+_|SKIES\d+_|SCREENS\d_|CAKE|TITLE|HEAD|TALK)$')
# What only the SNES reads, before the SA-1 runs (snes/main.s): in megabyte 1, which is at D00000 then
BOOT = [i for i in items if i[0] in ('ICONS', 'FONTS', 'SOUND_driver_')]        # not the effects: blobs have their bytes from there
items = [i for i in items if i not in BOOT]
load = sorted([i for i in items if LOAD.match(i[0])], key=lambda i: (i[0][:4] != 'PACK', -i[2]))
groups = [[i for i in items if not LOAD.match(i[0]) and i[0].rstrip('0123456789') != i[0] and int(i[0][len(i[0].rstrip('0123456789')):]) == n] for n in range(len(LEVELS))]
common = [i for i in items if i not in load and not any(i in g for g in groups)]
size = [sum(i[2] for i in g) for g in groups]
of = lambda b, ns: (BOOT if b == 1 else []) + sum((groups[n] for n in ns), [])  # noqa: E731
import bisect
import random
def one(attempt):                       # the largest first, where the most is taken; if that does not fit, other orders
    blocks = {b: [] for b in (1, 4, 5, 6, 7)}
    rest, where = [], {}
    r = random.Random(attempt)
    for n in sorted(range(len(LEVELS)), key=lambda n: -size[n] * (r.uniform(.6, 1.4) if attempt else 1)):
        for b in sorted(blocks, key=lambda b: -sum(size[m] for m in blocks[b])):
            if sum(i[2] for i in of(b, blocks[b] + [n])) <= 0x100000 and place(of(b, blocks[b] + [n]), [(0xD00000, 0xE00000)])[0]:
                blocks[b].append(n)
                where[n] = b
                break
        else:
            rest.append(n)
            where[n] = 1
    inside, gaps, over = {}, {}, []
    for b, ns in blocks.items():
        inside[b], gaps[b] = place(of(b, ns), [(0xD00000, 0xE00000)])
    for i in load:                      # first where its level is, then where it leaves least
        mine = where[int(i[0][4:])] if i[0][:4] == 'PACK' else 0
        for b in sorted(blocks, key=lambda b: (b != mine, sum(y - x for x, y in gaps[b]))):
            got, free = place([i], gaps[b])
            if got:
                inside[b].update(got)
                gaps[b] = free
                break
        else:
            over.append(i)
    own = {b: of(b, ns) for b, ns in blocks.items()}
    there_ = {b: [i for i in load if i[0] in inside[b]] for b in blocks}
    space = lambda b: sum(y - x for x, y in gaps[b])  # noqa: E731
    tried, again = set(), True
    while again:                        # one that is in for one or two that are not, when that leaves less
        again = False
        for b in sorted(blocks, key=lambda b: -space(b)):
            room, swaps = space(b), []
            if room <= 64:
                continue
            some = lambda l: [()] + [(x,) for x in l] + [(x, y) for k, x in enumerate(l) for y in l[:k]]  # noqa: E731
            outs = sorted(((sum(i[2] for i in ys), k, ys) for k, ys in enumerate(some(there_[b]))), key=lambda q: q[:2])
            sizes = [q[0] for q in outs]
            for k, xs in enumerate(some(over)[1:]):         # up to two that are not, for up to two that are in: what leaves least
                n = sum(i[2] for i in xs)
                at = bisect.bisect_left(sizes, n - room)
                swaps += [(-(n - q[0]), k, q[1], xs, q[2]) for q in outs[at:at + 3] if n - q[0] > 64]
            swaps.sort(key=lambda q: q[:3])
            for _, _, _, xs, ys in [q for q in swaps if len(q[3]) == 1 and len(q[4]) < 2][:12] + swaps[:12]:
                key = (b, tuple(x[0] for x in xs), tuple(y[0] for y in ys), len(over), room)
                if key in tried:
                    continue
                tried.add(key)
                mine = [i for i in there_[b] if not any(i is y for y in ys)] + list(xs)
                got, left = place(own[b] + mine, [(0xD00000, 0xE00000)])
                if got:
                    inside[b], gaps[b], there_[b] = got, left, mine
                    over = [i for i in over if not any(i is x for x in xs)] + list(ys)
                    again = True
                    break
            if again:
                break
    placed, free = place(common + over + sum((groups[n] for n in rest), []), ALWAYS)
    left = sum(y - x for g in gaps.values() for x, y in g)
    need = sum(i[2] for i in common + over) + sum(size[n] for n in rest) - sum(b - a for a, b in ALWAYS)
    return need, attempt, left, placed, free, inside, over, rest, where, blocks


import multiprocessing
best = None
with multiprocessing.get_context('fork').Pool(8) as pool:
    for r_ in pool.imap(one, range(1600)):              # the first that fits: the same each time
        if best is None or r_[0] < best[0]:
            best = r_[:3]
        if r_[3]:
            break
need, attempt, left, placed, free, inside, over, rest, where, blocks = r_
print('loaded things that are always there: %d' % sum(i[2] for i in over))
print('order %d, bytes left in the five megabytes %d; always there: %d more than there is room; at best %s' % (attempt, left, need, best))
if not placed:
    sys.exit('no room for ' + free + '; levels there: ' + ' '.join(LEVELS[n] for n in rest) + '; KB: ' + ' '.join('%s %d' % (LEVELS[n], s >> 10) for n, s in enumerate(size)))
home = {name: at - 0xC00000 for name, (at, _) in placed.items()}
for b, got in inside.items():
    placed.update(got)
    placed.update({name: (at | b << 24, path) for name, (at, path) in got.items() if LOAD.match(name)})     # and which megabyte
    home.update({name: at - 0xD00000 + b * 0x100000 for name, (at, _) in got.items()})
import json
for name, i, src, at in json.load(open(d + '/sound.refs.inc')):        # tools/sound/convert.py: bytes that another one has already
    path = d + '/' + name
    b = bytearray(open(path, 'rb').read())
    a = placed['SOUND_%s_' % src[6:]][0] + at
    b[i - 3], b[i:i + 2] = a >> 16, struct.pack('<H', a & 0xFFFF)
    open(path, 'wb').write(b)
rom = bytearray(0x800000)
with open(listing, 'w') as f:
    for name, at in sorted(home.items(), key=lambda i: i[1]):
        f.write('%X:%s\n' % (at + 0x1000000, placed[name][1]))
        data = open(placed[name][1], 'rb').read()
        rom[at:at + len(data)] = data
open(image, 'wb').write(rom)
text = '// From tools/pack.py: where the cartridge has what\n#pragma once\n#define ROM_LEVELS %d\n' % len(LEVELS)
for n, (at, _) in sorted(placed.items()):
    if n[:6] == 'SOUND_':
        continue
    if n == 'HEAD':         # there() makes it so that it is at the other
        text += '#define ROM_HEAD_THERE 0x%06X\n' % at
        at &= 0xFFFFFF
    text += '#define ROM_%s 0x%06X\n' % (n, at - (63 * 256 if n == 'HEADS' else 0))       # what game/mariohead.h has begins behind the pictures


def sounds(what):
    return ', '.join('$%06X' % placed['SOUND_%s%d_' % (what, i)][0] for i in range(sum(f.startswith(what, 6) for f in SOUNDS)))


open(os.path.dirname(header) + '/sounds.inc', 'w').write(open(d + '/sound.inc').read() + '.macro SONGS\n    .dword %s\n.endmacro\n.macro BLOBS\n    .dword %s\n.endmacro\nEFFECTS = $%06X\nDRIVER = $%06X\nDRIVER_SIZE = %d\n' % (
    sounds('song'), sounds('blob'), placed['SOUND_effects_'][0], placed['SOUND_driver_'][0], os.path.getsize(d + '/sound.driver')))
text += '#define ROM_ITEMS_ALL { %s }\n' % ', \\\n    '.join('{ %s }' % ', '.join('0x%06X' % (ITEMS[i][k] or placed['%s%d' % (n, i)][0]) for i in range(len(LEVELS))) for k, n in enumerate(KINDS))
for n in ('WATER', 'PVS', 'PAL', 'PACK'):
    text += '#define ROM_%s_ALL { %s }\n' % (n, ', '.join('0x%06X' % placed['%s%d' % (n, i)][0] for i in range(len(LEVELS))))
text += '#define ROM_DEMOS { %s }\n' % ', '.join('0x%06X' % placed['DEMO%d' % i][0] for i in DEMOS)
text += '#define ROM_TEXTURES_ALL { %s }\n' % ', '.join('0x%06X' % placed['TEXTURES%d_' % i][0] for i in range(TEXTURE_PACKS))
at = [placed['SKIES%d_' % i][0] for i in range(10)]
text += '#define ROM_SKIES_ALL { %s }\n' % ', '.join('0x%06X' % a for a in at)
text += '#define ROM_SKY_ALL { %s }\n' % ', '.join(str(k + (32 if int(DEEP[l]) >= 0 else 0)) for k, l in zip(SKIES, LEVELS))
open(os.path.dirname(header) + '/skies.inc', 'w').write('ICONS = $%06X\n' % placed['ICONS'][0])
text += '#define ROM_HOLE_ALL { %s }\n' % ', '.join('0x%06X' % int(open(d + '/%s.hole' % l).read()) if os.path.exists(d + '/%s.hole' % l) else '0' for l in LEVELS)     # tools/squeeze.c
b, at = open(d + '/jrb.parts', 'rb').read(), 0            # the corners of the ship that rocks: one after the other
while b[at + 3] != 11:
    at += 8 + (struct.unpack_from('<I', b, at + 4)[0] & 0xFFFFFF)
v = [struct.unpack_from('<3h', b, at + 8 + i) for i in range(0, struct.unpack_from('<I', b, at + 4)[0] & 0xFFFFFF, 8)]
ship = set(struct.unpack('<%dh' % (3 * (os.path.getsize(d + '/ship.at') // 6)), open(d + '/ship.at', 'rb').read())[i:i + 3] for i in range(0, os.path.getsize(d + '/ship.at') // 2, 3))     # tools/objects.py
mine = [i for i, p in enumerate(v) if p in ship]
assert len(mine) > 150 and mine[-1] - mine[0] == len(mine) - 1, 'the ship'
text += '#define ROM_SHIP_FROM %d\n#define ROM_SHIP_CORNERS %d\n' % (mine[0], len(mine))
b, at = open(d + '/lll.parts', 'rb').read(), 0            # the puzzle's fourteen pieces, eight corners each
while b[at + 3] != 11:
    at += 8 + (struct.unpack_from('<I', b, at + 4)[0] & 0xFFFFFF)
v = [struct.unpack_from('<3h', b, at + 8 + i) for i in range(0, struct.unpack_from('<I', b, at + 4)[0] & 0xFFFFFF, 8)]
first = v.index((-5604, 152, 500))
for k, p in enumerate(((-5359, 254), (-4879, 254)) + tuple((-5839 + 480 * (i & 3), 734 + 480 * (i >> 2)) for i in range(12))):
    assert v[first + 8 * k:first + 8 * k + 8] == [(p[0] + x, y, p[1] + z) for y in (152, 107) for x, z in ((-245, 246), (246, 246), (246, -245), (-245, -245))], 'the puzzle'
text += '#define ROM_PUZZLE_FROM %d\n' % first
text += '#define ROM_BLOCK_ALL { %s }\n' % ', '.join(str(where[n]) for n in range(len(LEVELS)))
text += '#define ROM_POLY_COUNTS { %s }\n' % ', '.join(str(COUNTS[i][1]) for i in range(len(LEVELS)))
text += '#define ROM_VERT_COUNTS { %s }\n' % ', '.join(str(COUNTS[i][0]) for i in range(len(LEVELS)))
text += '#define ROM_TEXTURE_COUNTS { %s }\n' % ', '.join(TEXTURES)
if not os.path.exists(header) or open(header).read() != text:
    open(header, 'w').write(text)
open(ld, 'w').write('gMarioAnims = 0x%X;\n' % placed['ANIMS'][0])
print('%d KB of data in 8 MB; with the common data %d KB free%s' % (sum(i[2] for i in items + BOOT) >> 10, sum(b - a for a, b in free) >> 10,
      ''.join('; megabyte %d: %s, %d KB' % (b, ' '.join(LEVELS[n] for n in ns), sum(size[n] for n in ns) >> 10) for b, ns in blocks.items())))
