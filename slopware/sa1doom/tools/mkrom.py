#!/usr/bin/env python3
"""mkrom.py snes.bin program.elf femto_ids.wad assets.bin out.sfc: joins the cartridge"""
import re
import struct
import sys

boot, elf, wad, assets = (open(p, 'rb').read() for p in sys.argv[1:5])


def one_bank(wad):
    """The tables of the levels that walk.S reads through the data bank register: none may cross a
    bank. Those that do move to where others were or behind the end. The WAD begins a bank."""
    wad = bytearray(wad)
    count, directory = struct.unpack_from('<2I', wad, 4)
    entry = [struct.unpack_from('<2I8s', wad, directory + i * 16) for i in range(count)]
    end = max(at + size for at, size, _ in entry)
    end = (max(end, directory + 16 * count) + 31) & ~31
    holes = [(end, 0x290000)]                           # up to the assets at 0x2A0000
    moving = []
    for i, (at, size, name) in enumerate(entry):
        if name.rstrip(b'\0') in (b'LINEDEFS', b'SEGS', b'SSECTORS', b'NODES'):
            assert at % 32 == 0
            if at >> 16 != (at + size - 1) >> 16:
                moving.append((size, i, bytes(wad[at:at + size])))
                holes.append((at, at + size))
    pieces = []                                         # each within a bank, its start and what is left
    for a, b in holes:
        while a < b:
            c = min(b, (a | 0xFFFF) + 1)
            pieces.append([(a + 31) & ~31, c])
            a = c
    moving.sort(reverse=True)

    def place(k):
        if k == len(moving):
            return True
        size, i, data = moving[k]
        tried = set()
        for piece in sorted(pieces, key=lambda p: p[1] - p[0]):
            a, room = piece[0], piece[1] - piece[0]
            if size <= room and room not in tried:
                tried.add(room)
                piece[0] = (a + size + 31) & ~31
                if place(k + 1):
                    wad.extend(bytes(max(0, a + size - len(wad))))
                    wad[a:a + size] = data
                    struct.pack_into('<I', wad, directory + i * 16, a)
                    return True
                piece[0] = a
        return False

    assert place(0), 'no room for a level table in one bank'
    for i in range(count):
        at, size, name = struct.unpack_from('<2I8s', wad, directory + i * 16)
        if name.rstrip(b'\0') == b'NODES':              # and what else walk.S relies on
            assert size // 32 < 2048
            for n in range(at, at + size, 32):
                assert struct.unpack_from('<2h', wad, n + 4) != (0, 0)
    return bytes(wad)


wad = one_bank(wad)
rom = bytearray(b'\xff' * 0x400000)
rom[0:0x8000] = boot
rom[0x10000:0x10000 + len(wad)] = wad
rom[0x2A0000:0x2A0000 + len(assets)] = assets
rom[0x7800:0x7F00] = b'\xff' * 0x700                    # the SA-1's start: snes.cfg
assert wad[wad.index(b'COLORMAP') - 8:][:8] == struct.pack('<II', 0x6880, 34 * 256)  # snes/main.s
assert len(set(rom[0x5000:0x7200])) == 1                # for the SA-1 at $00:D000, a page each: segs.S
rom[0x5000:0x7200] = wad[0x6880:0x6880 + 34 * 256]
for i in range(struct.unpack_from('<I', wad, 4)[0]):   # play.S: how far things reach to a side
    at, size, name = struct.unpack_from('<II8s', wad, struct.unpack_from('<I', wad, 8)[0] + i * 16)
    if size > 8 and re.match(br'(?!PUN|SAW|CHG|MIS[GF]|PIS|SHT|PLS|BFG)[A-Z0-9]{4}[A-Z\[\]\\][0-8]([A-Z\[\]\\][0-8])?\0*$', name):
        w, h, left = struct.unpack_from('<3h', wad, at)
        assert not (0 < w < 330 and 0 < h < 260) or max(left, w - left) <= 128, name
