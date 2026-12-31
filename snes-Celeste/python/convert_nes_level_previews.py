#!/usr/bin/env python
"""Convert authored NES level preview nametables and animation deltas to C."""

import os
import re
import numpy as np
from PIL import Image
import nes_anim_codegen as anim

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT_DIR = os.path.abspath(os.path.join(SCRIPT_DIR, ".."))
LEVEL_DIR = os.path.join(SCRIPT_DIR, "overrides", "nes", "levels")
TITLE_DIR = os.path.join(SCRIPT_DIR, "overrides", "nes", "title")
COLLAPSE_DIR = os.path.join(SCRIPT_DIR, "overrides", "nes", "tiles", "bg", "collapse")
# The crumbling block of each art style: whole, cracked, falling apart.
COLLAPSE_ASSET_PATHS = {
    "A": os.path.join(COLLAPSE_DIR, "collapse_nes_style.png"),
    "B": os.path.join(COLLAPSE_DIR, "collapse.png"),
}
TITLE_SYSTEM_PALETTE_PATH = os.path.join(TITLE_DIR, "NES system palette.png")
OUTPUT_PATH = os.path.join(SCRIPT_DIR, "nes_level_preview_data.h")
FLUSH_PATH = os.path.join(ROOT_DIR, "src", "port", "nes_level_preview_flush.c")
FLUSH_ASM_PATH = os.path.join(ROOT_DIR, "src", "port", "nes_level_preview_flush_asm.s")

FRAME_WIDTH = 256
FRAME_HEIGHT = 480
TITLE_FRAME_HEIGHT = 240
VIEWPORT_HEIGHT = 240
TILES_X = 32
TILES_Y = 60
TILES_PER_NAMETABLE = 960
PPUCTRL_INC_1 = 0x80
PPUCTRL_INC_32 = 0x84
TITLE_RENDERER_LEVEL = 0
SOURCE_LEVELS = tuple(range(1, 32))
RENDERER_LEVELS = (TITLE_RENDERER_LEVEL,) + SOURCE_LEVELS
SOURCE_VARIANTS = ("A", "B")
FAST_INLINE_ANIM_ASM = True
MERGE_HORIZONTAL_GAP_MAX = 2
DATA_PACK_BANKS = tuple(range(31))
# Gameplay code owns bank 6. Keep generated animation routines out of it so
# object/player code can grow without fighting the vblank hot path placement.
ASM_PACK_BANKS = tuple(bank for bank in DATA_PACK_BANKS if bank != 6)
PACK_BANKS = DATA_PACK_BANKS
# Space for what else is in a bank. The other banks hold only generated data.
PACK_BANK_RESERVED = {
    0: 0x2100,
    1: 0x2200,
    2: 0x0000,
    4: 0x0100,
    5: 0x2340,
    6: 0x2720,
    7: 0x148A,
    24: 0x0300,  # banks 24 to 29 also hold the collision maps, and this one has the most
    25: 0x0180,
    26: 0x0180,
    27: 0x0180,
    28: 0x01C0,
    29: 0x01C0,
    30: 0x0280,
}
PACK_BANK_LINKER_OVERHEAD = 0x00A0
PACK_BANK_BUDGET = 0x4000
PACK_BANK_MODEL_TOLERANCE = 0x00C0
GLOBAL_CHR_SECTION_OVERHEAD = 256
PALETTE_CHANGE_BANK = 7
SHARED_SEQUENCE_MAX_RUNS = 16
SHARED_SEQUENCE_MIN_SIZE = 16
FIXED_HELPER_BUDGET = 0x1150
VALUE_HELPER_BUDGET = 0x0000
FIXED_HELPER_MAX_CALLS_PER_FRAME = 24
LOCAL_HELPER_MAX_CALLS_PER_FRAME = 64
TITLE_MAX_PPU_STORES_PER_SEGMENT = 64
PACK_FRAME_GROUP_TARGET = 0x0001
# Remote shared segments save PRG space by dispatching extra banked routines
# during vblank. That is too expensive for animation frames; keep the hot path
# to one generated routine per frame and solve size pressure outside vblank.
REMOTE_SHARED_MAX_SEGMENTS_PER_FRAME = 0
REMOTE_SHARED_MAX_DIRECT_CYCLES = 1600


def pack_bank_reserved(bank):
    if bank not in PACK_BANK_RESERVED:
        return 0
    return PACK_BANK_RESERVED[bank] + PACK_BANK_LINKER_OVERHEAD


PREVIEW_BREAKABLE_STATE_RECTS = {
    1: ((2, 36, 4, 4),),
    9: ((14, 30, 4, 4),),
    17: ((0, 56, 4, 4),),
}
MONUMENT_TEXT_PROTECTED = {
    12: {
        "x": 40,
        "y": 160,
        "line_len": 23,
        "line_spacing": 16,
        "line_count": 3,
        "tile_rows": 2,
    },
}

# The background is dark red from the big chest on, but these drawings still have the colours of
# the levels before it. They take the palettes of the next level, which has the same scheme.
BLACK_AFTER_CHEST = {(22, "B"): 23, (24, "B"): 23}
AFTER_CHEST_PALETTES = 8 # colours: the snow, ice and clouds. The other two palettes hold objects.

NES_PALETTE = [
    (84,84,84), (0,30,116), (8,16,144), (48,0,136),
    (68,0,100), (92,0,48), (84,4,0), (60,24,0),
    (32,42,0), (8,58,0), (0,64,0), (0,60,0),
    (0,50,60), (0,0,0), (0,0,0), (0,0,0),
    (152,150,152), (8,76,196), (48,50,236), (92,30,228),
    (136,20,176), (160,20,100), (152,34,32), (120,60,0),
    (84,90,0), (40,114,0), (8,124,0), (0,118,40),
    (0,102,120), (0,0,0), (0,0,0), (0,0,0),
    (236,238,236), (76,154,236), (120,124,236), (176,98,236),
    (228,84,236), (236,88,180), (236,106,100), (212,136,32),
    (160,170,0), (116,196,0), (76,208,32), (56,204,108),
    (56,180,204), (60,60,60), (0,0,0), (0,0,0),
    (236,238,236), (168,204,236), (188,188,236), (212,178,236),
    (236,174,236), (236,174,212), (236,180,176), (228,196,144),
    (204,210,120), (180,222,120), (168,226,144), (152,226,180),
    (160,214,228), (160,162,160), (0,0,0), (0,0,0),
]


def rgb_to_nes_index(r, g, b):
    if r == 0 and g == 0 and b == 0:
        return 0x0F
    best_idx = 0x0F
    best_dist = float("inf")
    invalid = {0x0D, 0x0E, 0x0F, 0x1D, 0x1E, 0x1F, 0x2D, 0x2E, 0x2F, 0x3D, 0x3E, 0x3F}
    for idx, (pr, pg, pb) in enumerate(NES_PALETTE):
        if idx in invalid:
            continue
        dist = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
        if dist < best_dist:
            best_dist = dist
            best_idx = idx
    return best_idx


def load_strip(level, variant):
    if level == TITLE_RENDERER_LEVEL:
        source_name = f"nametable{variant}.png"
        img = Image.open(os.path.join(TITLE_DIR, source_name))
        if img.size[0] % FRAME_WIDTH != 0 or img.size[1] != TITLE_FRAME_HEIGHT:
            raise RuntimeError(f"Unexpected {source_name} size: {img.size}")
        frame_count = img.size[0] // FRAME_WIDTH
        arr = np.array(img)
        frames = []
        for i in range(frame_count):
            frame = arr[:, i * FRAME_WIDTH:(i + 1) * FRAME_WIDTH]
            padded = np.zeros((FRAME_HEIGHT, FRAME_WIDTH), dtype=frame.dtype)
            padded[:TITLE_FRAME_HEIGHT, :] = frame
            frames.append(padded)
        return source_name, img, frames

    source_name = f"Level{level}{variant}.png"
    img = Image.open(os.path.join(LEVEL_DIR, source_name))
    if img.size[0] % FRAME_WIDTH != 0 or img.size[1] != FRAME_HEIGHT:
        raise RuntimeError(f"Unexpected {source_name} size: {img.size}")
    frame_count = img.size[0] // FRAME_WIDTH
    arr = np.array(img)
    frames = [arr[:, i * FRAME_WIDTH:(i + 1) * FRAME_WIDTH] for i in range(frame_count)]
    return source_name, img, frames


def convert_frame(frame, tile_dict, tile_list):
    nametable = []
    for ty in range(TILES_Y):
        for tx in range(TILES_X):
            tile = frame[ty * 8:(ty + 1) * 8, tx * 8:(tx + 1) * 8]
            key = anim.tile_to_chr(tile)
            if key not in tile_dict:
                tile_dict[key] = len(tile_list)
                tile_list.append(tile)
            nametable.append(tile_dict[key])

    return {
        "nt0": nametable[:TILES_PER_NAMETABLE],
        "nt2": nametable[TILES_PER_NAMETABLE:TILES_PER_NAMETABLE * 2],
        "attr0": build_frame_attributes(frame[:VIEWPORT_HEIGHT]),
        "attr2": build_frame_attributes(frame[VIEWPORT_HEIGHT:FRAME_HEIGHT]),
    }


def nearest_color_index(rgb, palette):
    best_idx = 0
    best_dist = float("inf")
    r, g, b = rgb
    for idx, (pr, pg, pb) in enumerate(palette):
        dist = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
        if dist < best_dist:
            best_dist = dist
            best_idx = idx
    return best_idx


def image_palette_rgb(img):
    palette_rgb = img.getpalette()
    if palette_rgb is None or len(palette_rgb) < 16 * 3:
        raise RuntimeError("NES level preview images must be indexed PNGs with at least 16 palette entries")
    return [tuple(palette_rgb[i * 3:i * 3 + 3]) for i in range(16)]


