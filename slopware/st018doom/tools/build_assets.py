#!/usr/bin/env python3
"""Turns femto.wad into what the SNES side draws from.

  femto_ids.wad   the WAD, with a picture id in the unused upper word of columnofs[0] of every
                  picture the platform draws (the engine documents that word as always zero)
  assets.bin      bitmaps, sprites, screens and palettes in SNES formats, from ASSET_BASE on
  assets.inc/.h   where they are, for ca65 and for the ARM
  colcode.s       the unrolled column loops, one per light level
"""
import ast
import os
import re
import struct
import sys

import spc

SCREEN_W, SCREEN_H = 240, 160
WAD_BASE = 0x010000            # file offset, $C1:0000
ASSET_BASE = 0x2A0000          # file offset, $EA:0000
KEY = 0xFF                     # transparent in bitmaps
COLUMN_MAX = 64
LIGHTS = 34
LINE_BBOX = 18
LINE_FLAGS = 28                # in a LINEDEFS record

wad = bytearray(open(sys.argv[1], 'rb').read())
out = sys.argv[2]

numlumps, _, dirofs = struct.unpack_from('<hhi', wad, 4)
lumps, order = {}, []
for i in range(numlumps):
    pos, size, name = struct.unpack_from('<ii8s', wad, dirofs + 16 * i)
    name = name.rstrip(b'\0').decode()
    lumps.setdefault(name, (pos, size))
    order.append((name, pos, size))
assert WAD_BASE + len(wad) <= ASSET_BASE

assets = bytearray()


def put(data, align=1):
    """Never lets an item cross a bank: DMA and [dp],y stay inside one."""
    assert len(data) <= 0x10000
    while len(assets) % align:
        assets.append(0)
    if (len(assets) & 0xFFFF) + len(data) > 0x10000:
        assets.extend(bytes(0x10000 - (len(assets) & 0xFFFF)))
    at = len(assets)
    assets.extend(data)
    return 0xC00000 + ASSET_BASE + at


def lump(name):
    pos, size = lumps[name]
    return bytes(wad[pos:pos + size])


playpal = lump('PLAYPAL')[:768]
rgb = [tuple(playpal[i * 3:i * 3 + 3]) for i in range(256)]


def dist(a, b):
    return 2 * (a[0] - b[0]) ** 2 + 4 * (a[1] - b[1]) ** 2 + 3 * (a[2] - b[2]) ** 2


def nearest(color, choices):
    return min(choices, key=lambda c: dist(rgb[color], rgb[c]))


not_key = nearest(KEY, [c for c in range(256) if c != KEY])


# ---------------------------------------------------------------- pictures

def decode(pos):
    w, h, left, top = struct.unpack_from('<hhhh', wad, pos)
    rows = [[None] * w for _ in range(h)]
    for x in range(w):
        p = pos + struct.unpack_from('<H', wad, pos + 8 + 4 * x)[0]
        while wad[p] != 0xFF:
            for i in range(wad[p + 1]):
                if wad[p] + i < h:
                    rows[wad[p] + i][x] = wad[p + 3 + i]
            p += wad[p + 1] + 4
    return rows