free = (0x8000, 0x10000), (0x340000, 0x3C0000), (0x3E0000, 0x400000)  # StDoom's tables for its ARM are not needed
for a, b in free:
    rom[a:b] = b'\xff' * (b - a)
phoff, = struct.unpack_from('<I', elf, 28)
phsize, phnum = struct.unpack_from('<HH', elf, 42)
used = 0
for i in range(phnum):
    kind, offset, _, address, size, _, _, _ = struct.unpack_from('<8I', elf, phoff + i * phsize)
    if kind != 1 or not size:
        continue
    at = address - 0xF800 + 0x7800 if address < 0x10000 else address - 0xC00000
    assert at + size <= 0x8000 or any(a <= at and at + size <= b for a, b in free), hex(address)
    assert rom[at:at + size].count(255) == size, 'overlap at ' + hex(address)
    rom[at:at + size] = elf[offset:offset + size]
    used += size
assert rom[0x3A0000:0x3C0000].count(255) == 0x20000             # segs.S: the texture step for a scale
rom[0x3A0000:0x3C0000] = struct.pack('<65536H', *([0] + [(0xFFFFFFFF // n >> 7) & 0xFFFF for n in range(1, 65536)]))
assert rom[0x390000:0x3A0000].count(255) == 0x10000             # div.S: sa1_slope
rom[0x390000:0x3A0000] = struct.pack('<32768H', *([0] + [min(65535, (1 << (27 if d >= 2048 else 23 if d >= 128 else 19 if d >= 8 else 16)) // d) for d in range(1, 32768)]))


def cells(wad, blockmap, nodes, size):
    """walk.S, R_PointInSubsector: for each quarter of a block of the map the node, or the subsector, that all of it is in."""
    ox, oy, w, h = struct.unpack_from('<4h', wad, blockmap)
    tree = [struct.unpack_from('<4h', wad, nodes + i) + struct.unpack_from('<2H', wad, nodes + i + 24)
            for i in range(0, size, 32)]
    out = bytearray()
    for y in range(oy, oy + 128 * h, 64):
        for x in range(ox, ox + 128 * w, 64):
            n = len(tree) - 1
            while not n & 0x8000:
                nx, ny, dx, dy, zero, one = tree[n]
                d = [(b - ny) * dx - (a - nx) * dy for a in (x, x + 64) for b in (y, y + 64)]
                near = 2 * (abs(dx) + abs(dy)) + 2      # what rounding could matter
                if min(d) > near:
                    n = one
                elif max(d) < -near:
                    n = zero
                else:
                    break
            out += struct.pack('<H', n)
    return out


def sights(wad, at):
    """walk.S, sa1_sight: from at in a bank on, for each of the maps 1 to 9 where its subsectors' words are, then these:
    where the subsector's list is, which has for each of its segs the line's address in its bank + 1 and the
    seg's sectors, and ends with 0. Left out: what never blocks, and a line's second seg."""
    count, directory = struct.unpack_from('<2I', wad, 4)
    lumps, out, maps, level = {}, bytearray(20), 0, None
    for i in range(count):
        a, size, name = struct.unpack_from('<2I8s', wad, directory + i * 16)
        name = name.rstrip(b'\0')
        if re.match(br'E1M[1-9]$', name):
            level, lumps = name[3] - 48, {}
        lumps[name] = a, size
        if name != b'SSECTORS' or level is None:
            continue
        lines, segs = lumps[b'LINEDEFS'][0], lumps[b'SEGS'][0]
        struct.pack_into('<H', out, 2 * level, at + len(out))
        maps += 1
        heads = len(out)
        out += bytes(size // 4 * 2)
        for k in range(size // 4):
            struct.pack_into('<H', out, heads + 2 * k, at + len(out))
            n, first = struct.unpack_from('<2h', wad, a + 4 * k)
            seen = set()
            for seg in range(segs + 18 * first, segs + 18 * (first + n), 18):
                line = lines + 32 * struct.unpack_from('<H', wad, seg + 14)[0]
                if line in seen or wad[line + 28] & 4 and wad[seg + 16] == wad[seg + 17]:
                    continue
                seen.add(line)
                out += struct.pack('<H2B', (line & 0xffff) + 1, wad[seg + 16], wad[seg + 17])
            out += bytes(2)
    assert maps == 9 and at + len(out) <= 0x10000
    return out


def symbol(name):
    """Where the program has it, in the cartridge."""
    shoff, = struct.unpack_from('<I', elf, 32)
    shsize, shnum = struct.unpack_from('<HH', elf, 46)
    heads = [struct.unpack_from('<10I', elf, shoff + i * shsize) for i in range(shnum)]
    for h in heads:
        if h[1] == 2:
            names = heads[h[6]][4]
            for s in range(h[4], h[4] + h[5], 16):
                n, value = struct.unpack_from('<2I', elf, s)
                if elf[names + n:names + n + len(name) + 1] == name + b'\0':
                    return value - 0xC00000
    raise KeyError(name)


def touching(wad, rom):
    """p_maputl.c, P_StaysSettled: for each level a byte for each of its map things, 0 if its box where the map has it
    touches lines to no sector but its own, otherwise which of the words behind these has where a list of them is,
    which ends with 255. A line that only may touch it counts."""
    info = symbol(b'mobjinfo')
    count, directory = struct.unpack_from('<2I', wad, 4)
    lumps, level, out = {}, None, {}
    for i in range(count):
        a, size, name = struct.unpack_from('<2I8s', wad, directory + i * 16)
        name = name.rstrip(b'\0')
        if re.match(br'E1M[1-9]$', name):
            level = name[3] - 48
        lumps[level, name] = a, size
    for level in range(1, 10):
        at = lumps[[k for k in lumps if k[1] == b'E1M%dTL' % level][0]][0]
        n, = struct.unpack_from('<H', wad, at)
        things, = struct.unpack_from('<I', wad, at + 20)
        lines = []
        a, size = lumps[level, b'LINEDEFS']
        segs, ssectors = lumps[level, b'SEGS'], lumps[level, b'SSECTORS'][0]
        sides = {}
        for s in range(segs[0], segs[0] + segs[1], 18):
            sides.setdefault(struct.unpack_from('<H', wad, s + 14)[0], set()).update(wad[s + 16:s + 18])
        for k in range(size // 32):
            if wad[a + 32 * k + 28] & 4:
                lines.append(struct.unpack_from('<4h', wad, a + 32 * k) + (sides[k],))
        which, lists = bytearray(), []
        for t in range(at + things, at + things + 14 * n, 14):
            x, y, kind = struct.unpack_from('<2hB', wad, t)
            r = struct.unpack_from('<i', rom, info + 46 * kind + 4)[0] / 65536 + 1
            own = wad[segs[0] + 18 * struct.unpack_from('<h', wad, ssectors + 4 * struct.unpack_from('<h', wad, t + 12)[0] + 2)[0] + 16]
            met = set()
            for x1, y1, x2, y2, both in lines:
                if max(x1, x2) < x - r or min(x1, x2) > x + r or max(y1, y2) < y - r or min(y1, y2) > y + r:
                    continue
                d = [(v - y1) * (x2 - x1) - (u - x1) * (y2 - y1) for u in (x - r, x + r) for v in (y - r, y + r)]
                if min(d) <= 0 <= max(d):
                    met |= both
            met = bytes(sorted(met - {own})) + b'\xff'
            if len(met) == 1:
                which.append(0)
                continue
            if met not in lists:
                lists.append(met)
            which.append(lists.index(met) + 1)
        assert len(lists) < 256
        at = n + 2 * len(lists)
        for met in lists:
            which += struct.pack('<H', at)
            at += len(met)
        out[level] = bytes(which) + b''.join(lists)
    return out


CLEAR = 20  # radius


def allsleepers(wad, rom, at, data):
    """think.S: from at on for each of the maps 1 to 9 where its sleepers() are, then these."""
    count, directory = struct.unpack_from('<2I', wad, 4)
    lumps = {}
    for i in range(count):
        a, size, name = struct.unpack_from('<2I8s', wad, directory + i * 16)
        lumps[name.rstrip(b'\0')] = a
    out, in_data = bytearray(40), 0
    for level in range(1, 10):
        n, k = struct.unpack_from('<2H', data, in_data)     # as apart() reads it
        groups = data[in_data + 4:in_data + 4 + n]
        in_data += 4 + n + 18 * k + 128
        gl = lumps[b'E1M%dGL' % level]
        subsectors, sectors = struct.unpack_from('<H', wad, gl + 2)[0], gl + struct.unpack_from('<I', wad, gl + 12)[0]
        assert subsectors == n
        struct.pack_into('<I', out, 4 * level, 0xC00000 + at + len(out))
        out += sleepers(wad, lumps[b'E1M%dTL' % level], wad[sectors:sectors + n], groups)
    assert in_data == len(data)
    assert all(struct.unpack_from('<9I', out, 4)) and set(rom[at:at + len(out)]) == {255} and at + len(out) <= 0x3DE400
    rom[at:at + len(out)] = out
    print('sleepers: %d bytes' % len(out))


def sleepers(wad, tl, sectors, groups):
    """For each skill group and each map thing that thinks, its type * 16, where its loadthing_t is, its sector, and
    in the next byte its subsector's group for P_Apart; before these where each skill group's begin."""
    head = struct.unpack_from('<4H3H3H4L3L', wad, tl)
    out = bytearray(6)
    for group in range(3):
        struct.pack_into('<H', out, 2 * group, len(out))
        for t in struct.unpack_from('<%dh' % head[7 + group], wad, tl + head[14 + group]):
            thing = tl + head[10] + 14 * t
            subsector = struct.unpack_from('<h', wad, thing + 12)[0]
            out += struct.pack('<2H4B', wad[thing + 4] << 4, 14 * t, sectors[subsector], groups[subsector], 0, 0)
    return bytes(out)


def clear(wad, rom):
    """move.S: for each level which 16 x 16 cells, counted from the blockmap's corner, have no line within CLEAR of any
    place in them, so that P_CheckPosition needn't look for one. Its width in bytes and its height, then a bit for each
    cell. They go behind the whole-screen pictures; from 0x3DFFA4 on is where."""
    count, directory = struct.unpack_from('<2I', wad, 4)
    lumps, level = {}, None
    for i in range(count):
        a, size, name = struct.unpack_from('<2I8s', wad, directory + i * 16)
        name = name.rstrip(b'\0')
        if re.match(br'E1M[1-9]$', name):
            level = name[3] - 48
        lumps[level, name] = a, size
    out = []
    for level in range(1, 10):
        ox, oy, w, h = struct.unpack_from('<4h', wad, lumps[level, b'BLOCKMAP'][0])
        rows = [[1] * (8 * w) for _ in range(8 * h)]
        a, size = lumps[level, b'LINEDEFS']
        r = CLEAR + 1
        for k in range(size // 32):
            x1, y1, x2, y2 = struct.unpack_from('<4h', wad, a + 32 * k)
            for v in range(max(0, (min(y1, y2) - oy - r) // 16 - 1), min(8 * h, (max(y1, y2) - oy + r) // 16 + 2)):
                ys = oy + 16 * v - r, oy + 16 * v + 16 + r
                for u in range(max(0, (min(x1, x2) - ox - r) // 16 - 1), min(8 * w, (max(x1, x2) - ox + r) // 16 + 2)):
                    xs = ox + 16 * u - r, ox + 16 * u + 16 + r
                    if max(x1, x2) < xs[0] or min(x1, x2) > xs[1] or max(y1, y2) < ys[0] or min(y1, y2) > ys[1]:
                        continue
                    d = [(x - x1) * (y2 - y1) - (y - y1) * (x2 - x1) for x in xs for y in ys]
                    if min(d) <= 0 <= max(d):
                        rows[v][u] = 0
        out.append((struct.pack('<2H', w, 8 * h) + bytes(sum(row[8 * x + u] << u for u in range(8)) for row in rows for x in range(w)), 0xA0 + 4 * level))
        out.append((bytes(cells(wad, lumps[level, b'BLOCKMAP'][0], *lumps[level, b'NODES'])), 0xC4 + 4 * level))
    holes = [[a + 0x9600, a + 0x10000] for a in (0x2C0000, 0x2D0000, 0x2E0000, 0x2F0000, 0x300000, 0x310000, 0x320000)]
    assert all(not any(rom[a:b]) for a, b in holes)
    for part, entry in sorted(out, reverse=True, key=lambda o: len(o[0])):
        hole = [h for h in holes if h[1] - h[0] >= len(part)][0]
        rom[hole[0]:hole[0] + len(part)] = part
        struct.pack_into('<I', rom, 0x3DFF00 + entry, 0xC00000 + hole[0])
        hole[0] += len(part)
    print('clear and quarter cells: %d bytes' % sum(len(o[0]) for o in out))


def apart(data, rom, touched, behind):
    """p_sight.c, P_Apart: build/pvs has found which subsectors one-sided lines always hide from each other. From
    0x3DFF00 on for each of the maps 1 to 9 where its groups and their rows are; these fill what is left."""
    holes = []
    for a, b in (0x380000, 0x390000), (0xA000, 0x10000), (0x3DE400, 0x3DFF00):
        used = [i for i in range(a, b) if rom[i] != 255]
        holes.append([used[-1] + 1 if used else a, b])  # behind the program
    used = [i for i in range(0x3E0000, 0x3E1000) if rom[i] != 255]
    holes += [[used[-1] + 17 if used else 0x3E0000, 0x3E1000], [behind, 0x3F0000]]  # before and behind sights()
    print('free:', [(hex(a), b - a) for a, b in holes])
    assert set(rom[behind:0x3F0000]) == {255}
    assert set(rom[0x3DFF00:0x3E0000]) == {255}
    at, parts = 0, []
    for level in range(1, 10):
        n, k = struct.unpack_from('<2H', data, at)
        at += 4
        for which, size in enumerate((n, 18 * k, 128)):
            parts.append((size, 16 * level + 4 * which, data[at:at + size]))
            at += size
        parts.append((len(touched[level]), 16 * level + 12, touched[level]))
    assert at == len(data)
    for size, entry, part in sorted(parts, reverse=True):
        room = [h for h in holes if h[1] - h[0] >= size]
        assert room, 'no room for the tables of what is apart'
        hole = min(room, key=lambda h: h[1] - h[0])
        a = hole[0]
        hole[0] += size
        assert set(rom[a:a + size]) == {255} and a >> 16 == a + size - 1 >> 16
        rom[a:a + size] = part
        struct.pack_into('<I', rom, 0x3DFF00 + entry, 0xC00000 + a)


allsleepers(wad, rom, 0x3D9000, open(re.sub(r'mkrom\.py$', 'apart.bin', __file__), 'rb').read())
table = sights(wad, 0x1000)
assert rom[0x3E1000:0x3E1000 + len(table)].count(255) == len(table)
rom[0x3E1000:0x3E1000 + len(table)] = table
apart(open(re.sub(r'mkrom\.py$', 'apart.bin', __file__), 'rb').read(), rom, touching(wad, rom), 0x3E1000 + len(table))
clear(wad, rom)
rom[0x7FDC:0x7FE0] = b'\xff\xff\0\0'
s = sum(rom) & 0xFFFF
rom[0x7FDC:0x7FE0] = bytes([~s & 255, ~s >> 8 & 255, s & 255, s >> 8])
open(sys.argv[5], 'wb').write(rom)
print('SA-1 program: %d bytes' % used)