def source_tiles_for_asset(asset_path, expected_size, tile_origins, target_palette_group, level_palette):
    source = Image.open(asset_path).convert("RGBA")
    if source.size != expected_size:
        raise RuntimeError(f"Unexpected asset size for {asset_path}: {source.size}")

    target_palette = level_palette[target_palette_group * 4:target_palette_group * 4 + 4]
    tiles = []
    for x0, y0 in tile_origins:
        tile = np.zeros((8, 8), dtype=np.uint8)
        for y in range(8):
            for x in range(8):
                r, g, b, a = source.getpixel((x0 + x, y0 + y))
                if a == 0 or (r == 0 and g == 0 and b == 0):
                    tile[y, x] = 0
                else:
                    tile[y, x] = nearest_color_index((r, g, b), target_palette) & 3
        tiles.append(tile)
    return tiles


def best_asset_palette_group(asset_path, level_palette):
    source = Image.open(asset_path).convert("RGBA")
    source_colors = []
    for r, g, b, a in source.getdata():
        if a != 0 and (r != 0 or g != 0 or b != 0):
            source_colors.append((r, g, b))

    best_group = 0
    best_dist = float("inf")
    for group in range(4):
        palette = level_palette[group * 4:group * 4 + 4]
        total = 0
        for color in source_colors:
            idx = nearest_color_index(color, palette)
            pr, pg, pb = palette[idx]
            total += (color[0] - pr) ** 2 + (color[1] - pg) ** 2 + (color[2] - pb) ** 2
        if total < best_dist:
            best_dist = total
            best_group = group
    return best_group


def collapse_source_tiles(level_palette, variant):
    target_palette_group = best_collapse_palette_group(level_palette, variant)
    origins = []
    for frame_x in (0, 16, 32):
        origins.extend((
            (frame_x, 0), (frame_x + 8, 0),
            (frame_x, 8), (frame_x + 8, 8),
        ))
    return source_tiles_for_asset(COLLAPSE_ASSET_PATHS[variant], (48, 16), tuple(origins), target_palette_group, level_palette)


def best_collapse_palette_group(level_palette, variant):
    return best_asset_palette_group(COLLAPSE_ASSET_PATHS[variant], level_palette)


def append_collapse_tiles(tile_dict, tile_list, level_palette, variant):
    del tile_dict
    tile_list.extend(collapse_source_tiles(level_palette, variant))


def object_positions(level, object_id):
    path = os.path.join(SCRIPT_DIR, f"tilemap_level{level}_nes.h")
    if not os.path.exists(path):
        return ()

    with open(path, "r") as f:
        content = f.read()
    start = content.find(f"const unsigned char object_level{level}[]")
    if start < 0:
        return ()
    start = content.find("{", start)
    end = content.find("};", start)
    if start < 0 or end < 0:
        return ()

    values = [
        int(match.group(0))
        for match in re.finditer(r"\b\d+\b", content[start:end])
    ]
    positions = []
    for idx in range(0, len(values) - 2, 3):
        if values[idx] == object_id:
            positions.append((values[idx + 1], values[idx + 2]))
    return tuple(positions)


def collapse_object_positions(level):
    return object_positions(level, 23)


def breakable_object_positions(level):
    return object_positions(level, 64)


def dynamic_tile_protected_positions(level, scroll_min):
    protected = set()
    scroll_tiles = scroll_min >> 3
    for tile_x, tile_y in collapse_object_positions(level):
        nes_x = tile_x << 1
        nes_y = (tile_y << 1) + scroll_tiles
        for dy in range(2):
            for dx in range(2):
                y = nes_y + dy
                x = nes_x + dx
                if 0 <= x < TILES_X and 0 <= y < TILES_Y:
                    protected.add(y * TILES_X + x)
    for tile_x, tile_y in breakable_object_positions(level):
        nes_x = tile_x << 1
        nes_y = (tile_y << 1) + scroll_tiles
        for dy in range(4):
            for dx in range(4):
                y = nes_y + dy
                x = nes_x + dx
                if 0 <= x < TILES_X and 0 <= y < TILES_Y:
                    protected.add(y * TILES_X + x)
    for tile_x, tile_y, tile_w, tile_h in PREVIEW_BREAKABLE_STATE_RECTS.get(level, ()):
        for dy in range(tile_h):
            for dx in range(tile_w):
                y = tile_y + dy
                x = tile_x + dx
                if 0 <= x < TILES_X and 0 <= y < TILES_Y:
                    protected.add(y * TILES_X + x)
    monument = MONUMENT_TEXT_PROTECTED.get(level)
    if monument:
        base_x = monument["x"] >> 3
        base_y = (monument["y"] + scroll_min) >> 3
        line_spacing_tiles = monument["line_spacing"] >> 3
        for line in range(monument["line_count"]):
            line_y = base_y + line * line_spacing_tiles
            for dy in range(monument["tile_rows"]):
                y = line_y + dy
                for dx in range(monument["line_len"]):
                    x = base_x + dx
                    if 0 <= x < TILES_X and 0 <= y < TILES_Y:
                        protected.add(y * TILES_X + x)
    return frozenset(protected)


def set_attribute_quadrant(attr, tile_x, local_tile_y, palette_group):
    attr_idx = (local_tile_y >> 2) * 8 + (tile_x >> 2)
    shift = ((local_tile_y & 2) << 1) | (tile_x & 2)
    mask = 3 << shift
    attr[attr_idx] = (attr[attr_idx] & ~mask) | ((palette_group & 3) << shift)


def apply_collapse_attributes(level, scroll_min, palette_group, frames):
    scroll_tiles = scroll_min >> 3
    for tile_x, tile_y in collapse_object_positions(level):
        nes_x = tile_x << 1
        nes_y = (tile_y << 1) + scroll_tiles
        for dy in range(2):
            for dx in range(2):
                x = nes_x + dx
                y = nes_y + dy
                if not (0 <= x < TILES_X and 0 <= y < TILES_Y):
                    continue
                attr_name = "attr0" if y < 30 else "attr2"
                local_y = y if y < 30 else y - 30
                for frame in frames:
                    set_attribute_quadrant(frame[attr_name], x, local_y, palette_group)