def scale(rows):
    w, h = len(rows[0]), len(rows)
    nw, nh = max(1, w * SCREEN_W // 320), max(1, h * SCREEN_H // 200)
    return [[rows[min(h - 1, y * 200 // SCREEN_H)][min(w - 1, x * 320 // SCREEN_W)]
             for x in range(nw)] for y in range(nh)]


def bitmap(rows):
    return bytes(KEY if c is None else not_key if c == KEY else c for r in rows for c in r)


def planar(cell, planes):
    """cell: 8 rows of 8 values"""
    data = bytearray()
    for p in range(0, planes, 2):
        for row in cell:
            for q in (p, p + 1):
                data.append(sum(((row[x] >> q) & 1) << (7 - x) for x in range(8)))
    return bytes(data)


def sprite(rows):
    """4bpp, in the one sixteenth of PLAYPAL's upper half that suits it best."""
    used = {}
    for r in rows:
        for c in r:
            if c is not None:
                used[c] = used.get(c, 0) + 1
    best = None
    for pal in range(8):
        choices = [128 + 16 * pal + i for i in range(1, 16)]
        table = {c: nearest(c, choices) for c in used}
        error = sum(dist(rgb[c], rgb[table[c]]) * n for c, n in used.items())
        if best is None or error < best[0]:
            best = (error, pal, {c: v & 15 for c, v in table.items()})
    _, pal, table = best
    w, h = len(rows[0]), len(rows)

    def cell(x0, y0):
        return [[table[rows[y][x]] if y < h and x < w and rows[y][x] is not None else 0
                 for x in range(x0, x0 + 8)] for y in range(y0, y0 + 8)]

    small = w <= 8 and h <= 8
    cx, cy = (1, 1) if small else ((w + 15) // 16, (h + 15) // 16)
    data = bytearray([cx, cy, 0x30 | pal << 1, 0 if small else 2])
    for y in range(cy):
        for x in range(cx):
            for oy in (0, 8):
                for ox in (0, 8):
                    data += planar(cell(x * 16 + ox, y * 16 + oy), 4)
    return bytes(data)


records = bytearray(8)
ids = {}
skulls = []
for name, pos, size in order:
    if name[:2] not in ('ST', 'M_', 'WI') or name.startswith('STEP') or name.startswith('STIM') \
            or name in ('STBAR', 'WIMAP0') or size < 12:
        continue
    if pos in ids:
        continue
    rows = decode(pos)
    if name[:2] in ('M_', 'WI'):
        rows = scale(rows)
    w, h = len(rows[0]), len(rows)
    n = len(ids) + 1
    assert n < 256 and w < 256 and h < 256
    ids[pos] = n
    if name.startswith('M_SKULL'):
        skulls.append(n)
    bmp = put(bitmap(rows))
    obj = put(sprite(rows)) if name.startswith(('M_', 'STCFN')) else 0
    records += bytes([w, h]) + bmp.to_bytes(3, 'little') + obj.to_bytes(3, 'little')
    assert struct.unpack_from('<H', wad, pos + 10)[0] == 0
    struct.pack_into('<H', wad, pos + 10, n | (0x100 if obj else 0))

consts = {'PATCHES': put(bytes(records), 256)}

# The sprites' columnofs get the column's first post in the upper word, and the last post of a
# column 0x80 in its length, so that most columns take one fetch before their texels. One of 128
# rows is as it was, 0x80, and has the 0xFF after it. (topdelta has no room: some go past 127.)
table = lump('SPRITES')
frames = {n for i in range(0, len(table) - 17, 18) for n in struct.unpack_from('<8h', table, i) if n >= 0}
sprites = {order[n][1] for n in frames}
assert not sprites & {p for i, (_, p, s) in enumerate(order) if s and i not in frames}
for pos in sprites:
    width, = struct.unpack_from('<H', wad, pos)
    for i in range(pos + 8, pos + 8 + width * 4, 4):
        ofs, = struct.unpack_from('<I', wad, i)
        assert ofs < 0x10000
        p, last = pos + ofs, None
        while wad[p] != 0xFF and not (last is not None and wad[last + 1] > 0x80):
            assert 0 < wad[p + 1]
            last = p
            p += (wad[p + 1] if wad[p + 1] <= 0x80 else wad[p + 1] & 0x7F) + 4
        if last is not None and wad[last + 1] < 0x80:
            wad[last + 1] |= 0x80
        struct.pack_into('<2B', wad, i + 2, wad[pos + ofs], wad[pos + ofs + 1])


# ---------------------------------------------------------------- screens

def tiles(raw, w, h):
    """Rows of pixels to 8 x 8 tiles of 64 bytes, as Mode 7 and the shadow screen have them."""
    return [[raw[(ty * 8 + y) * w + tx * 8:(ty * 8 + y) * w + tx * 8 + 8] for y in range(8)]
            for ty in range(h // 8) for tx in range(w // 8)]


flat = lump('FLOOR4_8')
floor = bytes(flat[(y & 63) * 64 + (x & 63)] for y in range(SCREEN_H) for x in range(SCREEN_W))
for name, raw, h in (('TITLE', lump('TITLEPIC'), 160), ('HELP', lump('HELP2'), 160),
                     ('WIMAP', lump('WIMAP0'), 160), ('FLOOR', floor, 160),
                     ('STBAR', lump('STBAR'), 32)):
    t = tiles(raw, SCREEN_W, h)
    consts[name + '_CHUNKY'] = put(b''.join(b''.join(c) for c in t), 256)
    if h == 160:
        consts[name + '_PLANAR'] = put(b''.join(planar(c, 8) for c in t), 256)


# ---------------------------------------------------------------- maps

names = [n for n, _, _ in order]
fast_nodes, sight_segs, sight_subs, top_nodes = [], [], [], []
fast_blocks, block_lines, block_things, sector_boxes = [], [], [], []
TOP = 32
for m in range(1, 10):
    at = names.index('E1M%d' % m)
    part = {n: bytes(wad[p:p + s]) for n, p, s in order[at + 1:at + 10]}
    lines, nodes, segs = part['LINEDEFS'], part['NODES'], part['SEGS']
    # Numbered down from the root by depth, so that the ones ARM ROM has are the top of the tree.
    count = len(nodes) // 32
    children = [struct.unpack_from('<2H', nodes, i * 32 + 24) for i in range(count)]
    walk = [count - 1]
    for n in walk:
        walk += [c for c in children[n] if not c & 0x8000]
    assert sorted(walk) == list(range(count))
    number = {n: count - 1 - i for i, n in enumerate(walk)}
    fast = [nodes[n * 32:n * 32 + 8] + struct.pack('<2H', *(c if c & 0x8000 else number[c] for c in children[n]))
            for n in reversed(walk)]
    fast_nodes.append(put(b''.join(fast)))
    top_nodes.append([struct.unpack('<4h2H', n) for n in fast[::-1][:TOP]])
    data = bytearray()
    for i in range(0, len(segs) - 17, 18):
        line, = struct.unpack_from('<H', segs, i + 14)
        record = lines[line * 32:line * 32 + 32]
        data += record[:8] + struct.pack('<H', line) + segs[i + 16:i + 18] + record[LINE_FLAGS:LINE_FLAGS + 1]
    sight_segs.append(put(bytes(data)))
    subs = part['SSECTORS']
    data2 = bytearray()
    for i in range(0, len(subs) - 3, 4):
        numsegs, first = struct.unpack_from('<2H', subs, i)
        data2 += struct.pack('<2H', first, numsegs) + data[first * 13:first * 13 + 13]
    sight_subs.append(put(bytes(data2)))

    # The blocks' lines, each with its bounding box in units of 16 from 64 left of and below the
    # block, rounded outwards; and the blocks' things with positions and types.
    blockmap = struct.unpack('<%dh' % (len(part['BLOCKMAP']) // 2), part['BLOCKMAP'])
    ox, oy, width, height = blockmap[:4]
    tl, = [bytes(wad[p:p + s]) for n, p, s in order if n == 'E1M%dTL' % m]
    head = struct.unpack_from('<4H3H3H4I', tl)
    assert head[2] == width * height
    things = [struct.unpack_from('<2hB', tl, head[10] + i * 14) for i in range(head[0])]
    blockfirst = struct.unpack_from('<%dH' % (head[2] + 1), tl, head[12])
    blocks, blocklines, blockthings = bytearray(), bytearray(), bytearray()
    for b in range(width * height):
        x0, y0 = ox + b % width * 128 - 64, oy + b // width * 128 - 64
        at, own = blockmap[4 + b] & 0xFFFF, [0]
        while blockmap[at + 1] != -1:
            at += 1
            own.append(blockmap[at] & 0xFFFF)
        first, last = blockfirst[b:b + 2]
        assert len(own) < 256 and last - first < 256
        blocks += struct.pack('<2H2B', len(blocklines) // 4, len(blockthings) // 8, len(own), last - first)
        for n in own:
            top, bottom, left, right = struct.unpack_from('<4h', lines, n * 32 + LINE_BBOX)
            x1, y1, x2, y2 = struct.unpack_from('<4h', lines, n * 32)
            assert (min(x1, x2), max(x1, x2), min(y1, y2), max(y1, y2)) == (left, right, bottom, top)
            q = [max(0, min(15, v)) for v in ((left - x0) // 16, -((x0 - right) // 16),
                                              (bottom - y0) // 16, -((y0 - top) // 16))]
            blocklines += struct.pack('<2H', n, q[0] | q[1] << 4 | q[2] << 8 | q[3] << 12)
        for k in range(first, last):
            t, = struct.unpack_from('<h', tl, head[13] + k * 2)
            blockthings += struct.pack('<3hBx', t, *things[t])
    fast_blocks.append(put(bytes(blocks)))
    block_lines.append(put(bytes(blocklines)))
    block_things.append(put(bytes(blockthings)))

    # The sectors' bounding boxes, as P_SectorBBox went through their lines
    gl, = [bytes(wad[p:p + s]) for n, p, s in order if n == 'E1M%dGL' % m]
    count, _, first, seclines = struct.unpack_from('<2H2I', gl)
    first = struct.unpack_from('<%dH' % (count + 1), gl, first)
    boxes = bytearray()
    for s in range(count):
        top, bottom, left, right = -1 << 31, (1 << 31) - 1, (1 << 31) - 1, -1 << 31
        for k in range(first[s], first[s + 1]):
            n, = struct.unpack_from('<H', gl, seclines + k * 2)
            v = struct.unpack_from('<4h', lines, n * 32)
            for x, y in (v[:2], v[2:]):
                if x < left: left = x
                elif x > right: right = x
                if y < bottom: bottom = y
                elif y > top: top = y
        boxes += struct.pack('<4h', top, bottom, left, right)
    sector_boxes.append(put(bytes(boxes)))


# ---------------------------------------------------------------- sound

music_py = open(os.path.join(os.path.dirname(__file__), '../../ext/femto-doom/tools/femtowad/src/femtowad/music.py')).read()
divisors = ast.literal_eval(re.search(r'DIVISORS = (\(.*?\n\))', music_py, re.S).group(1))
assert len(divisors) == 128
songs = [(p, s) for n, p, s in order if n.startswith('D_')]
first = lumps['DPPISTOL'][0]
end = max(p + s for p, s in songs)
image = spc.image(bytes(wad[first:end]), [p - first for p, _ in songs], divisors)
consts['SPC_IMAGE'] = put(image)
consts['SPC_LENGTH'] = len(image)
consts['SPC_ORG'] = spc.ORG


# ---------------------------------------------------------------- palettes

def bgr555(p):
    return b''.join(struct.pack('<H', (p[i] >> 3) | (p[i + 1] >> 3) << 5 | (p[i + 2] >> 3) << 10)
                    for i in range(0, 768, 3))


table = bytearray()
for g in range(6):
    data = lump('PLAYPAL' + (str(g) if g else ''))
    for i in range(14):
        table += put(bgr555(data[i * 768:i * 768 + 768])).to_bytes(3, 'little') + b'\0'
consts['PALETTES'] = put(bytes(table), 256)
consts['FUZZMAP'] = 0xC00000 + WAD_BASE + lumps['COLORMAP'][0] + 6 * 256

open(out + '/femto_ids.wad', 'wb').write(wad)
open(out + '/assets.bin', 'wb').write(assets)
with open(out + '/assets.inc', 'w') as f:
    for k, v in consts.items():
        f.write('%s = $%06X\n' % (k, v))
    f.write('SKULL1 = %d\nSKULL2 = %d\n' % tuple(skulls))
with open(out + '/assets.h', 'w') as f:
    f.write('// Written by tools/build_assets.py\n')
    for k in ('TITLEPIC', 'HELP2', 'WIMAP0', 'FLOOR4_8', 'STBAR', 'PLAYPAL', 'COLORMAP', 'DPPISTOL'):
        f.write('#define OFS_%s %d\n' % (k, lumps[k][0]))
    f.write('#define OFS_SONGS { %s, 0 }\n' % ', '.join(str(p) for n, p, _ in order if n.startswith('D_')))
    for k, v in (('FAST_NODES', fast_nodes), ('SIGHT_SEGS', sight_segs), ('SIGHT_SUBS', sight_subs), ('FAST_BLOCKS', fast_blocks),
                 ('BLOCK_LINES', block_lines), ('BLOCK_THINGS', block_things), ('SECTOR_BOXES', sector_boxes)):
        f.write('#define OFS_%s { %s }\n' % (k, ', '.join(str(a - 0xC00000 - WAD_BASE) for a in v)))
    f.write('#define TOP_NODES { %s }\n' % ', '.join(
        '{ %s }' % ', '.join('{ %d, %d, %d, %d, { %d, %d } }' % n for n in t) for t in top_nodes))
    f.write('#define OFS_PALETTES { %s }\n' % ', '.join(
        str(lumps['PLAYPAL' + (str(g) if g else '')][0]) for g in range(6)))

# ---------------------------------------------------------------- column loops

cmap = 0xC00000 + WAD_BASE + lumps['COLORMAP'][0]
with open(out + '/colcode.s', 'w') as f:
    f.write('; Written by tools/build_assets.py\n.p816\n.a8\n.i8\n.include "defs.inc"\n'
            '.import column_done\n.segment "COLCODE"\n.export column_code\ncolumn_code:\n')
    for light in range(LIGHTS):
        f.write('.repeat %d\n ldy a:ARM_DATA\n lda [src],y\n tax\n lda f:$%06X,x\n pha\n'
                '.endrepeat\n jmp column_done\n' % (COLUMN_MAX, cmap + 256 * light))

print('%d pictures, assets %d B, ROM end $%06X' % (len(ids), len(assets), ASSET_BASE + len(assets)))
assert ASSET_BASE + len(assets) <= 0x400000
