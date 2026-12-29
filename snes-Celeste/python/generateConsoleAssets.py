#!/usr/bin/env python
"""Build the graphics, room and audio data for the Game Boy, Master System and
Genesis ports from the PICO-8 sprite sheet, map and sound dumps.

Output: src/assets/{common,gb,sms,genesis}/*.c and src/assets/common/*.h

With --old-site: the same for Celeste Old Site (see oldSite.py), in src/assets/oldsite.
With names of consoles too (gb, sms, ...): only the data of those, and the shared data.
"""
import base64
import json
import re
import struct
import sys
import zlib
from itertools import combinations
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
OLD_SITE = "--old-site" in sys.argv[1:]
if OLD_SITE:
    import oldSite
OUT = HERE.parent / "src" / "assets" / ("oldsite" if OLD_SITE else "")
# From a target's folder there.
DATA_BANKS = '#include "../../data_banks.h"\n' if OLD_SITE else '#include "../data_banks.h"\n'

PICO8_RGB = [
    (0x00, 0x00, 0x00), (0x1D, 0x2B, 0x53), (0x7E, 0x25, 0x53), (0x00, 0x87, 0x51),
    (0xAB, 0x52, 0x36), (0x5F, 0x57, 0x4F), (0xC2, 0xC3, 0xC7), (0xFF, 0xF1, 0xE8),
    (0xFF, 0x00, 0x4D), (0xFF, 0xA3, 0x00), (0xFF, 0xEC, 0x27), (0x00, 0xE4, 0x36),
    (0x29, 0xAD, 0xFF), (0x83, 0x76, 0x9C), (0xFF, 0x77, 0xA8), (0xFF, 0xCC, 0xAA),
]
# Game Boy shade of each PICO-8 colour, 0 = black .. 3 = white.
DMG_SHADE = [0, 1, 1, 1, 1, 1, 2, 3, 2, 2, 3, 2, 2, 2, 2, 3]

ROOM_COUNT = 32
DRAWN_FLAGS = 0x02 | 0x04  # sprite flags the game's map() calls draw

# Extra 8x8 sprites the PICO-8 game draws with shapes or text. Must match common.h.
EXTRA_SPRITES = {
    128: [".888....", "88888...", "88888...", "88888...", ".888...."],  # hair, big
    129: [".8......", "888.....", ".8......"],                          # hair, small
    130: ["7......."],                                                  # snow, small
    131: ["77......", "77......"],                                      # snow, big
    132: ["77..777.", ".7..7.7.", ".7..7.7.", ".7..7.7.", "777.777."],  # "10"
    133: ["777.777.", "7.7.7.7.", "7.7.7.7.", "7.7.7.7.", "777.777."],  # "00"
    134: ["EEE.....", "EEE.....", "EEE....."],                          # death spark
}
SPRITE_COUNT = 135

PLAYER_TILES = list(range(1, 8))
HAIR_TILES = [128, 129]
SPRITE_TILES = (PLAYER_TILES + [8, 9, 10, 11, 12, 13, 14, 15, 20, 22, 26, 28, 29, 30, 31,
                                45, 46, 47, 102, 118, 119, 120] + sorted(EXTRA_SPRITES))
SPRITE_FLIPS = PLAYER_TILES + [8, 9, 10, 45, 46, 47]  # drawn mirrored too

# Background tiles that objects put into a room, on top of the room's own map.
OBJECT_TILES = {
    18: [18, 19], 23: [23, 24, 25], 64: [64, 65, 80, 81], 96: [96, 97, 112, 113],
}

# Badeline: Madeline's pictures in other colours. Consoles that draw a picture in
# one colour need to know.
BADELINE_TILES, BADELINE_HAIR_TILES = [], []
NEVER_WITH_BADELINE = []  # the orb and the telephone
if OLD_SITE:
    OBJECT_TILES.update(oldSite.OBJECT_TILES)
    BADELINE_TILES, BADELINE_HAIR_TILES = oldSite.BADELINE_TILES, oldSite.BADELINE_HAIR_TILES
    NEVER_WITH_BADELINE = [102, 118, 119, 120]
    SPRITE_COUNT = oldSite.SPRITE_COUNT
    SPRITE_TILES += BADELINE_TILES + BADELINE_HAIR_TILES
    SPRITE_FLIPS = SPRITE_FLIPS + BADELINE_TILES

ALL_OBJECT_TILES = sorted({t for tiles in OBJECT_TILES.values() for t in tiles})
SKIPPED_OBJECTS = {60, 62, 71, 86, 87, 97}  # part of the map, or part of a bigger object


# ---------------------------------------------------------------- input