def attribute_quadrant_palette(pixels, empty_palette=0):
    foreground = pixels[(pixels & 3) != 0]
    if len(foreground) == 0:
        return empty_palette
    palette_groups = ((foreground // 4) & 3).astype(np.uint8)
    palette_counts = np.bincount(palette_groups, minlength=4)
    return int(np.argmax(palette_counts))


def build_frame_attributes(frame_slice, empty_palette=0):
    attrs = []
    for ay in range(8):
        for ax in range(8):
            x0 = ax * 32
            y0 = ay * 32
            tl = attribute_quadrant_palette(frame_slice[y0:y0 + 16, x0:x0 + 16], empty_palette)
            tr = attribute_quadrant_palette(frame_slice[y0:y0 + 16, x0 + 16:x0 + 32], empty_palette)
            bl = attribute_quadrant_palette(frame_slice[y0 + 16:y0 + 32, x0:x0 + 16], empty_palette)
            br = attribute_quadrant_palette(frame_slice[y0 + 16:y0 + 32, x0 + 16:x0 + 32], empty_palette)
            attrs.append((tl & 3) | ((tr & 3) << 2) | ((bl & 3) << 4) | ((br & 3) << 6))
    return attrs


def keep_palettes_while_empty(raw_frames, frames):
    """Lets an empty 16x16 square keep the palette it had, so that a palette is only written
    when something with different colours moves in. The animation loops, and so does this."""
    for attr_name, y_base in (("attr0", 0), ("attr2", VIEWPORT_HEIGHT)):
        for tile_y in range(0, VIEWPORT_HEIGHT // 8, 2):
            for tile_x in range(0, TILES_X, 2):
                x0 = tile_x * 8
                y0 = y_base + tile_y * 8
                palettes = [
                    attribute_quadrant_palette(frame[y0:y0 + 16, x0:x0 + 16], empty_palette=None)
                    for frame in raw_frames
                ]
                used = [palette for palette in palettes if palette is not None]
                if not used:
                    continue
                current = used[-1]
                for frame, palette in zip(frames, palettes):
                    if palette is not None:
                        current = palette
                    set_attribute_quadrant(frame[attr_name], tile_x, tile_y, current)


def stable_title_quadrant_palette(raw_frames, x0, y0, empty_palette=2):
    palette_counts = np.zeros(4, dtype=np.uint16)
    for frame in raw_frames:
        pixels = frame[y0:y0 + 16, x0:x0 + 16]
        foreground = pixels[(pixels & 3) != 0]
        if len(foreground) == 0:
            continue
        palette_groups = ((foreground // 4) & 3).astype(np.uint8)
        palette_counts += np.bincount(palette_groups, minlength=4).astype(np.uint16)
    if not np.any(palette_counts):
        return empty_palette
    return int(np.argmax(palette_counts))


def build_stable_title_attributes(raw_frames, y_base):
    attrs = []
    for ay in range(8):
        for ax in range(8):
            x0 = ax * 32
            y0 = y_base + ay * 32
            # Empty title quadrants use palette 2 for the black background,
            # but animated/art quadrants keep their authored palette. A whole
            # 32x32-cell override loses too much detail around moving tiles.
            tl = stable_title_quadrant_palette(raw_frames, x0, y0)
            tr = stable_title_quadrant_palette(raw_frames, x0 + 16, y0)
            bl = stable_title_quadrant_palette(raw_frames, x0, y0 + 16)
            br = stable_title_quadrant_palette(raw_frames, x0 + 16, y0 + 16)
            attrs.append((tl & 3) | ((tr & 3) << 2) | ((bl & 3) << 4) | ((br & 3) << 6))
    return attrs


def extract_palette(img):
    palette_rgb = img.getpalette()
    palette = []
    for i in range(16):
        r, g, b = palette_rgb[i * 3], palette_rgb[i * 3 + 1], palette_rgb[i * 3 + 2]
        palette.append(rgb_to_nes_index(r, g, b))
    return palette


def title_system_palette_lookup():
    img = Image.open(TITLE_SYSTEM_PALETTE_PATH)
    if img.size != (4, 16):
        raise RuntimeError(f"Unexpected NES system palette size: {img.size}")
    palette_rgb = img.getpalette()
    if palette_rgb is None or len(palette_rgb) < 64 * 3:
        raise RuntimeError("NES system palette must be an indexed PNG with at least 64 palette entries")

    lookup = {}
    for palette_index in range(64):
        r = palette_rgb[palette_index * 3]
        g = palette_rgb[palette_index * 3 + 1]
        b = palette_rgb[palette_index * 3 + 2]
        nes_index = ((palette_index & 3) << 4) | (palette_index >> 2)
        lookup.setdefault((r, g, b), nes_index)
    lookup[(0, 0, 0)] = 0x0F
    return lookup


def nearest_title_palette_index(rgb, lookup):
    if rgb in lookup:
        return lookup[rgb]

    best_idx = 0x0F
    best_dist = float("inf")
    r, g, b = rgb
    for (pr, pg, pb), idx in lookup.items():
        dist = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
        if dist < best_dist:
            best_dist = dist
            best_idx = idx
    return best_idx


def extract_title_palette(variant):
    palette_name = f"TitlePallete{variant}.png"
    img = Image.open(os.path.join(TITLE_DIR, palette_name)).convert("RGBA")
    if img.size[0] < 16 or img.size[1] < 1:
        raise RuntimeError(f"Unexpected {palette_name} size: {img.size}")

    lookup = title_system_palette_lookup()
    palette = []
    for x in range(16):
        r, g, b, a = img.getpixel((x, 0))
        if a == 0:
            palette.append(0x0F)
        else:
            palette.append(nearest_title_palette_index((r, g, b), lookup))
    return palette


def find_scroll_bounds(frames):
    nonempty_rows = []
    for frame in frames:
        rows = np.where(np.any(frame != 0, axis=1))[0]
        if len(rows) > 0:
            nonempty_rows.append((int(rows[0]), int(rows[-1])))
    if not nonempty_rows:
        return 0, 0
    first = min(row[0] for row in nonempty_rows)
    last = max(row[1] for row in nonempty_rows)
    scroll_min = first & ~7
    # NES vertical scroll values 240-255 address the nametable's attribute gap.
    scroll_max = max(scroll_min, min(239, FRAME_HEIGHT - VIEWPORT_HEIGHT, last + 1 - VIEWPORT_HEIGHT))
    return scroll_min, scroll_max


def normalize_preview_state_tiles(level, raw_frames):
    if len(raw_frames) >= 2:
        for tile_x, tile_y, tile_w, tile_h in PREVIEW_BREAKABLE_STATE_RECTS.get(level, ()):
            x0 = tile_x * 8
            y0 = tile_y * 8
            x1 = x0 + tile_w * 8
            y1 = y0 + tile_h * 8
            raw_frames[1][y0:y1, x0:x1] = raw_frames[0][y0:y1, x0:x1]

    return None


def pos_to_ppu_addr(pos):
    if pos < TILES_PER_NAMETABLE:
        return 0x2000 + pos
    return 0x2800 + (pos - TILES_PER_NAMETABLE)


def same_nametable_pos(a, b):
    return (a < TILES_PER_NAMETABLE and b < TILES_PER_NAMETABLE) or (
        a >= TILES_PER_NAMETABLE and b >= TILES_PER_NAMETABLE
    )


def runs_for_positions(changes):
    runs = []
    if changes:
        run_start_pos = changes[0][0]
        run_values = [changes[0][1]]
        prev_pos = changes[0][0]
        for pos, value in changes[1:]:
            if pos_to_ppu_addr(pos) == pos_to_ppu_addr(prev_pos) + 1 and len(run_values) < 255:
                run_values.append(value)
            else:
                runs.append((run_start_pos, run_values))
                run_start_pos = pos
                run_values = [value]
            prev_pos = pos
        runs.append((run_start_pos, run_values))
    return runs


def ppu_addr_to_pos(ppu_addr):
    if 0x2000 <= ppu_addr < 0x2000 + TILES_PER_NAMETABLE:
        return ppu_addr - 0x2000
    if 0x2800 <= ppu_addr < 0x2800 + TILES_PER_NAMETABLE:
        return TILES_PER_NAMETABLE + (ppu_addr - 0x2800)
    raise RuntimeError(f"Unexpected nametable PPU address ${ppu_addr:04X}")


def same_ppu_row(addr_a, addr_b):
    if 0x2000 <= addr_a < 0x2000 + TILES_PER_NAMETABLE and 0x2000 <= addr_b < 0x2000 + TILES_PER_NAMETABLE:
        return ((addr_a - 0x2000) // TILES_X) == ((addr_b - 0x2000) // TILES_X)
    if 0x2800 <= addr_a < 0x2800 + TILES_PER_NAMETABLE and 0x2800 <= addr_b < 0x2800 + TILES_PER_NAMETABLE:
        return ((addr_a - 0x2800) // TILES_X) == ((addr_b - 0x2800) // TILES_X)
    return False


def merge_horizontal_runs(horizontal_runs, next_nt, protected_positions=frozenset()):
    if next_nt is None:
        return horizontal_runs
    merged = []
    for ppu_addr, values, increment in sorted(horizontal_runs, key=lambda item: item[0]):
        if (
            merged
            and increment == 1
            and merged[-1][2] == 1
            and len(merged[-1][1]) < 255
        ):
            prev_addr, prev_values, _ = merged[-1]
            prev_end = prev_addr + len(prev_values)
            gap = ppu_addr - prev_end
            if (
                0 <= gap <= MERGE_HORIZONTAL_GAP_MAX
                and len(prev_values) + gap + len(values) <= 255
                and same_ppu_row(prev_addr, ppu_addr)
            ):
                filler_pos = ppu_addr_to_pos(prev_end)
                if not any((filler_pos + i) in protected_positions for i in range(gap)):
                    filler_values = tuple(next_nt[filler_pos + i] for i in range(gap))
                    merged[-1] = (prev_addr, prev_values + filler_values + values, 1)
                    continue
        merged.append((ppu_addr, values, increment))
    return merged


def runs_for_tile_changes(changes, next_nt=None, protected_positions=frozenset()):
    remaining = {pos: value for pos, value in changes}
    horizontal_runs = []
    vertical_runs = []

    while remaining:
        pos = min(remaining)
        horizontal_positions = [pos]
        next_pos = pos + 1
        while (
            next_pos in remaining
            and pos_to_ppu_addr(next_pos) == pos_to_ppu_addr(horizontal_positions[-1]) + 1
            and len(horizontal_positions) < 255
        ):
            horizontal_positions.append(next_pos)
            next_pos += 1

        vertical_positions = [pos]
        next_pos = pos + TILES_X
        while (
            next_pos in remaining
            and same_nametable_pos(pos, next_pos)
            and len(vertical_positions) < 255
        ):
            vertical_positions.append(next_pos)
            next_pos += TILES_X

        if len(vertical_positions) >= 3 and len(vertical_positions) >= len(horizontal_positions):
            values = [remaining.pop(run_pos) for run_pos in vertical_positions]
            vertical_runs.append((pos_to_ppu_addr(pos), tuple(values), 32))
        else:
            values = [remaining.pop(run_pos) for run_pos in horizontal_positions]
            horizontal_runs.append((pos_to_ppu_addr(pos), tuple(values), 1))

    return tuple(merge_horizontal_runs(horizontal_runs, next_nt, protected_positions) + vertical_runs)


def pos_to_tile_xy(pos):
    if pos < TILES_PER_NAMETABLE:
        return pos % TILES_X, pos // TILES_X
    nt_pos = pos - TILES_PER_NAMETABLE
    return nt_pos % TILES_X, (nt_pos // TILES_X) + 30


def build_deltas(frames, protected_positions=frozenset()):
    deltas = []
    for frame_idx in range(len(frames)):
        next_idx = (frame_idx + 1) % len(frames)
        cur_frame = frames[frame_idx]
        next_frame = frames[next_idx]
        cur_nt = cur_frame["nt0"] + cur_frame["nt2"]
        next_nt = next_frame["nt0"] + next_frame["nt2"]
        changes = [
            (pos, next_nt[pos])
            for pos in range(len(cur_nt))
            if cur_nt[pos] != next_nt[pos] and pos not in protected_positions
        ]
        deltas.append({
            "changes": changes,
            "next_nt": next_nt,
            "protected_positions": protected_positions,
            "cur_attr0": cur_frame["attr0"],
            "next_attr0": next_frame["attr0"],
            "cur_attr2": cur_frame["attr2"],
            "next_attr2": next_frame["attr2"],
        })
    return deltas


def make_chr_data(tile_list):
    chr_data = bytearray()
    for tile in tile_list:
        chr_data.extend(anim.tile_to_chr(tile))
    return chr_data


def packbits_encode(data):
    values = list(data)
    encoded = []
    idx = 0
    while idx < len(values):
        run_len = 1
        while idx + run_len < len(values) and run_len < 128 and values[idx + run_len] == values[idx]:
            run_len += 1
        if run_len >= 3:
            encoded.extend((0x80 | (run_len - 1), values[idx]))
            idx += run_len
            continue

        literal = []
        while idx < len(values) and len(literal) < 128:
            run_len = 1
            while idx + run_len < len(values) and run_len < 128 and values[idx + run_len] == values[idx]:
                run_len += 1
            if run_len >= 3:
                break
            literal.append(values[idx])
            idx += 1
        encoded.append(len(literal) - 1)
        encoded.extend(literal)
    return encoded


def pack_chr_tile_ids(tile_ids):
    values = list(tile_ids)
    encoded = []
    idx = 0
    while idx < len(values):
        run_len = 1
        while (
            idx + run_len < len(values)
            and run_len < 128
            and values[idx + run_len] == values[idx] + run_len
        ):
            run_len += 1
        if run_len >= 3:
            start = values[idx]
            encoded.extend((0x80 | (run_len - 1), start & 0xFF, (start >> 8) & 0x03))
            idx += run_len
            continue

        literal = []
        while idx < len(values) and len(literal) < 128:
            run_len = 1
            while (
                idx + run_len < len(values)
                and run_len < 128
                and values[idx + run_len] == values[idx] + run_len
            ):
                run_len += 1
            if run_len >= 3:
                break
            literal.append(values[idx])
            idx += 1

        encoded.append(len(literal) - 1)
        encoded.extend(tile_id & 0xFF for tile_id in literal)
        for start in range(0, len(literal), 4):
            bits = 0
            for bit, tile_id in enumerate(literal[start:start + 4]):
                bits |= ((tile_id >> 8) & 0x03) << (bit * 2)
            encoded.append(bits)
    return encoded


def build_global_chr_tiles(levels):
    global_tile_dict = {}
    global_tile_list = []
    for level in RENDERER_LEVELS:
        for variant in SOURCE_VARIANTS:
            variant_data = levels[level]["variants"][variant]
            global_tile_ids = []
            for tile in variant_data["tile_list"]:
                key = anim.tile_to_chr(tile)
                if key not in global_tile_dict:
                    global_tile_dict[key] = len(global_tile_list)
                    global_tile_list.append(tile)
                global_tile_ids.append(global_tile_dict[key])
            variant_data["global_tile_ids"] = global_tile_ids
    return global_tile_list


def estimate_variant_base_data_size(variant_data):
    frame0 = variant_data["frames"][0]
    chr_tile_count = len(variant_data["global_tile_ids"])
    return (
        len(pack_chr_tile_ids(variant_data["global_tile_ids"]))
        + len(variant_data["palette"])
        + len(packbits_encode(frame0["nt0"]))
        + len(packbits_encode(frame0["nt2"]))
        + len(packbits_encode(frame0["attr0"]))
        + len(packbits_encode(frame0["attr2"]))
        + 96
    )


def breakable_state_tiles(level, frame0, broken_frame):
    """Intact then broken wall state: 16 tiles and the 2x2 attribute bytes covering them."""
    rects = PREVIEW_BREAKABLE_STATE_RECTS.get(level, ())
    if not rects:
        return ()
    tile_x, tile_y, tile_w, tile_h = rects[0]
    if tile_w != 4 or tile_h != 4:
        raise RuntimeError(f"Level {level} breakable state rect must be 4x4 tiles")
    if tile_y < 30 or (tile_x | tile_y) & 1:
        raise RuntimeError(f"Level {level} breakable state rect must be attribute-aligned in the lower nametable")
    local_y = tile_y - 30
    state = []
    for frame in (frame0, broken_frame):
        nt = frame["nt0"] + frame["nt2"]
        state.extend(
            nt[(tile_y + row) * 32 + tile_x + col]
            for row in range(4)
            for col in range(4)
        )
        attr = list(frame0["attr2"])
        for y in (local_y, local_y + 2):
            for x in (tile_x, tile_x + 2):
                shift = ((y & 2) << 1) | (x & 2)
                palette_group = (frame["attr2"][(y >> 2) * 8 + (x >> 2)] >> shift) & 3
                set_attribute_quadrant(attr, x, y, palette_group)
        attr_base = (local_y >> 2) * 8 + (tile_x >> 2)
        state.extend(attr[attr_base + offset] for offset in (0, 1, 8, 9))
    return tuple(state)


def assign_banked_sections(sections):
    bank_usage = {bank: pack_bank_reserved(bank) for bank in DATA_PACK_BANKS}
    for section in sorted(sections, key=lambda item: item["size"], reverse=True):
        bank = min(DATA_PACK_BANKS, key=lambda candidate: bank_usage[candidate])
        new_size = bank_usage[bank] + section["size"]
        if new_size > PACK_BANK_BUDGET:
            raise RuntimeError(
                f"Generated NES preview data does not fit bank budget: "
                f"bank {bank} would be 0x{new_size:04X}"
            )
        bank_usage[bank] = new_size
        section["bank"] = bank
    return bank_usage


def assign_preview_banks(levels):
    sections = []
    global_chr_size = len(make_chr_data(levels["global_chr_tiles"])) + GLOBAL_CHR_SECTION_OVERHEAD
    sections.append({"kind": "global_chr", "size": global_chr_size})
    for level in RENDERER_LEVELS:
        data = levels[level]
        data_size = sum(estimate_variant_base_data_size(data["variants"][variant]) for variant in SOURCE_VARIANTS)
        sections.append({"kind": "data", "level": level, "size": data_size})

    bank_usage = assign_banked_sections(sections)
    for section in sections:
        if section["kind"] == "global_chr":
            levels["global_chr_bank"] = section["bank"]
        elif section["kind"] == "data":
            levels[section["level"]]["data_bank"] = section["bank"]
    return bank_usage


def write_preview_header(levels):
    with open(OUTPUT_PATH, "w") as f:
        dedup_arrays = {}

        def write_dedup_array(c_type, name, values, section_attr, bank, kind):
            data = bytes(values)
            key = (bank, kind, data)
            existing_name = dedup_arrays.get(key)
            if existing_name is not None:
                f.write(f"#define {name} {existing_name}\n")
            else:
                dedup_arrays[key] = name
                anim.write_array(f, c_type, name, values, section_attr)

        f.write("// Auto-generated by convert_nes_level_previews.py\n")
        f.write("#ifndef NES_LEVEL_PREVIEW_DATA_H\n")
        f.write("#define NES_LEVEL_PREVIEW_DATA_H\n\n")
        f.write("#include <stdint.h>\n\n")
        f.write(f"#define NES_LEVEL_PREVIEW_LEVEL_COUNT {len(SOURCE_LEVELS)}\n")
        f.write(f"#define NES_LEVEL_PREVIEW_FIRST_LEVEL {SOURCE_LEVELS[0]}\n")
        f.write(f"#define NES_LEVEL_PREVIEW_LAST_LEVEL {SOURCE_LEVELS[-1]}\n\n")
        f.write(f"#define NES_TITLE_RENDERER_LEVEL {TITLE_RENDERER_LEVEL}u\n\n")
        f.write(f"#define NES_PREVIEW_GLOBAL_CHR_BANK {levels['global_chr_bank']}u\n")
        f.write(f"#define NES_PREVIEW_GLOBAL_CHR_TILE_COUNT {len(levels['global_chr_tiles'])}u\n\n")

        global_chr_section_attr = f'__attribute__((section(".prg_rom_{levels["global_chr_bank"]}.rodata")))'
        anim.write_array(
            f,
            "unsigned char",
            "nes_preview_global_chr",
            make_chr_data(levels["global_chr_tiles"]),
            global_chr_section_attr,
        )

        for level in RENDERER_LEVELS:
            data = levels[level]
            section_attr = f'__attribute__((section(".prg_rom_{data["data_bank"]}.rodata")))'
            f.write(f"#define NES_LEVEL{level}_PREVIEW_FRAME_COUNT {data['frame_count']}\n")
            f.write(f"#define NES_LEVEL{level}_PREVIEW_SCROLL_Y {data['scroll_min']}u\n")
            f.write(f"#define NES_LEVEL{level}_PREVIEW_SCROLL_MAX_Y {data['scroll_max']}u\n")
            f.write(f"#define NES_LEVEL{level}_PREVIEW_DATA_BANK {data['data_bank']}u\n")
            for variant in SOURCE_VARIANTS:
                suffix = variant.lower()
                chr_tile_count = len(data["variants"][variant]["global_tile_ids"])
                f.write(f"#define NES_LEVEL{level}_PREVIEW_CHR_SIZE_{suffix.upper()} {chr_tile_count * 16}u\n")
                f.write(f"#define NES_LEVEL{level}_PREVIEW_CHR_TILE_COUNT_{suffix.upper()} {chr_tile_count}u\n")
            f.write("\n")

            for variant in SOURCE_VARIANTS:
                suffix = variant.lower()
                frames = data["variants"][variant]["frames"]
                frame0 = frames[0]
                global_tile_ids = data["variants"][variant]["global_tile_ids"]
                data_bank = data["data_bank"]
                write_dedup_array("uint8_t", f"nes_level{level}_preview_chr_stream_{suffix}", pack_chr_tile_ids(global_tile_ids), section_attr, data_bank, "chr_stream")
                write_dedup_array("unsigned char", f"nes_level{level}_preview_palette_{suffix}", data["variants"][variant]["palette"], section_attr, data_bank, "palette")
                write_dedup_array("unsigned char", f"nes_level{level}_preview_nt0_pb_{suffix}", packbits_encode(frame0["nt0"]), section_attr, data_bank, "nt0_pb")
                write_dedup_array("unsigned char", f"nes_level{level}_preview_nt2_pb_{suffix}", packbits_encode(frame0["nt2"]), section_attr, data_bank, "nt2_pb")
                write_dedup_array("unsigned char", f"nes_level{level}_preview_attr0_pb_{suffix}", packbits_encode(frame0["attr0"]), section_attr, data_bank, "attr0_pb")
                write_dedup_array("unsigned char", f"nes_level{level}_preview_attr2_pb_{suffix}", packbits_encode(frame0["attr2"]), section_attr, data_bank, "attr2_pb")
        # Unbanked: 20 bytes per [level][variant][intact, broken]
        f.write("#define NES_BREAKABLE_STATE_OFFSET(room) ((room) == 1u ? 0u : (room) == 9u ? 80u : 160u)\n")
        f.write('static const unsigned char nes_breakable_state_tiles[240] = {\n')
        for level in PREVIEW_BREAKABLE_STATE_RECTS:
            for variant in SOURCE_VARIANTS:
                state = levels[level]["variants"][variant]["breakable_state_tiles"]
                for start in (0, 20):
                    f.write("    " + ", ".join(f"0x{value:02x}" for value in state[start:start + 20]) + ",\n")
        f.write("};\n\n")
        f.write("#endif // NES_LEVEL_PREVIEW_DATA_H\n")


def write_flush_source(levels, bank_usage):
    with open(FLUSH_PATH, "w") as f:
        f.write("// Auto-generated by convert_nes_level_previews.py\n")
        f.write("// Banked direct ASM PPU writes for NES level preview animation deltas.\n")
        f.write("#include <stdint.h>\n\n")
    write_asm_tile_flush_data(levels, bank_usage)


def asm_runs_for_delta(delta):
    return tuple(runs_for_tile_changes(
        delta["changes"],
        delta.get("next_nt"),
        delta.get("protected_positions", frozenset()),
    ))


def palette_changes_for_delta(delta):
    """The attribute bytes a step changes: (low byte of the address in $2Bxx, value)."""
    if delta["cur_attr0"] != delta["next_attr0"]:
        raise RuntimeError("Palettes only change in the lower nametable")
    return [
        (0xC0 + idx, value)
        for idx, (current, value) in enumerate(zip(delta["cur_attr2"], delta["next_attr2"]))
        if current != value
    ]


def write_palette_changes(levels, c_f):
    """The palettes that change as a level's background moves. They are few, and the same in both
    art styles, so a table is much smaller than the direct writes used for the tiles."""
    moving = [
        level for level in RENDERER_LEVELS
        if any(palette_changes_for_delta(delta) for delta in levels[level]["variants"]["A"]["deltas"])
    ]
    if len(moving) != 1:
        raise RuntimeError(f"Expected one level with moving palettes, found {moving}")
    level = moving[0]
    steps_a, steps_b = (
        [palette_changes_for_delta(delta) for delta in levels[level]["variants"][variant]["deltas"]]
        for variant in SOURCE_VARIANTS
    )
    if steps_a != steps_b:
        raise RuntimeError(f"The palettes of level {level} move differently in the two art styles")
    starts = [0]
    for step in steps_a:
        starts.append(starts[-1] + len(step))
    changes = [change for step in steps_a for change in step]
    if len(changes) > 255:
        raise RuntimeError(f"Level {level} has {len(changes)} palette changes, the limit is 255")

    section = f'__attribute__((section(".prg_rom_{PALETTE_CHANGE_BANK}")))'
    c_f.write("// The palettes that change as the background moves: for each step, where its changes start.\n")
    c_f.write(f"const uint8_t lp_palette_level = {level}u;\n")
    anim.write_array(c_f, "uint8_t", "lp_palette_step_starts", starts, section)
    anim.write_array(c_f, "uint8_t", "lp_palette_addresses", [address for address, _ in changes], section)
    anim.write_array(c_f, "uint8_t", "lp_palette_values", [value for _, value in changes], section)
    print(f"Level {level}: {len(changes)} palette changes, at most {max(map(len, steps_a))} in a step")


def writes_for_asm_runs(runs):
    writes = []
    increment = 1
    for run in runs:
        ppu_addr, values = run[0], run[1]
        run_increment = run[2] if len(run) > 2 else 1
        if run_increment != increment:
            writes.append((0x2000, PPUCTRL_INC_32 if run_increment == 32 else PPUCTRL_INC_1))
            increment = run_increment
        writes.append((0x2006, (ppu_addr >> 8) & 0xFF))
        writes.append((0x2006, ppu_addr & 0xFF))
        for value in values:
            writes.append((0x2007, value))
    if increment != 1:
        writes.append((0x2000, PPUCTRL_INC_1))
    return writes


def asm_write_sequence_size(writes, include_rts=False):
    size = 1 if include_rts else 0
    future_positions = {}
    for idx, (_, value) in enumerate(writes):
        future_positions.setdefault(value, []).append(idx)
    future_indices = {value: 0 for value in future_positions}
    regs = {"a": None, "x": None, "y": None}

    for _, value in writes:
        future_indices[value] += 1
        if value not in regs.values():
            evict_reg = None
            farthest_next = -1
            for reg, reg_value in regs.items():
                if reg_value is None:
                    evict_reg = reg
                    break
                positions = future_positions[reg_value]
                pos_idx = future_indices[reg_value]
                next_use = positions[pos_idx] if pos_idx < len(positions) else 1 << 30
                if next_use > farthest_next:
                    farthest_next = next_use
                    evict_reg = reg
            regs[evict_reg] = value
            size += 2
        size += 3
    return size


def asm_write_sequence_cycles(writes, include_rts=False):
    cycles = 6 if include_rts else 0
    future_positions = {}
    for idx, (_, value) in enumerate(writes):
        future_positions.setdefault(value, []).append(idx)
    future_indices = {value: 0 for value in future_positions}
    regs = {"a": None, "x": None, "y": None}

    for _, value in writes:
        future_indices[value] += 1
        if value not in regs.values():
            evict_reg = None
            farthest_next = -1
            for reg, reg_value in regs.items():
                if reg_value is None:
                    evict_reg = reg
                    break
                positions = future_positions[reg_value]
                pos_idx = future_indices[reg_value]
                next_use = positions[pos_idx] if pos_idx < len(positions) else 1 << 30
                if next_use > farthest_next:
                    farthest_next = next_use
                    evict_reg = reg
            regs[evict_reg] = value
            cycles += 2
        cycles += 4
    return cycles


def asm_runs_size(runs, include_rts=False):
    return asm_write_sequence_size(writes_for_asm_runs(runs), include_rts)


def asm_runs_cycles(runs, include_rts=False):
    return asm_write_sequence_cycles(writes_for_asm_runs(runs), include_rts)


def write_asm_cached_writes(f, writes):
    future_positions = {}
    for idx, (_, value) in enumerate(writes):
        future_positions.setdefault(value, []).append(idx)
    future_indices = {value: 0 for value in future_positions}
    regs = {"a": None, "x": None, "y": None}
    load_op = {"a": "lda", "x": "ldx", "y": "ldy"}
    store_op = {"a": "sta", "x": "stx", "y": "sty"}

    for ppu_reg, value in writes:
        future_indices[value] += 1
        holders = [reg for reg, reg_value in regs.items() if reg_value == value]
        if holders:
            reg = holders[0]
        else:
            reg = None
            farthest_next = -1
            for candidate, reg_value in regs.items():
                if reg_value is None:
                    reg = candidate
                    break
                positions = future_positions[reg_value]
                pos_idx = future_indices[reg_value]
                next_use = positions[pos_idx] if pos_idx < len(positions) else 1 << 30
                if next_use > farthest_next:
                    farthest_next = next_use
                    reg = candidate
            regs[reg] = value
            f.write(f"    {load_op[reg]} #${value:02x}\n")
        f.write(f"    {store_op[reg]} ${ppu_reg:04x}\n")


def write_asm_sequence(f, runs):
    write_asm_cached_writes(f, writes_for_asm_runs(runs))


def value_writes_for_run(run):
    return [(0x2007, value) for value in run[1]]


def asm_value_helper_size(values, include_rts=False):
    return asm_write_sequence_size([(0x2007, value) for value in values], include_rts)


def asm_value_helper_cycles(values, include_rts=False):
    return asm_write_sequence_cycles([(0x2007, value) for value in values], include_rts)


def write_asm_values(f, values):
    write_asm_cached_writes(f, [(0x2007, value) for value in values])


def asm_addr_write_size(ppu_addr):
    return asm_write_sequence_size(
        (
            (0x2006, (ppu_addr >> 8) & 0xFF),
            (0x2006, ppu_addr & 0xFF),
        ),
        include_rts=False,
    )


def asm_addr_write_cycles(ppu_addr):
    return asm_write_sequence_cycles(
        (
            (0x2006, (ppu_addr >> 8) & 0xFF),
            (0x2006, ppu_addr & 0xFF),
        ),
        include_rts=False,
    )


def write_asm_addr(f, ppu_addr):
    write_asm_cached_writes(
        f,
        (
            (0x2006, (ppu_addr >> 8) & 0xFF),
            (0x2006, ppu_addr & 0xFF),
        ),
    )


def choose_fixed_value_helpers(frames, budget):
    candidates = {}
    for frame_idx, frame in enumerate(frames):
        for run_idx, run in enumerate(frame["runs"]):
            values = tuple(run[1])
            if not values:
                continue
            candidates.setdefault(values, []).append((frame_idx, run_idx))

    ranked = []
    for values, occurrences in candidates.items():
        if len(occurrences) < 2:
            continue
        helper_size = asm_value_helper_size(values, include_rts=True)
        if helper_size < SHARED_SEQUENCE_MIN_SIZE:
            continue
        switchable_saving = 0
        for frame_idx, run_idx in occurrences:
            run = frames[frame_idx]["runs"][run_idx]
            switchable_saving += asm_runs_size((run,), include_rts=False) - asm_addr_write_size(run[0]) - 3
        net_saving = switchable_saving - helper_size
        if net_saving > 0:
            ranked.append((net_saving, switchable_saving, helper_size, values, occurrences))

    ranked.sort(key=lambda item: (item[0] / item[2], item[0], item[1]), reverse=True)
    fixed_bytes = 0
    snippets = []

    for _, _, helper_size, values, occurrences in ranked:
        if fixed_bytes + helper_size > budget:
            continue
        usable = []
        for frame_idx, run_idx in occurrences:
            frame = frames[frame_idx]
            if frame["fixed_call_count"] >= FIXED_HELPER_MAX_CALLS_PER_FRAME:
                continue
            if run_idx in frame["value_covered"] or run_idx in frame["fixed_covered"]:
                continue
            usable.append((frame_idx, run_idx))
        if len(usable) < 2:
            continue

        switchable_saving = 0
        for frame_idx, run_idx in usable:
            run = frames[frame_idx]["runs"][run_idx]
            switchable_saving += asm_runs_size((run,), include_rts=False) - asm_addr_write_size(run[0]) - 3
        if switchable_saving <= helper_size:
            continue

        snippet = {
            "values": values,
            "size": helper_size,
            "uses": usable,
            "fixed": True,
        }
        snippets.append(snippet)
        snippet_idx = len(snippets) - 1
        fixed_bytes += helper_size
        for frame_idx, run_idx in usable:
            frame = frames[frame_idx]
            frame["value_starts"][run_idx] = snippet_idx
            frame["value_covered"].add(run_idx)
            frame["fixed_call_count"] += 1

    return snippets, fixed_bytes


def build_shared_candidates(frames, max_runs):
    candidates = {}
    for frame_idx, frame in enumerate(frames):
        runs = frame["runs"]
        max_len = min(max_runs, len(runs))
        for length in range(1, max_len + 1):
            for start in range(0, len(runs) - length + 1):
                key = runs[start:start + length]
                candidates.setdefault(key, []).append((frame_idx, start, length))

    ranked = []
    for key, occurrences in candidates.items():
        by_frame = {}
        for occurrence in occurrences:
            by_frame.setdefault(occurrence[0], []).append(occurrence)

        non_overlapping = []
        for frame_occurrences in by_frame.values():
            next_free = -1
            for occurrence in sorted(frame_occurrences, key=lambda item: item[1]):
                _, start, length = occurrence
                if start >= next_free:
                    non_overlapping.append(occurrence)
                    next_free = start + length

        if len(non_overlapping) < 2:
            continue
        body_size = asm_runs_size(key, include_rts=False)
        helper_size = body_size + 1
        if helper_size < SHARED_SEQUENCE_MIN_SIZE:
            continue
        switchable_saving = (body_size - 3) * len(non_overlapping)
        net_saving = switchable_saving - helper_size
        if net_saving > 0:
            ranked.append((net_saving, switchable_saving, helper_size, len(key), key, non_overlapping))

    ranked.sort(key=lambda item: (item[0] / item[2], item[0], item[1]), reverse=True)
    return ranked


def choose_fixed_shared_sequences(frames, budget):
    ranked = build_shared_candidates(frames, SHARED_SEQUENCE_MAX_RUNS)
    used_positions = [set(frame["value_covered"]) for frame in frames]
    frame_call_counts = [frame["fixed_call_count"] for frame in frames]
    snippets = []
    fixed_bytes = 0

    for _, _, helper_size, _, key, occurrences in ranked:
        if fixed_bytes + helper_size > budget:
            continue
        usable = []
        length = len(key)
        for frame_idx, start, _ in occurrences:
            if frame_call_counts[frame_idx] >= FIXED_HELPER_MAX_CALLS_PER_FRAME:
                continue
            if all(pos not in used_positions[frame_idx] for pos in range(start, start + length)):
                usable.append((frame_idx, start, length))
        if len(usable) < 2:
            continue

        body_size = helper_size - 1
        switchable_saving = (body_size - 3) * len(usable)
        if switchable_saving <= helper_size:
            continue

        snippet = {
            "runs": key,
            "size": helper_size,
            "uses": usable,
            "fixed": True,
        }
        snippets.append(snippet)
        snippet_idx = len(snippets) - 1
        fixed_bytes += helper_size
        for frame_idx, start, length in usable:
            frame = frames[frame_idx]
            frame["fixed_starts"][start] = snippet_idx
            for pos in range(start, start + length):
                frame["fixed_covered"].add(pos)
            used_positions[frame_idx].update(range(start, start + length))
            frame_call_counts[frame_idx] += 1
            frame["fixed_call_count"] += 1

    return snippets, fixed_bytes, max(frame_call_counts) if frame_call_counts else 0, sum(frame_call_counts)


def choose_local_shared_sequences(frames):
    ranked = build_shared_candidates(frames, SHARED_SEQUENCE_MAX_RUNS)
    used_positions = [set(frame["fixed_covered"]) | set(frame["value_covered"]) for frame in frames]
    frame_call_counts = [0 for _ in frames]
    snippets = []

    for _, _, helper_size, _, key, occurrences in ranked:
        usable = []
        length = len(key)
        for frame_idx, start, _ in occurrences:
            if frame_call_counts[frame_idx] >= LOCAL_HELPER_MAX_CALLS_PER_FRAME:
                continue
            if all(pos not in used_positions[frame_idx] for pos in range(start, start + length)):
                usable.append((frame_idx, start, length))
        if len(usable) < 2:
            continue

        body_size = helper_size - 1
        switchable_saving = (body_size - 3) * len(usable)
        if switchable_saving <= helper_size:
            continue

        snippet = {
            "runs": key,
            "size": helper_size,
            "uses": usable,
            "fixed": False,
        }
        snippets.append(snippet)
        snippet_idx = len(snippets) - 1
        for frame_idx, start, length in usable:
            frame = frames[frame_idx]
            frame["local_starts"][start] = snippet_idx
            for pos in range(start, start + length):
                frame["local_covered"].add(pos)
            used_positions[frame_idx].update(range(start, start + length))
            frame_call_counts[frame_idx] += 1

    return snippets, max(frame_call_counts) if frame_call_counts else 0, sum(frame_call_counts)


def choose_remote_shared_sequences(frames, value_snippets, fixed_snippets, local_snippets):
    ranked = build_shared_candidates(frames, SHARED_SEQUENCE_MAX_RUNS)
    used_positions = [
        set(frame["fixed_covered"]) | set(frame["value_covered"]) | set(frame["local_covered"])
        for frame in frames
    ]
    frame_segment_counts = [0 for _ in frames]
    frame_cycles = [
        frame_routine_cycles(frame, value_snippets, fixed_snippets, local_snippets)
        for frame in frames
    ]
    snippets = []

    for _, _, helper_size, _, key, occurrences in ranked:
        usable = []
        length = len(key)
        for frame_idx, start, _ in occurrences:
            if frame_cycles[frame_idx] > REMOTE_SHARED_MAX_DIRECT_CYCLES:
                continue
            if frame_segment_counts[frame_idx] >= REMOTE_SHARED_MAX_SEGMENTS_PER_FRAME:
                continue
            if all(pos not in used_positions[frame_idx] for pos in range(start, start + length)):
                usable.append((frame_idx, start, length))
        if len(usable) < 2:
            continue

        body_size = helper_size - 1
        dispatch_size_per_use = 3
        segment_size_per_use = 4
        switchable_saving = body_size * len(usable) - helper_size - (
            (dispatch_size_per_use + segment_size_per_use) * len(usable)
        )
        if switchable_saving <= 0:
            continue

        snippet = {
            "runs": key,
            "size": helper_size,
            "uses": usable,
            "fixed": False,
            "remote": True,
        }
        snippets.append(snippet)
        for frame_idx, start, length in usable:
            frame = frames[frame_idx]
            frame["remote_starts"][start] = snippet
            for pos in range(start, start + length):
                frame["remote_covered"].add(pos)
            used_positions[frame_idx].update(range(start, start + length))
            frame_segment_counts[frame_idx] += 1

    return snippets


def frame_ops(frame, value_snippets, fixed_snippets, local_snippets):
    ops = []
    runs = frame["runs"]
    idx = 0
    while idx < len(runs):
        fixed_idx = frame["fixed_starts"].get(idx)
        if fixed_idx is not None:
            snippet = fixed_snippets[fixed_idx]
            ops.append(("call", snippet))
            idx += len(snippet["runs"])
            continue

        local_idx = frame["local_starts"].get(idx)
        if local_idx is not None:
            snippet = local_snippets[local_idx]
            ops.append(("call", snippet))
            idx += len(snippet["runs"])
            continue

        value_idx = frame["value_starts"].get(idx)
        if value_idx is not None:
            snippet = value_snippets[value_idx]
            ops.append(("addr_call", (runs[idx][0], snippet)))
            idx += 1
            continue

        remote_snippet = frame["remote_starts"].get(idx)
        if remote_snippet is not None:
            idx += len(remote_snippet["runs"])
            continue

        chunk = []
        while (
            idx < len(runs)
            and idx not in frame["fixed_starts"]
            and idx not in frame["local_starts"]
            and idx not in frame["remote_starts"]
        ):
            if idx in frame["value_starts"]:
                break
            if (
                idx not in frame["fixed_covered"]
                and idx not in frame["local_covered"]
                and idx not in frame["value_covered"]
                and idx not in frame["remote_covered"]
            ):
                chunk.append(runs[idx])
            idx += 1
        if chunk:
            ops.append(("inline", tuple(chunk)))
    return ops


def frame_routine_size(frame, value_snippets, fixed_snippets, local_snippets):
    size = 1
    for op, payload in frame_ops(frame, value_snippets, fixed_snippets, local_snippets):
        if op == "call":
            size += 3
        elif op == "addr_call":
            ppu_addr, _ = payload
            size += asm_addr_write_size(ppu_addr) + 3
        else:
            size += asm_runs_size(payload, include_rts=False)
    return size


def frame_routine_cycles(frame, value_snippets, fixed_snippets, local_snippets):
    cycles = 6
    for op, payload in frame_ops(frame, value_snippets, fixed_snippets, local_snippets):
        if op == "call":
            cycles += 6 + asm_runs_cycles(payload["runs"], include_rts=True)
        elif op == "addr_call":
            ppu_addr, snippet = payload
            cycles += asm_addr_write_cycles(ppu_addr) + 6 + asm_value_helper_cycles(snippet["values"], include_rts=True)
        else:
            cycles += asm_runs_cycles(payload, include_rts=False)
    return cycles


def print_frame_timing_diagnostics(frames, value_snippets, fixed_snippets, local_snippets):
    timed = []
    for frame in frames:
        cycles = frame_routine_cycles(frame, value_snippets, fixed_snippets, local_snippets)
        size = frame_routine_size(frame, value_snippets, fixed_snippets, local_snippets)
        helper_calls = sum(
            1 for op, _ in frame_ops(frame, value_snippets, fixed_snippets, local_snippets)
            if op == "call" or op == "addr_call"
        )
        timed.append((cycles, size, helper_calls, frame))
    timed.sort(reverse=True, key=lambda item: item[0])
    print("Slowest generated NES animation frames:")
    for cycles, size, helper_calls, frame in timed[:16]:
        print(
            f"  level {frame['level']:02d}{frame['variant']} frame {frame['frame_idx']:02d}: "
            f"{cycles} cycles, {size} bytes, {helper_calls} helper calls, bank {frame['bank']}"
        )


def write_asm_tile_flush_data(levels, bank_usage):
    dispatch_bank_a = 0
    dispatch_bank_b = 1
    all_frames = []
    frames_by_level_variant = {}
    for level in RENDERER_LEVELS:
        for variant in SOURCE_VARIANTS:
            variant_frames = []
            for frame_idx, delta in enumerate(levels[level]["variants"][variant]["deltas"]):
                frame = {
                    "id": len(all_frames),
                    "level": level,
                    "variant": variant,
                    "frame_idx": frame_idx,
                    "runs": asm_runs_for_delta(delta),
                    "fixed_starts": {},
                    "fixed_covered": set(),
                    "value_starts": {},
                    "value_covered": set(),
                    "local_starts": {},
                    "local_covered": set(),
                    "remote_starts": {},
                    "remote_covered": set(),
                    "remote_segments": [],
                    "fixed_call_count": 0,
                    "bank": None,
                    "label": None,
                }
                variant_frames.append(frame)
                all_frames.append(frame)
            frames_by_level_variant[(level, variant)] = variant_frames

    value_snippets, value_helper_bytes = choose_fixed_value_helpers(all_frames, VALUE_HELPER_BUDGET)
    for idx, snippet in enumerate(value_snippets):
        snippet["label"] = f"lpsv_{idx}"
    fixed_snippets, fixed_bytes, fixed_max_calls, fixed_total_calls = choose_fixed_shared_sequences(
        all_frames,
        FIXED_HELPER_BUDGET - value_helper_bytes,
    )
    for idx, snippet in enumerate(fixed_snippets):
        snippet["label"] = f"lpsf_{idx}"
    fixed_bytes += value_helper_bytes

    pack_items = []
    for level in RENDERER_LEVELS:
        for variant in SOURCE_VARIANTS:
            current = []
            current_size = 0
            for frame in frames_by_level_variant[(level, variant)]:
                size = frame_routine_size(frame, value_snippets, fixed_snippets, ())
                if current and current_size + size > PACK_FRAME_GROUP_TARGET:
                    pack_items.append((current_size, tuple(current)))
                    current = []
                    current_size = 0
                current.append(frame)
                current_size += size
            if current:
                pack_items.append((current_size, tuple(current)))

    packed_usage = dict(bank_usage)
    for size, frames in sorted(pack_items, key=lambda item: item[0], reverse=True):
        fitting = []
        for bank in ASM_PACK_BANKS:
            projected = packed_usage[bank] + size
            if projected <= PACK_BANK_BUDGET:
                fitting.append((projected, bank))
        if fitting:
            _, bank = min(fitting)
        else:
            bank = min(ASM_PACK_BANKS, key=lambda candidate: packed_usage[candidate] + size)
        for frame in frames:
            frame["bank"] = bank
            frame["label"] = f"lpf_{frame['id']}_b{bank}"
        packed_usage[bank] += size

    local_snippets = []
    local_max_calls = 0
    local_total_calls = 0
    for bank in ASM_PACK_BANKS:
        bank_frames = [frame for frame in all_frames if frame["bank"] == bank]
        if not bank_frames:
            continue
        before_usage = bank_usage[bank] + sum(frame_routine_size(frame, value_snippets, fixed_snippets, ()) for frame in bank_frames)
        saved_local_state = [
            (frame, dict(frame["local_starts"]), set(frame["local_covered"]))
            for frame in bank_frames
        ]
        bank_snippets, bank_max_calls, bank_total_calls = choose_local_shared_sequences(bank_frames)
        snippet_offset = len(local_snippets)
        for idx, snippet in enumerate(bank_snippets):
            snippet["bank"] = bank
            snippet["label"] = f"lpsl_{bank}_{idx}"
        for frame in bank_frames:
            if snippet_offset:
                frame["local_starts"] = {
                    start: snippet_idx + snippet_offset
                    for start, snippet_idx in frame["local_starts"].items()
                }
        after_usage = (
            bank_usage[bank]
            + sum(snippet["size"] for snippet in bank_snippets)
            + sum(frame_routine_size(frame, value_snippets, fixed_snippets, local_snippets + bank_snippets) for frame in bank_frames)
        )
        if after_usage < before_usage:
            local_max_calls = max(local_max_calls, bank_max_calls)
            local_total_calls += bank_total_calls
            local_snippets.extend(bank_snippets)
        else:
            for frame, starts, covered in saved_local_state:
                frame["local_starts"] = starts
                frame["local_covered"] = covered

    remote_snippets = choose_remote_shared_sequences(all_frames, value_snippets, fixed_snippets, local_snippets)
    for idx, snippet in enumerate(remote_snippets):
        snippet["label"] = f"lpsr_{idx}"

    bank_usage = dict(bank_usage)
    for snippet in local_snippets:
        bank_usage[snippet["bank"]] += snippet["size"]
    for frame in all_frames:
        size = frame_routine_size(frame, value_snippets, fixed_snippets, local_snippets)
        bank_usage[frame["bank"]] += size

    for snippet_idx, snippet in enumerate(sorted(remote_snippets, key=lambda item: item["size"] + 4 * len(item["uses"]), reverse=True)):
        segment_size = snippet["size"] + 4 * len(snippet["uses"])
        bank = min(ASM_PACK_BANKS, key=lambda candidate: bank_usage[candidate] + segment_size)
        snippet["bank"] = bank
        bank_usage[bank] += snippet["size"]
        for use_idx, (frame_idx, _, _) in enumerate(snippet["uses"]):
            frame = all_frames[frame_idx]
            segment = {
                "bank": bank,
                "label": f"lpr_{snippet_idx}_{use_idx}_b{bank}",
                "snippet": snippet,
            }
            frame["remote_segments"].append(segment)
            bank_usage[bank] += 4

    overflowing_banks = [
        bank for bank in ASM_PACK_BANKS
        if bank_usage[bank] > PACK_BANK_BUDGET + PACK_BANK_MODEL_TOLERANCE
    ]
    if overflowing_banks:
        print_frame_timing_diagnostics(all_frames, value_snippets, fixed_snippets, local_snippets)
        detail = ", ".join(
            f"{bank}=0x{bank_usage[bank]:04X}" for bank in overflowing_banks
        )
        raise RuntimeError(
            f"NES preview generated ASM does not fit bank budget: {detail}"
        )

    max_segments = 1
    frame_entries_by_variant = {variant: [] for variant in SOURCE_VARIANTS}
    for variant in SOURCE_VARIANTS:
        for level in RENDERER_LEVELS:
            for frame in frames_by_level_variant[(level, variant)]:
                if frame["remote_segments"]:
                    raise RuntimeError("NES animation remote segments are disabled for vblank timing")
                frame_entries_by_variant[variant].append((frame["bank"], frame))

    common_dispatch_size = (SOURCE_LEVELS[-1] + 1) * 3 + 64
    dispatch_sizes = {}
    for variant in SOURCE_VARIANTS:
        dispatch_sizes[variant] = (
            len(frame_entries_by_variant[variant]) * 3
            + 64
        )
    if common_dispatch_size + dispatch_sizes["A"] > PACK_BANK_RESERVED[dispatch_bank_a]:
        raise RuntimeError(
            f"NES preview ASM dispatch A data exceeds reserved bank space: "
            f"0x{common_dispatch_size + dispatch_sizes['A']:04X} > 0x{PACK_BANK_RESERVED[dispatch_bank_a]:04X}"
        )
    if dispatch_sizes["B"] > PACK_BANK_RESERVED[dispatch_bank_b]:
        raise RuntimeError(
            f"NES preview ASM dispatch B data exceeds reserved bank space: "
            f"0x{dispatch_sizes['B']:04X} > 0x{PACK_BANK_RESERVED[dispatch_bank_b]:04X}"
        )
    bank_usage[dispatch_bank_a] = (
        bank_usage[dispatch_bank_a]
        - PACK_BANK_RESERVED[dispatch_bank_a]
        + common_dispatch_size
        + dispatch_sizes["A"]
    )
    bank_usage[dispatch_bank_b] = (
        bank_usage[dispatch_bank_b]
        - PACK_BANK_RESERVED[dispatch_bank_b]
        + dispatch_sizes["B"]
    )

    with open(FLUSH_ASM_PATH, "w") as asm_f, open(FLUSH_PATH, "a") as c_f:
        asm_f.write("; Auto-generated by convert_nes_level_previews.py\n")
        asm_f.write("; Banked direct PPU tile writes for NES level preview animations.\n\n")

        c_f.write("// Direct ASM tile flush dispatch for NES level preview animations.\n")
        c_f.write(f"#define LP_PREVIEW_DISPATCH_BANK_A {dispatch_bank_a}u\n")
        c_f.write(f"#define LP_PREVIEW_DISPATCH_BANK_B {dispatch_bank_b}u\n")
        c_f.write(f"#define LP_PREVIEW_MAX_SEGMENTS {max_segments}u\n\n")
        c_f.write("typedef void (*lp_asm_flush_fn_t)(void);\n\n")
        write_palette_changes(levels, c_f)
        c_f.write("const uint8_t lp_preview_dispatch_bank_a = LP_PREVIEW_DISPATCH_BANK_A;\n")
        c_f.write("const uint8_t lp_preview_dispatch_bank_b = LP_PREVIEW_DISPATCH_BANK_B;\n")
        c_f.write("const uint8_t lp_preview_max_segments = LP_PREVIEW_MAX_SEGMENTS;\n\n")
        for frame in all_frames:
            c_f.write(f"extern void {frame['label']}(void);\n")
        c_f.write("\n")

        if value_snippets or fixed_snippets:
            asm_f.write('.section .prg_rom_fixed.text,"ax"\n\n')
            for snippet in value_snippets:
                asm_f.write(f"{snippet['label']}:\n")
                write_asm_values(asm_f, snippet["values"])
                asm_f.write("    rts\n\n")
            for snippet in fixed_snippets:
                asm_f.write(f"{snippet['label']}:\n")
                write_asm_sequence(asm_f, snippet["runs"])
                asm_f.write("    rts\n\n")

        for bank in ASM_PACK_BANKS:
            bank_snippets = [snippet for snippet in local_snippets if snippet["bank"] == bank]
            bank_remote_snippets = [snippet for snippet in remote_snippets if snippet.get("bank") == bank]
            bank_frames = [frame for frame in all_frames if frame["bank"] == bank]
            bank_remote_segments = [
                segment
                for frame in all_frames
                for segment in frame["remote_segments"]
                if segment["bank"] == bank
            ]
            if not bank_snippets and not bank_remote_snippets and not bank_frames and not bank_remote_segments:
                continue
            asm_f.write(f'.section .prg_rom_{bank}.text,"ax"\n\n')
            for snippet in bank_snippets:
                asm_f.write(f"{snippet['label']}:\n")
                write_asm_sequence(asm_f, snippet["runs"])
                asm_f.write("    rts\n\n")
            for snippet in bank_remote_snippets:
                asm_f.write(f"{snippet['label']}:\n")
                write_asm_sequence(asm_f, snippet["runs"])
                asm_f.write("    rts\n\n")
            for segment in bank_remote_segments:
                asm_f.write(f".globl {segment['label']}\n")
                asm_f.write(f"{segment['label']}:\n")
                asm_f.write(f"    jsr {segment['snippet']['label']}\n")
                asm_f.write("    rts\n\n")
            for frame in bank_frames:
                asm_f.write(f".globl {frame['label']}\n")
                asm_f.write(f"{frame['label']}:\n")
                for op, payload in frame_ops(frame, value_snippets, fixed_snippets, local_snippets):
                    if op == "call":
                        asm_f.write(f"    jsr {payload['label']}\n")
                    elif op == "addr_call":
                        ppu_addr, snippet = payload
                        write_asm_addr(asm_f, ppu_addr)
                        asm_f.write(f"    jsr {snippet['label']}\n")
                    else:
                        write_asm_sequence(asm_f, payload)
                asm_f.write("    rts\n\n")

        level_offsets = [0] * (SOURCE_LEVELS[-1] + 1)
        frame_counts = [0] * (SOURCE_LEVELS[-1] + 1)
        offset = 0
        for level in RENDERER_LEVELS:
            level_offsets[level] = offset
            frame_counts[level] = levels[level]["frame_count"]
            offset += levels[level]["frame_count"]

        dispatch_section = f'__attribute__((section(".prg_rom_{dispatch_bank_a}")))'
        anim.write_array(c_f, "uint16_t", "lp_level_frame_offsets", level_offsets, dispatch_section)
        anim.write_array(c_f, "uint8_t", "lp_level_frame_counts", frame_counts, dispatch_section)

        for variant in SOURCE_VARIANTS:
            suffix = variant.lower()
            variant_dispatch_bank = dispatch_bank_a if variant == "A" else dispatch_bank_b
            dispatch_section = f'__attribute__((section(".prg_rom_{variant_dispatch_bank}")))'
            banks = [bank for bank, _ in frame_entries_by_variant[variant]]
            anim.write_array(c_f, "uint8_t", f"lp_frame_banks_{suffix}", banks, dispatch_section)
            c_f.write(f"{dispatch_section}\n")
            c_f.write(f"const lp_asm_flush_fn_t lp_flush_table_{suffix}[{len(frame_entries_by_variant[variant])}] = {{\n")
            for _, frame in frame_entries_by_variant[variant]:
                c_f.write(f"    {frame['label']},\n")
            c_f.write("};\n\n")

    total_asm_size = sum(bank_usage[bank] - pack_bank_reserved(bank) for bank in DATA_PACK_BANKS)
    max_helper_calls = 0
    total_helper_calls = 0
    for frame in all_frames:
        helper_calls = sum(
            1 for op, _ in frame_ops(frame, value_snippets, fixed_snippets, local_snippets)
            if op == "call" or op == "addr_call"
        )
        max_helper_calls = max(max_helper_calls, helper_calls)
        total_helper_calls += helper_calls
    print(
        f"Generated NES preview ASM: dispatch banks {dispatch_bank_a}/{dispatch_bank_b}, max {max_segments} banked segments/frame, "
        f"{total_helper_calls} helper calls across all frames, max {max_helper_calls} per frame, "
        f"fixed helpers 0x{fixed_bytes:04X}/{FIXED_HELPER_BUDGET:04X}"
    )
    for bank in DATA_PACK_BANKS:
        print(f"  PRG bank {bank:02d}: 0x{bank_usage[bank]:04X}/0x{PACK_BANK_BUDGET:04X}")


def process_level(level):
    variants = {}
    frame_count = None
    scroll_min = None
    scroll_max = None

    for variant in SOURCE_VARIANTS:
        tile_dict = {}
        tile_list = []
        source_name, img, raw_frames = load_strip(level, variant)
        if frame_count is None:
            frame_count = len(raw_frames)
        elif frame_count != len(raw_frames):
            raise RuntimeError(f"Level {level} variants disagree on frame count: {frame_count} vs {len(raw_frames)}")

        variant_scroll_min, variant_scroll_max = find_scroll_bounds(raw_frames)
        if scroll_min is None:
            scroll_min = variant_scroll_min
            scroll_max = variant_scroll_max
        elif scroll_min != variant_scroll_min or scroll_max != variant_scroll_max:
            raise RuntimeError(
                f"Level {level} variants disagree on scroll bounds: "
                f"{scroll_min}-{scroll_max} vs {variant_scroll_min}-{variant_scroll_max}"
            )

        broken_raw_frame = raw_frames[1].copy() if level in PREVIEW_BREAKABLE_STATE_RECTS else None
        normalize_preview_state_tiles(level, raw_frames)
        frames = [convert_frame(frame, tile_dict, tile_list) for frame in raw_frames]
        broken_frame = convert_frame(broken_raw_frame, tile_dict, tile_list) if broken_raw_frame is not None else None
        level_palette = image_palette_rgb(img)
        collapse_palette = best_collapse_palette_group(level_palette, variant)
        append_collapse_tiles(tile_dict, tile_list, level_palette, variant)
        if level == TITLE_RENDERER_LEVEL:
            attr0 = build_stable_title_attributes(raw_frames, 0)
            attr2 = build_stable_title_attributes(raw_frames, VIEWPORT_HEIGHT)
            for frame in frames:
                frame["attr0"] = attr0
                frame["attr2"] = attr2
        else:
            keep_palettes_while_empty(raw_frames, frames)
            apply_collapse_attributes(level, scroll_min or 0, collapse_palette, frames)
        palette = extract_title_palette(variant) if level == TITLE_RENDERER_LEVEL else extract_palette(img)
        if (level, variant) in BLACK_AFTER_CHEST:
            like = extract_palette(load_strip(BLACK_AFTER_CHEST[level, variant], variant)[1])
            palette = like[:AFTER_CHEST_PALETTES] + palette[AFTER_CHEST_PALETTES:]
        variants[variant] = {
            "source_name": source_name,
            "palette": palette + [collapse_palette],
            "tile_list": tile_list,
            "frames": frames,
            "breakable_state_tiles": breakable_state_tiles(level, frames[0], broken_frame),
        }

    protected_positions = dynamic_tile_protected_positions(level, scroll_min or 0)
    for variant in SOURCE_VARIANTS:
        variants[variant]["deltas"] = build_deltas(variants[variant]["frames"], protected_positions)

    data = {
        "variants": variants,
        "frame_count": frame_count,
        "scroll_min": scroll_min,
        "scroll_max": scroll_max,
    }
    for variant in SOURCE_VARIANTS:
        tile_count = len(variants[variant]["tile_list"])
        if tile_count > 256:
            raise RuntimeError(f"Too many unique tiles for NES level {level}{variant} preview: {tile_count}")

    return data


def main():
    levels = {level: process_level(level) for level in RENDERER_LEVELS}
    levels["global_chr_tiles"] = build_global_chr_tiles(levels)
    bank_usage = assign_preview_banks(levels)
    write_preview_header(levels)
    write_flush_source(levels, bank_usage)

    for level in RENDERER_LEVELS:
        data = levels[level]
        sources = ", ".join(data["variants"][variant]["source_name"] for variant in SOURCE_VARIANTS)
        tile_counts = "/".join(str(len(data["variants"][variant]["tile_list"])) for variant in SOURCE_VARIANTS)
        print(
            f"Level {level}: {data['frame_count']} frames, {tile_counts} variant tiles, "
            f"data bank {data['data_bank']}, scroll {data['scroll_min']}-{data['scroll_max']} from {sources}"
        )
        for variant in SOURCE_VARIANTS:
            counts = [len(delta["changes"]) for delta in data["variants"][variant]["deltas"]]
            print(f"  Variant {variant}: max {max(counts)} tile changes per delta")
    print(f"Wrote {OUTPUT_PATH} and {FLUSH_PATH}")


if __name__ == "__main__":
    main()