def load_sheet():
    extra = []
    for t in sorted(EXTRA_SPRITES):
        rows = [row.ljust(8, ".") for row in EXTRA_SPRITES[t]] + ["." * 8] * 8
        extra.append([[0 if c == "." else int(c, 16) for c in row] for row in rows[:8]])
    if OLD_SITE:
        return oldSite.load_sheet(extra)

    image = Image.open(HERE / "baseCelesteSpriteSheet.png").convert("RGB")
    lookup = {rgb: i for i, rgb in enumerate(PICO8_RGB)}

    def nearest(rgb):
        if rgb not in lookup:
            lookup[rgb] = min(range(16), key=lambda i: distance(rgb, PICO8_RGB[i]))
        return lookup[rgb]

    tiles = []
    for t in range(128):
        ox, oy = (t % 16) * 8, (t // 16) * 8
        tiles.append([[nearest(image.getpixel((ox + x, oy + y))) for x in range(8)] for y in range(8)])
    return tiles + extra


def distance(a, b):
    return 3 * (a[0] - b[0]) ** 2 + 6 * (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2


def load_map():
    layer = json.loads((HERE / "baseCelesteTileMap.json").read_text())["layers"][0]
    cells = struct.unpack("<8192I", zlib.decompress(base64.b64decode(layer["data"])))
    return [max(0, (cell & 0xFFFF) - 1) for cell in cells]


def numbers(text, name):
    match = re.search(re.escape(name) + r"\[[^=]*=\s*\{(.*?)\};", text, re.S)
    if not match:
        return []
    body = re.sub(r"//.*", "", match.group(1))
    return [int(n, 0) for n in re.findall(r"0x[0-9a-fA-F]+|\d+", body)]


def load_rooms():
    """Tiles, collision, objects and spawn point of every room."""
    game_map = load_map()
    rooms, tile_collision = [], [0] * 128
    for n in range(1, ROOM_COUNT + 1):
        snes = (HERE / f"tilemap_level{n}.h").read_text()
        nes = (HERE / f"tilemap_level{n}_nes.h").read_text()
        rx, ry = ((n - 1) % 8) * 16, ((n - 1) // 8) * 16
        tiles = [game_map[(ry + y) * 128 + rx + x] for y in range(16) for x in range(16)]
        for tile, flags in zip(tiles, numbers(snes, f"collision_level{n}")):
            assert tile_collision[tile] in (0, flags), (n, tile, flags)
            tile_collision[tile] = tile_collision[tile] or flags
        # The NES lists put springs first, which linking them to falling blocks needs.
        found = numbers(nes, f"object_level{n}")
        objects = [tuple(found[i:i + 3]) for i in range(0, len(found) - 2, 3)]
        objects = [o for o in objects if o[0] and o[0] not in SKIPPED_OBJECTS]
        assert len(objects) <= 13
        spawn = [int(re.search(rf"SPAWN_{a}_LEVEL{n}\s+(\d+)", snes).group(1)) for a in "XY"]
        rooms.append(dict(tiles=tiles, objects=objects, spawn=spawn))
    return rooms, tile_collision


def hide_undrawn_tiles(rooms, tile_flags):
    for room in rooms:
        room["tiles"] = [t if tile_flags[t] & DRAWN_FLAGS else 0 for t in room["tiles"]]


def is_symmetric(tile):
    return all(row == row[::-1] for row in tile)


def load_tile_flags():
    # Sprite flags of the cartridge (its __gff__ section), 32 per row.
    rows = [
        "00000000000000000000000000000000" "04020000000000000000000200000000",
        "03030303030303030404040202000000" "03030303030303030404040202020202",
        "00001313131302020302020202020002" "00001313131302020402020202020202",
        "00001313131300040402020202020202" "00001313131300000002020202020202",
    ]
    data = bytes.fromhex("".join(rows))
    assert len(data) == 128
    return data


def load_font():
    data = (HERE / "pico8_font_rows.bin").read_bytes()
    return [list(data[c * 8:c * 8 + 8]) for c in range(128)]


# ---------------------------------------------------------------- output

def c_array(name, data, ctype="uint8_t"):
    lines = [f"const {ctype} {name}[{len(data)}] = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{v:02X}" for v in data[i:i + 16]) + ",")
    lines.append("};\n")
    return "\n".join(lines)


def write_source(path, bank, arrays, include="", segment=None):
    text = "// Made by python/generateConsoleAssets.py. Do not edit.\n"
    if bank is not None:
        # The data banks of the Sega consoles appear at 0x8000, not where its code banks do.
        text += f"#if defined(__SMS__) || defined(__GAMEGEAR__)\n#pragma constseg LIT_{bank}\n#elif defined(__GAMEBOY__)\n#pragma bank {bank}\n"
        if segment is not None:
            text += f"#elif defined(__SG1000__) || defined(__COLECO__) || defined(__MSX__)\n#pragma constseg {segment}\n"
        text += "#endif\n"
    elif segment is not None:
        text += f"#pragma constseg {segment}\n"
    text += "#include <stdint.h>\n" + include + "\n" + "\n".join(arrays)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, newline="\n")


# ---------------------------------------------------------------- Game Boy

def count_colours(tile):
    counts = {}
    for row in tile:
        for c in row:
            if c is not None:
                counts[c] = counts.get(c, 0) + 1
    return counts


def recolour_error(counts, palette):
    """How wrong a tile looks when it may only use the colours in `palette`."""
    return sum(n * min(distance(PICO8_RGB[c], PICO8_RGB[p]) for p in palette) for c, n in counts.items())


def pack_palettes(tiles, limit, size):
    """Choose at most `limit` palettes of `size` colours for the tiles, joining
    the two palettes that lose the least until few enough are left."""
    groups = []  # (palette, colour counts of the tiles using it)
    for tile in tiles:
        counts = count_colours(tile)
        groups.append((best_palette([counts], size), [counts]))
    known = {}  # what joining two groups costs, by their identity; groups never change

    def join(a, b):
        if (id(a), id(b)) not in known:
            users = a[1] + b[1]
            palette = best_palette(users, size)
            loss = (sum(recolour_error(c, palette) for c in users)
                    - sum(recolour_error(c, g[0]) for g in (a, b) for c in g[1]))
            known[id(a), id(b)] = (loss, palette, users, a, b)  # keeps a and b, so their ids stay theirs
        return known[id(a), id(b)]

    while True:
        joins = []
        for a, b in combinations(range(len(groups)), 2):
            loss, palette, users, _, _ = join(groups[a], groups[b])
            joins.append((loss, a, b, palette, users))
        if not joins:
            break
        loss, a, b, palette, users = min(joins, key=lambda j: j[:3])
        if loss > 0 and len(groups) <= limit:
            break
        groups = [g for i, g in enumerate(groups) if i not in (a, b)] + [(palette, users)]
    return [sorted(palette) for palette, _ in groups]


def best_palette(users, size):
    """The colours the tiles use, without the ones they can best do without."""
    colours = {c for counts in users for c in counts}
    while len(colours) > size:
        drop = min(sorted(colours - {0}),
                   key=lambda c: sum(recolour_error(counts, colours - {c}) for counts in users))
        colours -= {drop}
    return frozenset(colours)


def with_palette(tile, palettes):
    """The best palette for a tile, and the tile in that palette's colour numbers."""
    counts = count_colours(tile)
    best = min(range(len(palettes)), key=lambda i: recolour_error(counts, palettes[i]))
    palette = palettes[best]

    def nearest(c):
        return min(range(len(palette)), key=lambda i: distance(PICO8_RGB[c], PICO8_RGB[palette[i]]))
    return best, [[nearest(c) if c is not None else None for c in row] for row in tile]


def gb_tile(tile):
    out = []
    for row in tile:
        out.append(sum(((c >> 0) & 1) << (7 - x) for x, c in enumerate(row)))
        out.append(sum(((c >> 1) & 1) << (7 - x) for x, c in enumerate(row)))
    return out


def rgb555(colour):
    r, g, b = (v >> 3 for v in PICO8_RGB[colour])
    return r | (g << 5) | (b << 10)


GB_PLAYER_COLOURS = {0: 0, 1: 0, 8: 1, 3: 2, 7: 3, 15: 3}  # hair, clothes, skin
GB_FRAME_TILE = 135  # dither pattern around the room


def build_gb(tiles, font, background_tiles):
    frame = [[1 if (x + y) % 2 else 0 for x in range(8)] for y in range(8)]
    background = {t: tiles[t] for t in background_tiles}
    background[GB_FRAME_TILE] = frame

    text = [[0, 7] * 4] * 8
    bg_palettes = pack_palettes(list(background.values()) + [text], 8, 4)

    bg_dmg, bg_cgb, bg_attributes = [], [], []
    for t in range(GB_FRAME_TILE + 1):
        tile = background.get(t)
        palette, coloured = with_palette(tile, bg_palettes) if tile else (0, tiles[0])
        bg_attributes.append(palette)
        if t < 128 or tile:
            bg_dmg += gb_tile([[DMG_SHADE[c] for c in row] for row in tile or tiles[0]])
            bg_cgb += gb_tile(coloured)

    # Sprites. Palette 0 is the player's: hair, clothes, skin.
    others = [t for t in SPRITE_TILES if t not in PLAYER_TILES + HAIR_TILES]
    solid = {t: [[c or None for c in row] for row in tiles[t]] for t in others}
    sprite_palettes = pack_palettes(solid.values(), 7, 3)
    sp_dmg, sp_cgb, sp_attributes = [], [], []
    for t in range(SPRITE_COUNT):
        if t in PLAYER_TILES + HAIR_TILES:
            tile = gb_tile([[GB_PLAYER_COLOURS[c] for c in row] for row in tiles[t]])
            sp_dmg += tile
            sp_cgb += tile
            sp_attributes.append(0x10)  # OBP1 on the original Game Boy
        elif t in others:
            palette, coloured = with_palette(solid[t], sprite_palettes)
            sp_dmg += gb_tile([[DMG_SHADE[c] for c in row] for row in tiles[t]])
            sp_cgb += gb_tile([[0 if c is None else c + 1 for c in row] for row in coloured])
            sp_attributes.append(palette + 1)
        else:
            sp_dmg += [0] * 16
            sp_cgb += [0] * 16
            sp_attributes.append(0)

    def colours(palettes, first):
        out = []
        for p in palettes:
            p = first + [rgb555(c) for c in p]
            out += p + [0] * (4 - len(p))
        return out

    bg_colours = colours(bg_palettes, [])
    sprite_colours = colours([[8, 3, 15]] + sprite_palettes, [0])
    text_palette, coloured = with_palette(text, bg_palettes)
    white = coloured[0][1]

    write_source(OUT / "gb" / "tiles.c", 3, [
        c_array("gbBackgroundTiles", bg_dmg), c_array("gbSpriteTiles", sp_dmg),
        c_array("gbcBackgroundTiles", bg_cgb), c_array("gbcSpriteTiles", sp_cgb),
        c_array("gbcBackgroundPalettes", bg_colours + [0] * (32 - len(bg_colours)), "uint16_t"),
        c_array("gbcSpritePalettes", sprite_colours + [0] * (32 - len(sprite_colours)), "uint16_t"),
        c_array("gbFont", narrow_font(font)),
    ])
    write_source(OUT / "gb" / "tables.c", None, [
        c_array("gbcTileAttributes", bg_attributes), c_array("gbcSpriteAttributes", sp_attributes),
        f"const uint8_t gbcTextAttribute = {text_palette};\n",
        f"const uint8_t gbcTextColour = {white};\n",
    ])
    print(f"Game Boy: {len(bg_palettes)} background and {len(sprite_palettes) + 1} sprite palettes")


# ---------------------------------------------------------------- Master System and Genesis

def double(tile):
    return [[c for c in row for _ in range(2)] for row in tile for _ in range(2)]


def quarter(big, x, y):
    return [row[x * 8:x * 8 + 8] for row in big[y * 8:y * 8 + 8]]


def sms_tile(tile):
    return [sum(((c >> plane) & 1) << (7 - x) for x, c in enumerate(row))
            for row in tile for plane in range(4)]


def genesis_tile(tile):
    return [(row[x] << 4) | row[x + 1] for row in tile for x in range(0, 8, 2)]


def rgb222(colour):
    r, g, b = (round(v * 3 / 255) for v in PICO8_RGB[colour])
    return r | (g << 2) | (b << 4)


def genesis_colour(colour):
    r, g, b = (round(v * 7 / 255) for v in PICO8_RGB[colour])
    return (b << 9) | (g << 5) | (r << 1)


def tall_font(font):
    """Every character at double size: an upper and a lower 8x8 tile, one bit per pixel."""
    tiles, index = [bytes(8)], []
    for c in range(32, 128):
        rows = [r for row in font[c] for r in (row, row)]
        rows = [sum((((r >> (7 - x // 2)) & 1) << (7 - x)) for x in range(8)) for r in rows]
        for half in (bytes(rows[:8]), bytes(rows[8:16])):
            if half not in tiles:
                tiles.append(half)
            index.append(tiles.index(half))
    return [b for t in tiles for b in t], index


def spare_colour(tiles):
    """A sprite colour nothing else uses, for the player's hair."""
    used = {c for t in SPRITE_TILES for row in tiles[t] for c in row}
    return next(c for c in (5, 2, 1, 4, 13, 11) if c not in used)


def recolour_hair(tiles, hair):
    out = [[row[:] for row in tile] for tile in tiles]
    for t in PLAYER_TILES + HAIR_TILES:
        out[t] = [[hair if c == 8 else c for c in row] for row in tiles[t]]
    return out


def build_sms(tiles, font, background_tiles, rooms, hair):
    index, data = [0xFF] * 128, []
    for t in background_tiles:
        index[t] = len(data) // 128
        big = double(tiles[t])
        for x, y in ((0, 0), (1, 0), (0, 1), (1, 1)):
            data += sms_tile(quarter(big, x, y))
    assert len(data) <= 0x4000

    # Sprites are 8x16 pairs. Empty halves are left out: only 8 fit on a line.
    pairs, left, right = [], [0xFF] * (SPRITE_COUNT * 2), [0xFF] * (SPRITE_COUNT * 2)
    for t in [t for t in SPRITE_TILES if t not in NEVER_WITH_BADELINE]:
        if t in BADELINE_TILES[:1]:
            first_badeline_pair = len(pairs)
        for flip in range(2 if t in SPRITE_FLIPS else 1):
            tile = [row[::-1] for row in tiles[t]] if flip else tiles[t]
            big = double(tile)
            for x, side in ((0, left), (1, right)):
                pair = sms_tile(quarter(big, x, 0)) + sms_tile(quarter(big, x, 1))
                if any(pair):
                    if pair not in pairs:
                        pairs.append(pair)
                    side[t + flip * SPRITE_COUNT] = pairs.index(pair) * 2
    # Video memory is too small for all of Old Site's: these take Badeline's place in rooms without her.
    guests = []
    for t in NEVER_WITH_BADELINE:
        for x, side in ((0, left), (1, right)):
            pair = sms_tile(quarter(double(tiles[t]), x, 0)) + sms_tile(quarter(double(tiles[t]), x, 1))
            if any(pair):
                side[t] = (first_badeline_pair + len(guests)) * 2
                guests.append(pair)
    font_tiles, font_index = tall_font(font_for_consoles(font))
    font_count, sprite_count = len(font_tiles) // 8, len(pairs) * 2
    worst = max(4 * room_tile_count(room) for room in rooms)
    print(f"Master System: {sprite_count} sprite tiles, {font_count} font tiles, {worst} room tiles at most")
    assert sprite_count + font_count <= 256 and worst <= 192

    write_source(OUT / "sms" / "background.c", 3, [c_array("smsBackgroundTiles", data)])
    write_source(OUT / "sms" / "sprites.c", 4, [
        c_array("smsSpriteTiles", [b for pair in pairs for b in pair]),
        *([c_array("smsGuestTiles", [b for pair in guests for b in pair])] if guests else []),
        c_array("smsFontTiles", font_tiles),
    ])
    write_source(OUT / "sms" / "tables.c", None, [
        c_array("smsTileIndex", index),
        c_array("smsSpriteLeft", left), c_array("smsSpriteRight", right),
        c_array("smsFontIndex", font_index),
        c_array("smsPalette", [rgb222(c) for c in range(16)]),
        f"const uint8_t smsHairColour = {hair};\n",
        f"const uint8_t smsSpriteTileCount = {sprite_count};\n",
        f"const uint8_t smsFontTileCount = {font_count};\n",
        *([f"const uint8_t smsFirstGuestTile = {first_badeline_pair * 2};\n",
           f"const uint8_t smsGuestTileCount = {len(guests) * 2};\n"] if guests else []),
    ])


def rgb444(colour):
    r, g, b = (round(v * 15 / 255) for v in PICO8_RGB[colour])
    return r | (g << 4) | (b << 8)


def build_game_gear(tiles, font, background_tiles, hair):
    """The Master System's chip at the room's own size: one tile for each PICO-8 tile."""
    index, background = [0] * 128, []
    for number, t in enumerate(background_tiles):
        index[t] = number
        background += sms_tile(tiles[t])
    frame_tile = len(background_tiles)
    background += sms_tile([[1 if (x + y) % 2 else 0 for x in range(8)] for y in range(8)])

    sprites, sprite_index = [], [0xFF] * (SPRITE_COUNT * 2)
    for t in SPRITE_TILES:
        for flip in range(2 if t in SPRITE_FLIPS else 1):
            sprite_index[t + flip * SPRITE_COUNT] = len(sprites) // 32
            sprites += sms_tile([row[::-1] for row in tiles[t]] if flip else tiles[t])
    print(f"Game Gear: {frame_tile + 1} background tiles, {len(sprites) // 32} sprite tiles")
    assert frame_tile < 128

    write_source(OUT / "gg" / "tiles.c", 3, [
        c_array("ggBackgroundTiles", background), c_array("ggSpriteTiles", sprites),
        c_array("ggFont", narrow_font(font)),
    ])
    write_source(OUT / "gg" / "tables.c", None, [
        c_array("ggTileIndex", index), c_array("ggSpriteIndex", sprite_index),
        c_array("ggPalette", [rgb444(c) for c in range(16)], "uint16_t"),
        f"const uint8_t ggHairColour = {hair};\n",
        f"const uint8_t ggFrameTile = {frame_tile};\n",
        f"const uint8_t ggSpriteTileCount = {len(sprites) // 32};\n",
    ])


def narrow_font(font):
    """Characters 32 to 127, eight rows each, the four pixels of a row in the low bits."""
    return [sum(((row >> (7 - x)) & 1) << (3 - x) for x in range(4)) for c in range(32, 128) for row in font[c]]


def font_for_consoles(font):
    """Only the characters the game prints; the rest stay blank to save tiles."""
    used = set("abcdefghijklmnopqrstuvwxyz0123456789:-+ " + ("/" if OLD_SITE else ""))
    return [font[c] if chr(c) in used else [0] * 8 for c in range(128)]


def solid_dream_blocks(tiles):
    """Dream blocks with colour 15 for black, as colour 0 shows the sky (COLOUR_DREAM_BLACK in common.h)."""
    if not OLD_SITE:
        return tiles
    return [oldSite.recolour(tile, {0: 15}) if t in oldSite.DREAM_TILES else tile for t, tile in enumerate(tiles)]


def room_tile_count(room):
    needed = set(room["tiles"]) | {0}
    for kind, _, _ in room["objects"]:
        needed |= set(OBJECT_TILES.get(kind, []))
    return len(needed)


def build_genesis(tiles, font, background_tiles, hair):
    tiles = solid_dream_blocks(tiles)
    background, sprites = [], []
    for t in range(128):
        big = double(tiles[t] if t in background_tiles else tiles[0])
        for x, y in ((0, 0), (1, 0), (0, 1), (1, 1)):
            background += genesis_tile(quarter(big, x, y))
    for t in range(SPRITE_COUNT):
        big = double(tiles[t])
        for x, y in ((0, 0), (0, 1), (1, 0), (1, 1)):  # sprites go down first
            sprites += genesis_tile(quarter(big, x, y))
    font_tiles, font_index = tall_font(font_for_consoles(font))
    text = [genesis_tile([[7 if (row >> (7 - x)) & 1 else 15 for x in range(8)]
                          for row in font_tiles[i:i + 8]]) for i in range(0, len(font_tiles), 8)]
    align = "__attribute__((aligned(2))) "
    write_source(OUT / "genesis" / "tiles.c", None, [
        align + c_array("genesisBackgroundTiles", background),
        align + c_array("genesisSpriteTiles", sprites),
        align + c_array("genesisFontTiles", [b for t in text for b in t]),
        c_array("genesisFontIndex", font_index),
        c_array("genesisPalette", [genesis_colour(c) for c in range(16)], "uint16_t"),
        f"const uint16_t genesisFontTileCount = {len(text)};\n",
        f"const uint8_t genesisHairColour = {hair};\n",
    ])


# ---------------------------------------------------------------- PC Engine

def pce_colour(colour):
    r, g, b = (round(v * 7 / 255) for v in PICO8_RGB[colour])
    if colour == 5:
        r = g = b = 2  # rounding would turn the grey rock brown
    return (g << 6) | (r << 3) | b


def pce_tile(tile):
    def plane(n):
        return [sum(((c >> n) & 1) << (7 - x) for x, c in enumerate(row)) for row in tile]
    p = [plane(n) for n in range(4)]
    return ([b for pair in zip(p[0], p[1]) for b in pair] + [b for pair in zip(p[2], p[3]) for b in pair])


def pce_sprite(big):
    out = []
    for n in range(4):
        for row in big:
            word = sum(((c >> n) & 1) << (15 - x) for x, c in enumerate(row))
            out += [word & 0xFF, word >> 8]
    return out


def build_pce(tiles, font, background_tiles, hair):
    tiles = solid_dream_blocks(tiles)
    index, background = [0] * 128, []
    for number, t in enumerate(background_tiles):
        index[t] = number
        big = double(tiles[t])
        for x, y in ((0, 0), (1, 0), (0, 1), (1, 1)):
            background += pce_tile(quarter(big, x, y))
    half = 64 * 128  # what fits in one 8 KB bank
    sprites, sprite_index = [], [0] * SPRITE_COUNT
    for number, t in enumerate(SPRITE_TILES):
        sprite_index[t] = number
        sprites += pce_sprite(double(tiles[t]))
    font_tiles, font_index = tall_font(font_for_consoles(font))
    text = [b for i in range(0, len(font_tiles), 8)
            for b in pce_tile([[7 * ((row >> (7 - x)) & 1) for x in range(8)] for row in font_tiles[i:i + 8]])]
    write_source(OUT / "pce" / "tiles.c", None, [
        '__attribute__((section(".rom_bank7"))) ' + c_array("pceBackgroundTiles", background[:half]),
        '__attribute__((section(".rom_bank8"))) ' + c_array("pceMoreBackgroundTiles", background[half:]),
        '__attribute__((section(".rom_bank9"))) ' + c_array("pceSpriteTiles", sprites),
        '__attribute__((section(".rom_bank9"))) ' + c_array("pceFontTiles", text),
        c_array("pceTileIndex", index), c_array("pceSpriteIndex", sprite_index), c_array("pceFontIndex", font_index),
        c_array("pcePalette", [pce_colour(c) for c in range(16)], "uint16_t"),
        f"const uint16_t pceMoreBackgroundSize = {len(background) - half};\n",
        f"const uint16_t pceSpriteSize = {len(sprites)};\n",
        f"const uint16_t pceFontSize = {len(text)};\n",
        f"const uint8_t pceHairColour = {hair};\n",
    ])


# ---------------------------------------------------------------- SNES

def snes_colour(colour):
    r, g, b = (v >> 3 for v in PICO8_RGB[colour])
    return b << 10 | g << 5 | r


def build_snes_sound():
    """The sounds, for the SNES's own player (spc700/main.c)."""
    from types import SimpleNamespace
    import dumpP8Music_picotool as player
    music = oldSite.DATA[0x3100:0x3200]
    sounds = SimpleNamespace(sfx=SimpleNamespace(to_bytes=lambda: oldSite.DATA[0x3200:0x4300]))
    out = OUT / "snes" / "p8_music_data.h"
    player.generate_spc_data(None, player.parse_sfx_from_picotool(sounds), None, music, out)


def build_snes(tiles, font, background_tiles, hair):
    """For snes_common.c. Tiles are stored as on the PC Engine."""
    tiles = solid_dream_blocks(tiles)
    index, background = [0] * 128, []
    for number, t in enumerate(background_tiles):
        index[t] = number
        for x, y in ((0, 0), (1, 0), (0, 1), (1, 1)):
            background += pce_tile(quarter(double(tiles[t]), x, y))
    assert len(background_tiles) <= 128 and len(SPRITE_TILES) <= 128
    # Sprites side by side in a sheet of 16 x 32 tiles, as the console wants them.
    sheet, sprite_index = {}, [0] * SPRITE_COUNT
    for number, t in enumerate(SPRITE_TILES):
        sprite_index[t] = number
        first = (number // 8) * 32 + (number % 8) * 2
        for x, y in ((0, 0), (1, 0), (0, 1), (1, 1)):
            sheet[first + y * 16 + x] = pce_tile(quarter(double(tiles[t]), x, y))
    sprites = [b for n in range(max(sheet) + 1) for b in sheet.get(n, [0] * 32)]
    font_tiles, font_index = tall_font(font_for_consoles(font))
    text = [b for i in range(0, len(font_tiles), 8)
            for b in pce_tile([[7 * ((row >> (7 - x)) & 1) for x in range(8)] for row in font_tiles[i:i + 8]])]
    graphics = '__attribute__((section(".graphics"))) '
    write_source(OUT / "snes" / "tiles.c", None, [
        graphics + c_array("snesBackgroundTiles", background), graphics + c_array("snesSpriteTiles", sprites),
        graphics + c_array("snesFontTiles", text),
        c_array("snesTileIndex", index), c_array("snesSpriteIndex", sprite_index), c_array("snesFontIndex", font_index),
        c_array("snesPalette", [snes_colour(c) for c in range(16)], "uint16_t"),
        f"const uint16_t snesBackgroundSize = {len(background)};\n",
        f"const uint16_t snesSpriteSize = {len(sprites)};\n",
        f"const uint16_t snesFontSize = {len(text)};\n",
        f"const uint8_t snesHairColour = {hair};\n",
    ])
    build_snes_sound()


# ---------------------------------------------------------------- NES

# The console's colour for each of the PICO-8's.
NES_FOR_PICO8 = [0x0F, 0x01, 0x04, 0x0A, 0x07, 0x00, 0x10, 0x30, 0x16, 0x27, 0x28, 0x2A, 0x21, 0x03, 0x25, 0x36]


def nes_tile(tile):
    return [sum(((c >> n) & 1) << (7 - x) for x, c in enumerate(row)) for n in range(2) for row in tile]


def build_nes(tiles, font, background_tiles, rooms):
    """For nes_common.c. A tile is black and three colours, from one of four palettes; so are sprites."""
    def see_through(tile):
        return [[c or None for c in row] for row in tile]

    def coloured(tile, palettes):
        palette, numbers = with_palette(see_through(tile), palettes)
        return palette, [[0 if c is None else c + 1 for c in row] for row in numbers]

    # Each tile counts as many times as the rooms have it, but none for more than 40.
    uses = {t: min(40, 1 + sum(room["tiles"].count(t) for room in rooms)) for t in background_tiles}
    palettes = pack_palettes([see_through(tiles[t]) * uses[t] for t in background_tiles if t], 4, 3)
    palettes += [[1, 6, 7]] * (4 - len(palettes))
    text_palette = next(i for i, p in enumerate(palettes) if 7 in p)
    white = palettes[text_palette].index(7) + 1

    index, tile_palettes, background = [0] * 128, [0] * 128, []
    for number, t in enumerate(background_tiles):
        index[t] = number
        tile_palettes[t], pixels = coloured(tiles[t], palettes)
        for x, y in ((0, 0), (1, 0), (0, 1), (1, 1)):
            background += nes_tile(quarter(double(pixels), x, y))

    lists = []
    for room in rooms:
        needed = {0} | set(room["tiles"])
        for kind, _, _ in room["objects"]:
            needed |= set(OBJECT_TILES.get(kind, []))
        assert len(needed) <= 48, "too many tiles in a room"
        lists += sorted(needed) + [0xFF] * (48 - len(needed))

    # Madeline and Badeline have palettes of their own.
    badeline = BADELINE_TILES + BADELINE_HAIR_TILES
    others = [t for t in SPRITE_TILES if t not in PLAYER_TILES + HAIR_TILES + badeline]
    sprite_palettes = [[8, 3, 15], [2, 6, 8]] + pack_palettes([see_through(tiles[t]) for t in others], 2, 3)
    pairs, left, right, numbers = [], [0xFF] * SPRITE_COUNT, [0xFF] * SPRITE_COUNT, [0] * SPRITE_COUNT
    for t in SPRITE_TILES:
        first = 0 if t in PLAYER_TILES + HAIR_TILES else 1 if t in badeline else 2
        choices = sprite_palettes[first:first + 1] if first < 2 else sprite_palettes[2:]
        number, pixels = coloured(tiles[t], choices)
        numbers[t] = first + number
        for x, side in ((0, left), (1, right)):
            pair = nes_tile(quarter(double(pixels), x, 0)) + nes_tile(quarter(double(pixels), x, 1))
            if any(pair):
                if pair not in pairs:
                    pairs.append(pair)
                side[t] = pairs.index(pair) * 2 + 1  # from the second half of video memory
    assert len(pairs) <= 127

    font_tiles, font_index = tall_font(font_for_consoles(font))
    font_count = len(font_tiles) // 8
    text = [b for i in range(0, len(font_tiles), 8)
            for b in nes_tile([[white * ((row >> (7 - x)) & 1) for x in range(8)] for row in font_tiles[i:i + 8]])]
    first_font_tile = 256 - font_count
    assert max(len([t for t in lists[i:i + 48] if t != 0xFF]) for i in range(0, len(lists), 48)) * 4 <= first_font_tile
    colours = [NES_FOR_PICO8[c] for p in palettes + sprite_palettes for c in [0] + (p + [0] * 3)[:3]]
    print(f"NES: palettes {palettes}, sprites {sprite_palettes}, {len(pairs)} sprite tiles, {font_count} font tiles")

    graphics = '__attribute__((section(".bank2"))) '
    write_source(OUT / "nes" / "tiles.c", None, [
        graphics + c_array("nesBackgroundTiles", background), graphics + c_array("nesFontTiles", text),
        graphics + c_array("nesSpriteTiles", [b for pair in pairs for b in pair]),
        graphics + c_array("nesRoomTiles", lists),
        graphics + c_array("nesTileIndex", index), c_array("nesTilePalette", tile_palettes),
        c_array("nesSpriteLeft", left), c_array("nesSpriteRight", right), c_array("nesSpritePalette", numbers),
        c_array("nesFontIndex", font_index), c_array("nesPalettes", colours),
        c_array("nesPico8Colours", NES_FOR_PICO8),
        "const uint8_t nesHairEntry = 17;\n",
        f"const uint8_t nesTextPalette = {text_palette};\n",
        f"const uint8_t nesFirstFontTile = {first_font_tile};\n",
        f"const uint16_t nesFontSize = {len(text)};\n",
        f"const uint16_t nesSpriteSize = {len(pairs) * 32};\n",
    ])


# ---------------------------------------------------------------- Neo Geo

def neogeo_colour(colour):
    r, g, b = (v >> 3 for v in PICO8_RGB[colour])
    return ((r & 1) << 14 | (g & 1) << 13 | (b & 1) << 12 | (r >> 1) << 8 | (g >> 1) << 4 | (b >> 1))


def neogeo_sprite(big):
    """16 x 16, the right half first. The two graphics ROMs take turns, a byte each."""
    out = []
    for x0 in (8, 0):
        for row in big:
            planes = [sum(((c >> n) & 1) << x for x, c in enumerate(row[x0:x0 + 8])) for n in range(4)]
            out += [planes[0], planes[2], planes[1], planes[3]]
    return out


def neogeo_text_tile(tile):
    return [row[x] | (row[x + 1] << 4) for x in (4, 6, 0, 2) for row in tile]


def build_neogeo(tiles, font, background_tiles, hair):
    tiles = solid_dream_blocks(tiles)
    solid = [[1] * 16 for _ in range(16)]
    sprites = [neogeo_sprite(double(tiles[t] if t >= 128 or t in SPRITE_TILES or t in background_tiles else tiles[0]))
               for t in range(SPRITE_COUNT)] + [neogeo_sprite(solid)]
    font_tiles, font_index = tall_font(font_for_consoles(font))
    text = [neogeo_text_tile([[15] * 8] * 8)]  # for the border
    text += [neogeo_text_tile([[7 if (row >> (7 - x)) & 1 else 15 for x in range(8)]
                               for row in font_tiles[i:i + 8]]) for i in range(0, len(font_tiles), 8)]
    folder = OUT / "neogeo"
    folder.mkdir(parents=True, exist_ok=True)
    # The BIOS keeps the first 256 tiles of both kinds for itself.
    (folder / "sprites.bin").write_bytes(bytes(256 * 128) + bytes(b for t in sprites for b in t))
    (folder / "text.bin").write_bytes(bytes(256 * 32) + bytes(b for t in text for b in t))
    write_source(folder / "tables.c", None, [
        c_array("neogeoFontIndex", font_index),
        c_array("neogeoPalette", [neogeo_colour(c) for c in range(16)], "uint16_t"),
        f"const uint8_t neogeoHairColour = {hair};\n",
    ])


# ---------------------------------------------------------------- WonderSwan

def rgb444_red_first(colour):
    r, g, b = (round(v * 15 / 255) for v in PICO8_RGB[colour])
    return r << 8 | g << 4 | b


def build_wonderswan(tiles, font, background_tiles, hair_tiles, hair):
    """Tiles in four shades, the same as the Game Boy's, and in 16 colours, the same as the Master System's."""
    dither = [[1 if (x + y) % 2 else 0 for x in range(8)] for y in range(8)]
    solid = [[1] * 8] * 8
    background = [tiles[t] if t in background_tiles else tiles[0] for t in range(128)]
    drawn = PLAYER_TILES + HAIR_TILES + SPRITE_TILES

    shades, colours = [], []
    for tile in background + [dither, solid]:
        shades += gb_tile([[DMG_SHADE[c] for c in row] for row in tile])
    for tile in solid_dream_blocks(background) + [[[c or 15 for c in row] for row in dither], solid]:
        colours += sms_tile(tile)
    sprite_shades, sprite_colours = [], []
    for t in range(SPRITE_COUNT):
        shade = GB_PLAYER_COLOURS if t in PLAYER_TILES + HAIR_TILES else DMG_SHADE
        sprite_shades += gb_tile([[shade[c] for c in row] for row in tiles[t]]) if t in drawn else [0] * 16
        sprite_colours += sms_tile(hair_tiles[t]) if t in drawn else [0] * 32

    write_source(OUT / "wonderswan" / "tiles.c", None, [
        "FAR_DATA " + c_array("wsBackgroundTiles", shades), "FAR_DATA " + c_array("wsSpriteTiles", sprite_shades),
        "FAR_DATA " + c_array("wscBackgroundTiles", colours),
        "FAR_DATA " + c_array("wscSpriteTiles", sprite_colours),
        "FAR_DATA " + c_array("wsFont", narrow_font(font)),
        "FAR_DATA " + c_array("wscPalette", [rgb444_red_first(c) for c in range(16)], "uint16_t"),
        f"FAR_DATA const uint8_t wscHairColour = {hair};\n",
    ], include=DATA_BANKS)


# ---------------------------------------------------------------- Neo Geo Pocket

def ngp_tile(tile):
    """Two bits for each pixel. The right half of a row comes first."""
    return [sum((row[x + i] & 3) << (6 - 2 * i) for i in range(4)) for row in tile for x in (4, 0)]


def rgb444_blue_first(colour):
    r, g, b = (round(v * 15 / 255) for v in PICO8_RGB[colour])
    return b << 8 | g << 4 | r


def build_ngp(tiles, font, background_tiles):
    """Colour 0 is see-through, which leaves three for each tile."""
    def see_through(tile):
        return [[c or None for c in row] for row in tile]

    def coloured(tile, palettes, solid=False):
        palette, numbers = with_palette(tile if solid else see_through(tile), palettes)
        return palette, ngp_tile([[0 if c is None else c + 1 for c in row] for row in numbers])

    def colours(palettes):
        out = []
        for p in palettes:
            out += [0] + [rgb444_blue_first(c) for c in p] + [0] * (3 - len(p))
        return out + [0] * (64 - len(out))

    frame = ngp_tile([[1 if (x + y) % 2 else 2 for x in range(8)] for y in range(8)])
    solid = ngp_tile([[1] * 8] * 8)

    # The last background palette is for the text and the frame.
    dream = oldSite.DREAM_TILES if OLD_SITE else []  # their black hides the sky
    room_tiles = [tiles[t] if t in dream else see_through(tiles[t]) for t in range(128)]
    palettes = pack_palettes([room_tiles[t] for t in background_tiles], 15, 3)
    palettes += [[1]] * (15 - len(palettes)) + [[1, 0, 7]]
    shades, background, numbers = [], [], []
    for t in range(128):
        tile = tiles[t] if t in background_tiles else tiles[0]
        number, pixels = coloured(tile, palettes, t in dream)
        shades += ngp_tile([[DMG_SHADE[c] for c in row] for row in tile])
        background += pixels
        numbers.append(number)

    # Sprite palette 0 is the player's: hair, clothes, skin.
    others = [t for t in SPRITE_TILES if t not in PLAYER_TILES + HAIR_TILES]
    sprite_palettes = pack_palettes([see_through(tiles[t]) for t in others], 15, 3)
    sprite_shades, sprites, sprite_numbers = [], [], []
    for t in range(SPRITE_COUNT):
        if t in PLAYER_TILES + HAIR_TILES:
            pixels = shade = ngp_tile([[GB_PLAYER_COLOURS[c] for c in row] for row in tiles[t]])
            number = 0
        else:
            tile = tiles[t] if t in others else tiles[0]
            number, pixels = coloured(tile, sprite_palettes)
            number += 1
            shade = ngp_tile([[DMG_SHADE[c] for c in row] for row in tile])
        sprite_shades += shade
        sprites += pixels
        sprite_numbers.append(number)
    print(f"Neo Geo Pocket: {len(palettes)} background and {len(sprite_palettes) + 1} sprite palettes")

    write_source(OUT / "ngp" / "tiles.c", None, [
        c_array("ngpBackgroundTiles", shades + frame + solid), c_array("ngpSpriteTiles", sprite_shades),
        c_array("ngpcBackgroundTiles", background + frame + solid), c_array("ngpcSpriteTiles", sprites),
        c_array("ngpcBackgroundPalettes", numbers), c_array("ngpcSpritePalettes", sprite_numbers),
        c_array("ngpcBackgroundColours", colours(palettes), "uint16_t"),
        c_array("ngpcSpriteColours", colours([[8, 3, 15]] + sprite_palettes), "uint16_t"),
        c_array("ngpcPalette", [rgb444_blue_first(c) for c in range(16)], "uint16_t"),
        c_array("ngpFont", narrow_font(font)),
    ])


# ---------------------------------------------------------------- Atari Lynx

def lynx_line(pixels):
    """One line in the packets of the sprite hardware: a run of one colour, or up to 16 separate pixels.

    Colour 16 is a black pixel that must be drawn: it becomes pen 0, which a sprite
    that hides what is behind it draws too. Pen 0 at the end of a line is left out.
    """
    while pixels and pixels[-1] == 0:
        pixels = pixels[:-1]
    pixels = [c & 15 for c in pixels]
    best = [""] + [None] * len(pixels)  # the shortest bits for the first n pixels
    for end in range(1, len(pixels) + 1):
        for start in range(max(0, end - 16), end):
            part = pixels[start:end]
            choices = ["1" + f"{len(part) - 1:04b}" + "".join(f"{c:04b}" for c in part)]
            if len(set(part)) == 1 and len(part) > 1:  # a run of one would look like the end of the line
                choices.append("0" + f"{len(part) - 1:04b}" + f"{part[0]:04b}")
            for bits in choices:
                if best[end] is None or len(best[start] + bits) < len(best[end]):
                    best[end] = best[start] + bits
    bits = best[-1] + "0"  # the hardware goes wrong when the last bit of a byte is used
    bits += "0" * (-len(bits) % 8)
    data = [int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)]
    return [len(data) + 1] + data


def lynx_sprite(tile):
    return [b for row in tile for b in lynx_line(row)] + [0]


def build_lynx(tiles, font, background_tiles, hair):
    def pictures(numbers, size):
        """Pictures one after another, and where each number's starts. Unused numbers get the first."""
        data, offsets = [], [0] * size
        for t in numbers:
            offsets[t] = len(data)
            data += lynx_sprite(tiles[t])
        return data, offsets

    background, background_offsets = pictures(background_tiles, 128)
    sprites, sprite_offsets = pictures(SPRITE_TILES, SPRITE_COUNT)
    rows = narrow_font(font_for_consoles(font))
    letters, letter_offsets, known = [], [], {}
    for c in range(96):  # white on black, four pixels wide; characters that look the same share one picture
        picture = tuple(lynx_sprite([[7 * ((row >> (3 - x)) & 1) or 16 for x in range(4)] for row in rows[c * 8:c * 8 + 8]]))
        if picture not in known:
            known[picture] = len(letters)
            letters += picture
        letter_offsets.append(known[picture])
    write_source(OUT / "lynx" / "tiles.c", None, [
        c_array("lynxBackground", background), c_array("lynxBackgroundOffsets", background_offsets, "uint16_t"),
        c_array("lynxSprites", sprites), c_array("lynxSpriteOffsets", sprite_offsets, "uint16_t"),
        c_array("lynxLetters", letters), c_array("lynxLetterOffsets", letter_offsets, "uint16_t"),
        c_array("lynxPalette", [rgb444_blue_first(c) for c in range(16)], "uint16_t"),
        f"const uint8_t lynxHairPen = {hair};\n",
    ])
    print(f"Lynx: {len(background)} bytes of background and {len(sprites)} of sprites")


# ---------------------------------------------------------------- Atari 7800

# The nearest 7800 colour (hue * 16 + brightness) to each PICO-8 colour.
ATARI7800_FOR_PICO8 = [0x00, 0x92, 0x42, 0xB4, 0x35, 0x04, 0x0A, 0x0C, 0x44, 0x28, 0x1B, 0xC8, 0x98, 0x06, 0x48, 0x3B]

# Eight palettes of three colours (PICO-8 numbers). The room is drawn in 160A,
# where a run of tiles has one palette; sprites in 160B, where each pixel picks
# one of palettes 4 to 7. Palette 3 is for text and clouds, and colour 1 of
# palette 6 is the hair: these change, so tiles do not use them.
ATARI7800_PALETTES = [[5, 7, 12], [5, 6, 7], [3, 11, 8], [0, 1, 7],
                      [1, 2, 3], [4, 6, 7], [8, 8, 9], [10, 11, 15]]
ATARI7800_TILE_PALETTES = [0, 1, 2, 4, 5, 7]
ATARI7800_HAIR = (6, 1)
ATARI7800_CLOUD = (3, 2)


def build_a7800(tiles, font, background_tiles):
    def error(tile, palette):
        colours = ATARI7800_PALETTES[palette]
        return sum(min(distance(PICO8_RGB[c], PICO8_RGB[p]) for p in colours) for row in tile for c in row if c)

    def index_in(palette, c):
        colours = ATARI7800_PALETTES[palette]
        return 1 + min(range(3), key=lambda i: distance(PICO8_RGB[c], PICO8_RGB[colours[i]]))

    # Page p of a block holds line 7 - p of every picture: the chip counts the lines of a zone down.
    pages = [[0] * 256 for _ in range(8)]
    tile_char, tile_palette = [0] * 128, [0] * 128
    for number, t in enumerate(background_tiles):
        palette = min(ATARI7800_TILE_PALETTES, key=lambda p: error(tiles[t], p))
        tile_char[t], tile_palette[t] = number * 2, palette
        for y, row in enumerate(tiles[t]):
            for half in range(2):
                pixels = [index_in(palette, c) if c else 0 for c in row[half * 4:half * 4 + 4]]
                pages[7 - y][number * 2 + half] = pixels[0] << 6 | pixels[1] << 4 | pixels[2] << 2 | pixels[3]
    char = len(background_tiles) * 2

    # Text: one character a byte, white on black (palette 3).
    letter_char, known = [0] * 96, {}
    rows = narrow_font(font_for_consoles(font))
    for c in range(96):
        lines = tuple(tuple(3 if (row >> (3 - x)) & 1 else 1 for x in range(4)) for row in rows[c * 8:c * 8 + 8])
        if lines not in known:
            known[lines] = char
            for y, pixels in enumerate(lines):
                pages[7 - y][char] = pixels[0] << 6 | pixels[1] << 4 | pixels[2] << 2 | pixels[3]
            char += 1
        letter_char[c] = known[lines]
    cloud_char = char  # sixteen bytes of cloud colour, for clouds of any width
    for page in pages:
        page[cloud_char:cloud_char + 16] = [0xAA] * 16
    char += 16
    assert char <= 256, f"{char} characters"

    # Sprites, four bytes for each line of eight pixels; mirrored ones too.
    sprite_pages = [[0] * 256 for _ in range(8)]
    sprite_index, sprite_lines = [0xFF] * (SPRITE_COUNT * 2), [0] * SPRITE_COUNT
    slot = 0
    palette_of = {}
    for p in range(4, 8):
        for i, c in enumerate(ATARI7800_PALETTES[p]):
            if (p, i + 1) != ATARI7800_HAIR:
                palette_of.setdefault(c, (p, i + 1))
    palette_of[14] = palette_of[8]
    palette_of.setdefault(5, palette_of[1])  # Badeline
    for t in SPRITE_TILES:
        drawn = [y for y in range(8) if any(tiles[t][y])]
        sprite_lines[t] = (min(drawn) << 4 | max(drawn)) if drawn else 0
        no_room = OLD_SITE and t == 8  # the key's front: one picture too many
        for flip in range(2 if t in SPRITE_FLIPS and not no_room else 1):
            sprite_index[t + flip * SPRITE_COUNT] = slot * 4
            for y, row in enumerate(tiles[t]):
                row = row[::-1] if flip else row
                cells = [ATARI7800_HAIR if c == 8 and t in PLAYER_TILES + HAIR_TILES else palette_of[c] if c else (4, 0)
                         for c in row]
                for b in range(4):
                    (p0, c0), (p1, c1) = cells[b * 2], cells[b * 2 + 1]
                    sprite_pages[7 - y][slot * 4 + b] = c0 << 6 | (p0 - 4) << 2 | c1 << 4 | (p1 - 4)
            slot += 1
    assert slot <= 64, f"{slot} sprite pictures"

    colours = [ATARI7800_FOR_PICO8[c] for palette in ATARI7800_PALETTES for c in palette]
    gfx = '__attribute__((section(".gfx_{}"))) '
    write_source(OUT / "a7800" / "tiles.c", None, [
        gfx.format("tiles") + c_array("a7800Tiles", [b for page in pages for b in page]),
        gfx.format("sprites") + c_array("a7800Sprites", [b for page in sprite_pages for b in page]),
        c_array("a7800TileChar", tile_char), c_array("a7800TilePalette", tile_palette),
        c_array("a7800LetterChar", letter_char), f"const uint8_t a7800CloudChar = {cloud_char};\n",
        c_array("a7800SpriteIndex", sprite_index), c_array("a7800SpriteLines", sprite_lines),
        c_array("a7800Colours", colours), c_array("a7800Pico8Colours", ATARI7800_FOR_PICO8),
    ])
    print(f"Atari 7800: {char} characters, {slot} sprite pictures")


# ---------------------------------------------------------------- Atari 5200 and 400/800/XL/XE

# The nearest Atari colour (hue * 16 + brightness), for the 5200 and the 400/800/XL/XE, to each PICO-8 colour, as the a5200 emulator shows them.
ATARI_FOR_PICO8 = [0x00, 0x90, 0x50, 0xA2, 0xF2, 0x04, 0x0A, 0x0E, 0x46, 0x28, 0x1C, 0xC6, 0x98, 0x06, 0x5C, 0x3E]
ATARI_PALETTE_COUNT = 8
ATARI_PLAYER_COLOURS = ({8}, {3, 7, 15})  # hair, then the rest in the colour of skin; not the eyes


def luminance(pico8):
    r, g, b = PICO8_RGB[pico8]
    return 0.299 * r + 0.587 * g + 0.114 * b


def build_atari(tiles, font, background_tiles, rooms):
    """The room is a bitmap of four colours a pixel; each row of tiles picks one
    of a few palettes of three colours, and black."""
    def tile_colours(t):
        return [c for row in tiles[t] for c in row if c]

    def nearest(c, palette):
        return min(range(3), key=lambda i: distance(PICO8_RGB[c], PICO8_RGB[palette[i]]))

    def cost(colours, palette):
        return sum(distance(PICO8_RGB[c], PICO8_RGB[palette[nearest(c, palette)]]) ** 0.5 for c in colours)

    # Choose the palettes that suit the rows of all the rooms best, one at a time.
    rows = []
    for room in rooms:
        for y in range(16):
            colours = [c for t in room["tiles"][y * 16:y * 16 + 16] if t for c in tile_colours(t)]
            if colours:
                rows.append({c: colours.count(c) for c in set(colours)})
    candidates = list(combinations(range(1, 16), 3))
    costs = [[sum(n * cost([c], p) for c, n in row.items()) for p in candidates] for row in rows]
    best, palettes = [float("inf")] * len(rows), []
    for _ in range(ATARI_PALETTE_COUNT):
        pick = min(range(len(candidates)), key=lambda k: sum(min(b, r[k]) for b, r in zip(best, costs)))
        palettes.append(sorted(candidates[pick], key=luminance))
        best = [min(b, r[pick]) for b, r in zip(best, costs)]

    # Tiles for each palette, two bits a pixel; and how badly each palette suits each tile.
    tile_data, errors = [], []
    for palette in palettes:
        for t in background_tiles:
            for row in tiles[t]:
                pixels = [nearest(c, palette) + 1 if c else 0 for c in row]
                for half in (0, 4):
                    p = pixels[half:half + 4]
                    tile_data.append(p[0] << 6 | p[1] << 4 | p[2] << 2 | p[3])
    for t in background_tiles:
        errors += [min(255, round(cost(tile_colours(t), p) / 16)) for p in palettes]
    tile_number = [0] * 128
    for number, t in enumerate(background_tiles):
        tile_number[t] = number

    # Other sprites are drawn into the bitmap in the colours of the row they are on,
    # dark, middle or bright; shifted ahead of time to each of the four pixels of a byte.
    # For each picture and shift, four bytes: where its first drawn byte is, the first
    # drawn line * 16 + how many, the first drawn byte * 16 + how many.
    def slot(c):
        return 3 if luminance(c) > 165 else 2 if luminance(c) > 100 else 1
    soft = [t for t in SPRITE_TILES if t not in PLAYER_TILES + HAIR_TILES]
    sprite_data, sprite_index, sprite_shapes = [], [0xFF] * (SPRITE_COUNT * 2), []
    for t in soft:
        drawn = [y for y in range(8) if any(tiles[t][y])] or [0]
        for flip in range(2 if t in SPRITE_FLIPS else 1):
            sprite_index[t + flip * SPRITE_COUNT] = len(sprite_data) // 192
            for shift in range(4):
                start = len(sprite_data)
                used = [0, 0, 0]
                for row in tiles[t]:
                    row = row[::-1] if flip else row
                    pixels = [0] * shift + [slot(c) if c else 0 for c in row] + [0] * (4 - shift)
                    data = [pixels[i] << 6 | pixels[i + 1] << 4 | pixels[i + 2] << 2 | pixels[i + 3] for i in (0, 4, 8)]
                    mask = [0xFF ^ ((0xC0 if pixels[i] else 0) | (0x30 if pixels[i + 1] else 0)
                                    | (0x0C if pixels[i + 2] else 0) | (0x03 if pixels[i + 3] else 0)) for i in (0, 4, 8)]
                    sprite_data += data + mask
                    used = [u | (m != 0xFF) for u, m in zip(used, mask)]
                columns = [i for i in range(3) if used[i]] or [0]
                first = start + drawn[0] * 6 + columns[0]
                sprite_shapes += [first & 0xFF, first >> 8, drawn[0] << 4 | (drawn[-1] - drawn[0] + 1),
                                  columns[0] << 4 | (columns[-1] - columns[0] + 1)]

    # Madeline is two players, hair and skin.
    players = []
    for t in PLAYER_TILES:
        for flip in range(2):
            for colours in ATARI_PLAYER_COLOURS:
                for row in tiles[t]:
                    row = row[::-1] if flip else row
                    players.append(sum(0x80 >> x for x in range(8) if row[x] in colours))

    letters = [sum((0xC0 >> (2 * x)) for x in range(4) if row & (8 >> x)) for row in narrow_font(font_for_consoles(font))]
    # Each machine puts the tables in banks of its own (see data_banks.h): those for the room, and those for sprites.
    room, sprites = "ATARI_TILE_DATA ", "ATARI_SPRITE_DATA "
    write_source(OUT / "atari" / "tiles.c", None, [
        room + c_array("atariTiles", tile_data), sprites + c_array("atariSprites", sprite_data),
        room + c_array("atariLetters", letters), sprites + c_array("atariPlayers", players),
        room + c_array("atariTileNumber", tile_number), room + c_array("atariTileErrors", errors),
        room + f"const uint8_t atariTileCount = {len(background_tiles)};\n",
        sprites + c_array("atariSpriteIndex", sprite_index), sprites + c_array("atariSpriteShapes", sprite_shapes),
        c_array("atariPalettes", [ATARI_FOR_PICO8[c] for p in palettes for c in p]),
        c_array("atariPico8Colours", ATARI_FOR_PICO8),
    ], include=DATA_BANKS)
    print(f"Atari: palettes {palettes}, {len(sprite_data)} bytes of sprites, {len(tile_data)} of tiles")


# ---------------------------------------------------------------- Watara Supervision

SUPERVISION_PLAYER_GREYS = {1: 3, 3: 2, 7: 0, 8: 1, 15: 0}  # outline, clothes, white, hair, skin
SUPERVISION_HAIR_GREYS = [2, 0]  # blue or green, white; red is the grey in the pictures


def build_supervision(tiles, font, background_tiles):
    """A bitmap of four greys, 0 white to 3 black, four pixels a byte, the
    first in the low bits. Every sprite is drawn into it by the processor."""
    def grey(c):
        return 3 - DMG_SHADE[c]

    def pack(pixels):
        return pixels[0] | pixels[1] << 2 | pixels[2] << 4 | pixels[3] << 6

    tile_data = []
    for t in background_tiles:
        for row in tiles[t]:
            tile_data += [pack([grey(c) for c in row[:4]]), pack([grey(c) for c in row[4:]])]
    tile_number = [0] * 128
    for number, t in enumerate(background_tiles):
        tile_number[t] = number
    letters = [pack([0 if row & (8 >> x) else 3 for x in range(4)]) for row in narrow_font(font_for_consoles(font))]

    # Each picture is shifted ahead of time to each of the four pixels of a byte;
    # each of its drawn lines is three bytes of pixels, then three of mask.
    # For each picture and shift, four bytes: where its first drawn byte is, the
    # first drawn line * 16 + how many, the first drawn byte * 16 + how many.
    sprite_data, sprite_index, sprite_shapes = [], [0xFF] * (SPRITE_COUNT * 2), []
    for t in SPRITE_TILES:
        greys = SUPERVISION_PLAYER_GREYS if t in PLAYER_TILES + HAIR_TILES else None
        drawn = [y for y in range(8) if any(tiles[t][y])] or [0]
        for flip in range(2 if t in SPRITE_FLIPS else 1):
            sprite_index[t + flip * SPRITE_COUNT] = len(sprite_shapes) // 16
            for shift in range(4):
                start = len(sprite_data)
                used = [0, 0, 0]
                for row in tiles[t][drawn[0]:drawn[-1] + 1]:
                    row = row[::-1] if flip else row
                    opaque = [0] * shift + [1 if c else 0 for c in row] + [0] * (4 - shift)
                    pixels = [0] * shift + [(greys[c] if greys else grey(c)) if c else 0 for c in row] + [0] * (4 - shift)
                    data = [pack(pixels[i:i + 4]) for i in (0, 4, 8)]
                    mask = [0xFF ^ pack([3 * o for o in opaque[i:i + 4]]) for i in (0, 4, 8)]
                    sprite_data += data + mask
                    used = [u | (m != 0xFF) for u, m in zip(used, mask)]
                columns = [i for i in range(3) if used[i]] or [0]
                first = start + columns[0]
                sprite_shapes += [first & 0xFF, first >> 8, drawn[0] << 4 | (drawn[-1] - drawn[0] + 1),
                                  columns[0] << 4 | (columns[-1] - columns[0] + 1)]

    # The pictures of Madeline and her hair have it light grey; these give it the other greys.
    hair = [pack([to if (b >> (2 * x)) & 3 == 1 else (b >> (2 * x)) & 3 for x in range(4)])
            for to in SUPERVISION_HAIR_GREYS for b in range(256)]

    room, sprites = "SUPERVISION_TILE_DATA ", "SUPERVISION_SPRITE_DATA "
    write_source(OUT / "supervision" / "tiles.c", None, [
        room + c_array("svTiles", tile_data), room + c_array("svLetters", letters),
        room + c_array("svTileNumber", tile_number),
        sprites + c_array("svSprites", sprite_data), sprites + c_array("svSpriteIndex", sprite_index),
        sprites + c_array("svSpriteShapes", sprite_shapes), sprites + c_array("svHairGreys", hair),
    ], include=DATA_BANKS)
    print(f"Supervision: {len(sprite_data)} bytes of sprites, {len(sprite_shapes)} of shapes, {len(tile_data)} of tiles")


# ---------------------------------------------------------------- Commodore 64

# The nearest of the C64's colours to each PICO-8 colour, chosen by eye.
C64_FOR_PICO8 = [0, 6, 4, 5, 9, 11, 15, 1, 2, 8, 7, 13, 3, 14, 10, 10]
C64_PLAYER_LAYERS = [8, 3, 15, 7, 1]  # hair, clothes, skin, white, dark blue: a sprite each
C64_DARK = {0, 1, 2, 5}  # sprite pixels in these colours are left out


def build_c64(tiles, font, background_tiles):
    """A bitmap of two colours in each 8 x 8 cell, the first pixel in the top bit.
    Madeline is hardware sprites; other sprites are drawn into the bitmap."""
    def byte(bits):
        return sum(0x80 >> x for x, b in enumerate(bits) if b)

    # Each tile keeps its two commonest colours, black first if it has black.
    tile_data, tile_colours = [], []
    for t in background_tiles:
        tile = tiles[t]
        counts = count_colours(tile)
        pair = sorted(counts, key=lambda c: (c != 0, -counts[c]))[:2] + [0]
        back, fore = pair[0], pair[1] if len(pair) > 2 and pair[1] != pair[0] else pair[0]
        for row in tile:
            tile_data.append(byte([distance(PICO8_RGB[c], PICO8_RGB[fore]) < distance(PICO8_RGB[c], PICO8_RGB[back])
                                   for c in row]))
        tile_colours.append(C64_FOR_PICO8[fore] << 4 | C64_FOR_PICO8[back])
    tile_number = [0] * 128
    for number, t in enumerate(background_tiles):
        tile_number[t] = number
    letters = [row << 4 for row in narrow_font(font_for_consoles(font))]

    # Other sprites are added to the bitmap, in the colour of their commonest bright
    # pixels where the room is empty, or else in the room's; shifted ahead of time
    # to each of the eight pixels of a byte. For each, the drawn lines of its first
    # drawn byte, then of the second if it has one. For each picture and shift, four
    # bytes: where its data is, the first drawn line * 16 + how many, the first
    # drawn byte * 16 + how many.
    soft = [t for t in SPRITE_TILES if t not in PLAYER_TILES + HAIR_TILES]
    sprite_data, sprite_index, sprite_shapes, sprite_colours = [], [0xFF] * (SPRITE_COUNT * 2), [], []
    for t in soft:
        drawn = [y for y in range(8) if any(c and c not in C64_DARK for c in tiles[t][y])] or [0]
        bright = [c for row in tiles[t] for c in row if c and c not in C64_DARK] or [7]
        for flip in range(2 if t in SPRITE_FLIPS else 1):
            sprite_index[t + flip * SPRITE_COUNT] = len(sprite_colours)
            colour = max(set(bright), key=bright.count)
            if OLD_SITE and t in (118, 119, 120):
                colour = 6  # the telephone: its brown is too dark on black
            sprite_colours.append(C64_FOR_PICO8[colour])
            for shift in range(8):
                lines = []
                for row in tiles[t][drawn[0]:drawn[-1] + 1]:
                    row = row[::-1] if flip else row
                    pixels = [0] * shift + list(row) + [0] * (8 - shift)
                    lines.append([byte([c and c not in C64_DARK for c in pixels[i:i + 8]]) for i in (0, 8)])
                columns = [i for i in range(2) if any(line[i] for line in lines)] or [0]
                start = len(sprite_data)
                for i in range(columns[0], columns[-1] + 1):
                    sprite_data += [line[i] for line in lines]
                sprite_shapes += [start & 0xFF, start >> 8, drawn[0] << 4 | len(lines),
                                  columns[0] << 4 | (columns[-1] - columns[0] + 1)]

    # Madeline: for each picture, flip and colour, her eight lines.
    players = []
    for t in PLAYER_TILES:
        for flip in range(2):
            for colour in C64_PLAYER_LAYERS:
                for row in tiles[t]:
                    row = row[::-1] if flip else row
                    players.append(byte([c == colour for c in row]))

    write_source(OUT / "c64" / "tiles.c", None, [
        c_array("c64Tiles", tile_data), c_array("c64TileColours", tile_colours),
        c_array("c64TileNumber", tile_number), c_array("c64Letters", letters),
        c_array("c64Sprites", sprite_data), c_array("c64SpriteIndex", sprite_index),
        c_array("c64SpriteShapes", sprite_shapes), c_array("c64SpriteColours", sprite_colours),
        c_array("c64Players", players), c_array("c64ForPico8", C64_FOR_PICO8),
    ])
    print(f"C64: {len(sprite_data)} bytes of sprites, {len(tile_data)} of tiles")


# ---------------------------------------------------------------- TMS9918: SG-1000, ColecoVision, MSX

# The TMS9918's colours: 0 is see-through, 1 black, 2 medium green, 3 light green, 4 dark blue,
# 5 light blue, 6 dark red, 7 cyan, 8 medium red, 9 light red, 10 dark yellow, 11 light yellow,
# 12 dark green, 13 magenta, 14 grey, 15 white.
TMS_FOR_PICO8 = [1, 4, 13, 12, 6, 4, 14, 15, 8, 10, 11, 3, 7, 5, 9, 9]
TMS_PLAYER_LAYERS = [8, 3, 15, 7]  # hair, clothes, skin, white: a sprite each; not the outline


def build_tms(tiles, font, background_tiles):
    """Graphics II: each 8-pixel line of a cell has two colours.
    Madeline is hardware sprites; other sprites are drawn into the cells."""
    def byte(bits):
        return sum(0x80 >> x for x, b in enumerate(bits) if b)

    # Each line of a tile keeps its two commonest colours; black, if there, is see-through.
    tile_data = []
    for t in background_tiles:
        lines, colours = [], []
        for row in tiles[t]:
            counts = count_colours([row])
            pair = sorted(counts, key=lambda c: (c != 0, -counts[c]))[:2]
            back, fore = pair[0], pair[-1]
            lines.append(byte([c != back and distance(PICO8_RGB[c], PICO8_RGB[fore]) <= distance(PICO8_RGB[c], PICO8_RGB[back])
                               for c in row]))
            colours.append(TMS_FOR_PICO8[fore] << 4 | (0 if back == 0 else TMS_FOR_PICO8[back]))
        tile_data += lines + colours
    tile_number = [0] * 128
    for number, t in enumerate(background_tiles):
        tile_number[t] = number
    letters = [row << 4 for row in narrow_font(font_for_consoles(font))]

    # Other sprites are added to the cells: for each picture, its eight lines and the
    # colour of each, the commonest of its bright pixels; and its first drawn line * 16
    # + how many.
    soft = [t for t in SPRITE_TILES if t not in PLAYER_TILES + HAIR_TILES]
    sprite_data, sprite_index, sprite_lines = [], [0xFF] * (SPRITE_COUNT * 2), []
    for t in soft:
        for flip in range(2 if t in SPRITE_FLIPS else 1):
            sprite_index[t + flip * SPRITE_COUNT] = len(sprite_data) // 16
            lines, colours = [], []
            for row in tiles[t]:
                row = row[::-1] if flip else row
                bright = [c for c in row if c and c not in C64_DARK]
                lines.append(byte([c and c not in C64_DARK for c in row]))
                colours.append(TMS_FOR_PICO8[max(set(bright), key=bright.count)] << 4 if bright else 0)
            sprite_data += lines + colours
            drawn = [y for y in range(8) if lines[y]] or [0]
            sprite_lines.append(drawn[0] << 4 | (drawn[-1] - drawn[0] + 1))

    # Madeline: for each picture, flip and colour, her eight lines.
    players = []
    for t in PLAYER_TILES:
        for flip in range(2):
            for colour in TMS_PLAYER_LAYERS:
                for row in tiles[t]:
                    row = row[::-1] if flip else row
                    players.append(byte([c == colour for c in row]))

    write_source(OUT / "tms9918" / "graphics.c", None, [
        c_array("tmsTiles", tile_data), c_array("tmsTileNumber", tile_number), c_array("tmsLetters", letters),
        c_array("tmsSprites", sprite_data), c_array("tmsSpriteIndex", sprite_index), c_array("tmsSpriteLines", sprite_lines),
        c_array("tmsPlayers", players), c_array("tmsForPico8", TMS_FOR_PICO8),
    ], segment="GRAPHICS")
    print(f"TMS9918: {len(sprite_data)} bytes of sprites, {len(tile_data)} of tiles")


# ---------------------------------------------------------------- Arduboy

# How much of each PICO-8 colour is lit, in quarters, for the background:
# dark blue rock is sparse dots, so that it is not lost against the black sky.
ARDUBOY_LIGHT = [0, 1, 2, 2, 2, 2, 3, 4, 2, 3, 4, 3, 3, 2, 3, 4]
ARDUBOY_ORDER = [[0, 2], [3, 1]]  # the quarter of a 2 x 2 square in which each pixel lights
ARDUBOY_SPRITE_DARK = {1, 2, 5}   # sprite pixels in these colours are drawn black
ARDUBOY_CHARACTERS = " +-0123456789:abcdefghijklmnopqrstuvwxyz" + ("/" if OLD_SITE else "")


def column_bytes(lit):
    """Eight bytes, one for each column of an 8 x 8 picture, the top pixel in the low bit."""
    return [sum(1 << y for y in range(8) if lit[y][x]) for x in range(8)]


def huffman_lengths(counts):
    lengths = {symbol: 0 for symbol in counts}
    heap = [(n, i, [symbol]) for i, (symbol, n) in enumerate(sorted(counts.items()))]
    heap.sort()
    while len(heap) > 1:
        (n1, i1, a), (n2, i2, b) = heap[0], heap[1]
        heap = heap[2:]
        for symbol in a + b:
            lengths[symbol] += 1
        heap.append((n1 + n2, min(i1, i2), a + b))
        heap.sort()
    return lengths


def pack_rooms(rooms):
    """Each cell: 0 for the tile to its left (above, at the start of a row), 10 for the
    tile above, 110 for the tile that most often follows the one to its left, or 111 and
    the tile in a Huffman code. Each room starts on a byte."""
    def neighbours(tiles):
        for i, t in enumerate(tiles):
            above = tiles[i - 16] if i >= 16 else 0
            yield t, (tiles[i - 1] if i % 16 else above), above

    followers = {}
    for room in rooms:
        for t, left, above in neighbours(room["tiles"]):
            if t != left and t != above:
                followers.setdefault(left, {}).setdefault(t, 0)
                followers[left][t] += 1
    follower = [max(sorted(followers[t]), key=followers[t].get) if t in followers else 0 for t in range(128)]

    def events(tiles):
        for t, left, above in neighbours(tiles):
            yield "left" if t == left else "above" if t == above else "follower" if t == follower[left] else t

    counts = {}
    for room in rooms:
        for e in events(room["tiles"]):
            if not isinstance(e, str):
                counts[e] = counts.get(e, 0) + 1
    lengths = huffman_lengths(counts)
    longest = max(lengths.values())
    # Canonical codes: shorter first, then by tile.
    order = sorted(counts, key=lambda t: (lengths[t], t))
    codes, code, length = {}, 0, 0
    for t in order:
        code <<= lengths[t] - length
        length = lengths[t]
        codes[t] = (code, length)
        code += 1
    per_length = [sum(1 for t in order if lengths[t] == n) for n in range(1, longest + 1)]

    data, starts = [], []
    for room in rooms:
        starts.append(len(data))
        bits = []
        for e in events(room["tiles"]):
            if e == "left":
                bits.append(0)
            elif e == "above":
                bits += [1, 0]
            elif e == "follower":
                bits += [1, 1, 0]
            else:
                code, length = codes[e]
                bits += [1, 1, 1] + [(code >> (length - 1 - i)) & 1 for i in range(length)]
        bits += [0] * (-len(bits) % 8)
        data += [sum(bits[i + j] << (7 - j) for j in range(8)) for i in range(0, len(bits), 8)]
    return data, starts, per_length, order, follower


def build_arduboy(tiles, font, background_tiles, rooms, tile_collision):
    """One bit a pixel, in the screen's own order: a byte is a column of eight."""
    def tile_lit(tile):
        return [[ARDUBOY_LIGHT[tile[y][x]] > ARDUBOY_ORDER[y & 1][x & 1] for x in range(8)] for y in range(8)]

    tile_data, tile_number = [], [0] * 128
    for number, t in enumerate(background_tiles):
        tile_number[t] = number
        tile_data += column_bytes(tile_lit(tiles[t]))

    # Each picture: its eight columns, then their mask, set where it covers the room.
    # Madeline and her hair also have the hair alone, which another colour dims.
    sprite_data, sprite_index, hair = [], [0xFF] * SPRITE_COUNT, []
    for t in SPRITE_TILES:
        sprite_index[t] = len(sprite_data) // 16
        tile = tiles[t]
        sprite_data += column_bytes([[c != 0 and c not in ARDUBOY_SPRITE_DARK for c in row] for row in tile])
        sprite_data += column_bytes([[c != 0 for c in row] for row in tile])
        if t in PLAYER_TILES + HAIR_TILES:
            hair += column_bytes([[c == 8 for c in row] for row in tile])

    # Only the characters the game prints, in this order (see arduboy.c).
    letters = []
    for c in ARDUBOY_CHARACTERS:
        rows = narrow_font(font)[(ord(c) - 32) * 8:(ord(c) - 32) * 8 + 8]
        letters += [sum(1 << y for y in range(8) if rows[y] & (8 >> x)) for x in range(4)]

    packed, starts, per_length, symbols, follower = pack_rooms(rooms)
    # For each room: where the player starts, x * 16 + y in tiles, and how many objects;
    # then each object's type, and x * 16 + y.
    info = []
    for room in rooms:
        x, y = room["spawn"]
        info += [x << 4 | y, len(room["objects"])] + [v for kind, x, y in room["objects"] for v in (kind, x << 4 | y)]

    # Each sound only as long as it is heard: its length, speed and loop, then its notes.
    sounds, music = load_sounds()
    sound_data, sound_starts = [], []
    for raw in sounds:
        length = min(32, raw[67]) if raw[67] > raw[66] else 32
        while length > 0 and (raw[2 * length - 1] >> 1) & 7 == 0:
            length -= 1
        sound_starts.append(len(sound_data))
        sound_data += [length, raw[65], raw[66], raw[67]] + list(raw[:2 * length])
    write_source(OUT / "arduboy" / "audio.c", None, [
        "FAR_DATA " + c_array("pico8Sounds", sound_data), "FAR_DATA " + c_array("pico8SoundStarts", sound_starts, "uint16_t"),
        "FAR_DATA " + c_array("pico8Music", music),
    ], include=DATA_BANKS)

    write_source(OUT / "arduboy" / "graphics.c", None, [
        "FAR_DATA " + c_array("arduboyTiles", tile_data), "FAR_DATA " + c_array("arduboyTileNumber", tile_number),
        "FAR_DATA " + c_array("arduboySprites", sprite_data), "FAR_DATA " + c_array("arduboySpriteIndex", sprite_index),
        "FAR_DATA " + c_array("arduboyHair", hair),
        "FAR_DATA " + c_array("arduboyLetters", letters),
        "FAR_DATA " + c_array("arduboyRooms", packed), "FAR_DATA " + c_array("arduboyRoomStarts", starts, "uint16_t"),
        "FAR_DATA " + c_array("arduboyCodeCounts", per_length), "FAR_DATA " + c_array("arduboyCodeTiles", symbols),
        "FAR_DATA " + c_array("arduboyFollower", follower),
        "FAR_DATA " + c_array("arduboyRoomInfo", info),
        "FAR_DATA " + c_array("tileCollision", tile_collision),
    ], include=DATA_BANKS)
    print(f"Arduboy: {len(packed)} bytes of rooms, {len(info)} of room info, {len(sprite_data)} of sprites, "
          f"{len(tile_data)} of tiles, {len(sound_data)} of sounds")


# ---------------------------------------------------------------- Pokemon mini

def build_pokemini(tiles, font, background_tiles):
    """The Arduboy's pixels: a set bit is dark on the Pokemon mini's screen."""
    def tile_lit(tile):
        return [[ARDUBOY_LIGHT[tile[y][x]] > ARDUBOY_ORDER[y & 1][x & 1] for x in range(8)] for y in range(8)]

    tile_data, tile_number = [], [0] * 128
    for number, t in enumerate(background_tiles):
        tile_number[t] = number
        tile_data += column_bytes(tile_lit(tiles[t]))

    # A sprite is 16 x 16, eight tiles: the masks (set where it is clear) and the
    # pixels of its left half, then of its right half. The picture is in the top
    # left quarter. Every picture is there twice, the second time with its hair
    # dimmed, for when Madeline has no dash left.
    clear = [0xFF] * 8
    empty = [0] * 8
    pictures, sprite_index = [], [0xFF] * SPRITE_COUNT
    for t in SPRITE_TILES:
        sprite_index[t] = len(pictures)
        tile = tiles[t]
        pixels = column_bytes([[c != 0 and c not in ARDUBOY_SPRITE_DARK for c in row] for row in tile])
        mask = [0xFF ^ b for b in column_bytes([[c != 0 for c in row] for row in tile])]
        hair = column_bytes([[c == 8 for c in row] for row in tile])
        dimmed = [p & ~(h & (0xAA if x & 1 else 0x55)) for x, (p, h) in enumerate(zip(pixels, hair))]
        pictures.append((pixels, mask, dimmed))
    sprite_data = [b for pixels, mask, _ in pictures for b in mask + clear + pixels + empty + clear * 2 + empty * 2]
    sprite_data += [b for _, mask, dimmed in pictures for b in mask + clear + dimmed + empty + clear * 2 + empty * 2]

    letters = []
    for c in ARDUBOY_CHARACTERS:
        rows = narrow_font(font)[(ord(c) - 32) * 8:(ord(c) - 32) * 8 + 8]
        letters += [sum(1 << y for y in range(8) if rows[y] & (8 >> x)) for x in range(4)]

    write_source(OUT / "pokemini" / "graphics.c", None, [
        c_array("pokeminiTiles", tile_data), c_array("pokeminiTileNumber", tile_number),
        c_array("pokeminiSpriteIndex", sprite_index), c_array("pokeminiLetters", letters),
    ])
    # The sprites' place must be a multiple of 64 (see Makefile.pokemini).
    write_source(OUT / "pokemini" / "sprites.c", None, [c_array("pokeminiSprites", sprite_data)], segment="SPRITES")
    (OUT / "pokemini" / "graphics.h").write_text(
        "// Made by python/generateConsoleAssets.py. Do not edit.\n"
        f"#define POKEMINI_TILE_COUNT {len(background_tiles)}u\n"
        f"#define POKEMINI_PICTURES {len(pictures)}u\n", newline="\n")
    print(f"Pokemon mini: {len(tile_data)} bytes of tiles, {len(sprite_data)} of sprites")


# ---------------------------------------------------------------- shared data

def build_rooms(rooms, tile_collision):
    info = []
    for room in rooms:
        data = room["spawn"] + [len(room["objects"])] + [v for o in room["objects"] for v in o]
        info += data + [0] * (42 - len(data))
    write_source(OUT / "common" / "rooms.c", 2, [
        "ROOM_TILES_BANK " + c_array("roomTiles", [t for room in rooms for t in room["tiles"]]),
        "ROOM_INFO_BANK " + c_array("roomInfo", info),
        "ROOM_INFO_BANK " + c_array("tileCollision", tile_collision),
    ], DATA_BANKS, "ROOMS")


def load_sounds():
    if OLD_SITE:
        return oldSite.load_sounds()
    sounds = json.loads((HERE / "15133.p8_sfx.json").read_text())
    patterns = json.loads((HERE / "15133.p8_music.json").read_text())
    sounds = [bytes.fromhex(s["raw_hex"]) for s in sorted(sounds, key=lambda s: s["index"])]
    assert all(len(s) == 68 for s in sounds)
    # Channel 4 is never used by the music, so three bytes per pattern are enough.
    return sounds, [bytes.fromhex(p["pattern_bytes_hex"])[c] for p in patterns[:44] for c in range(3)]


def build_audio():
    sounds, music = load_sounds()
    data = [b for sound in sounds for b in sound]
    write_source(OUT / "common" / "audio_data.c", 2, [
        "SOUND_BANK " + c_array("pico8Sounds", data), "SOUND_BANK " + c_array("pico8Music", music),
    ], DATA_BANKS, "SOUND")


def main():
    tiles, font = load_sheet(), load_font()
    if OLD_SITE:  # needs the room for Badeline
        SPRITE_FLIPS[:] = [t for t in SPRITE_FLIPS if not is_symmetric(tiles[t])]
    if OLD_SITE:
        rooms, tile_collision = oldSite.load_rooms()
        oldSite.report(rooms)
    else:
        rooms, tile_collision = load_rooms()
        hide_undrawn_tiles(rooms, load_tile_flags())
    background_tiles = sorted({t for room in rooms for t in room["tiles"]} | set(ALL_OBJECT_TILES) | {0})
    build_rooms(rooms, tile_collision)
    build_audio()
    hair = spare_colour(tiles)
    hair_tiles = recolour_hair(tiles, hair)
    builders = {
        "gb": lambda: build_gb(tiles, font, background_tiles),
        "sms": lambda: build_sms(hair_tiles, font, background_tiles, rooms, hair),
        "gg": lambda: build_game_gear(hair_tiles, font, background_tiles, hair),
        "genesis": lambda: build_genesis(hair_tiles, font, background_tiles, hair),
        "pce": lambda: build_pce(hair_tiles, font, background_tiles, hair),
        **({"snes": lambda: build_snes(hair_tiles, font, background_tiles, hair)} if OLD_SITE else {}),
        **({"nes": lambda: build_nes(tiles, font, background_tiles, rooms)} if OLD_SITE else {}),
        "neogeo": lambda: build_neogeo(hair_tiles, font, background_tiles, hair),
        "ngp": lambda: build_ngp(tiles, font, background_tiles),
        "lynx": lambda: build_lynx(hair_tiles, font, background_tiles, hair),
        "a7800": lambda: build_a7800(tiles, font, background_tiles),
        "atari": lambda: build_atari(tiles, font, background_tiles, rooms),
        "supervision": lambda: build_supervision(tiles, font, background_tiles),
        "c64": lambda: build_c64(tiles, font, background_tiles),
        "tms9918": lambda: build_tms(tiles, font, background_tiles),
        "wonderswan": lambda: build_wonderswan(tiles, font, background_tiles, hair_tiles, hair),
        "arduboy": lambda: build_arduboy(tiles, font, background_tiles, rooms, tile_collision),
        "pokemini": lambda: build_pokemini(tiles, font, background_tiles),
    }
    for name in [a for a in sys.argv[1:] if not a.startswith("--")] or builders:
        builders[name]()
    print(f"{len(background_tiles)} background tiles, hair uses colour {hair}")


if __name__ == "__main__":
    main()
