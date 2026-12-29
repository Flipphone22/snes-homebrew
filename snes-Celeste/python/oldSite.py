"""Graphics, rooms and sound of Celeste Old Site, Amegpo's mod of the PICO-8 game,
for generateConsoleAssets.py --old-site.

python/oldsite/cartridge_data.bin is the data of the cartridge (its first 0x4300
bytes, as in the PICO-8's memory) without its program.
"""
from pathlib import Path

ROOM_COUNT = 32
SUMMIT = 30

DREAM_BLOCK, TOKEN, MIRROR, SPRING = 73, 74, 86, 18
OBJECTS = {8, 11, 12, SPRING, 20, 22, 23, 26, 28, 64, TOKEN, MIRROR, 96, 118}
MAX_OBJECTS = 11 # these two are in src/port/port.h too
MAX_PLATFORMS = 6

DRAWN_FLAGS = 0x02 | 0x04
FLAG_SOLID, FLAG_ICE = 0x01, 0x10
# Collision flags of the game (COLLISION_... in src/oldsite/game.h).
COLLISION_SOLID, COLLISION_DREAM, COLLISION_ICE = 0x01, 0x40, 0x80
SPIKES = {17: 0x04, 27: 0x08, 43: 0x10, 59: 0x20}

# Numbers the cartridge's rooms do not use, for tiles made here. Must match common.h.
TOKEN_TURNING = [74, 75, 77, 88]  # 88 is 75 mirrored
TOKEN_COLLECTED = [82, 83, 84, 85]
TOKEN_ALL_COLLECTED = 21
DREAM_INSIDE = [73, 78, 79]
# Dream blocks with a border above (1), below (2), on the left (4) and on the right (8).
DREAM_BORDERS = dict(zip(range(1, 16), [32, 66, 67, 68, 69, 98, 99, 100, 101, 103, 104, 117, 122, 124, 125]))
DREAM_TILES = DREAM_INSIDE + list(DREAM_BORDERS.values())
MIRROR_TILES = {86: 123, 70: 78, 87: 124, 71: 79}  # the glass, and what the cartridge draws over the reflection

OBJECT_TILES = {
    TOKEN: TOKEN_TURNING + TOKEN_COLLECTED + [TOKEN_ALL_COLLECTED],
    MIRROR: list(MIRROR_TILES),
}

# Badeline is Madeline in other colours.
BADELINE_COLOURS = {8: 2, 15: 6, 3: 1, 1: 8, 7: 5}
FIRST_BADELINE = 135  # SPRITE_BADELINE in common.h
BADELINE_TILES = list(range(FIRST_BADELINE, FIRST_BADELINE + 7))
BADELINE_HAIR_TILES = [FIRST_BADELINE + 7, FIRST_BADELINE + 8]
SPRITE_COUNT = FIRST_BADELINE + 9

DATA = (Path(__file__).resolve().parent / "oldsite" / "cartridge_data.bin").read_bytes()


def recolour(tile, colours):
    return [[colours.get(c, c) for c in row] for row in tile]


def dream_tile(borders, stars):
    tile = [[0] * 8 for _ in range(8)]
    for x, y, colour in stars:
        tile[y][x] = colour
    for i in range(8):
        if borders & 1:
            tile[0][i] = 7
        if borders & 2:
            tile[7][i] = 7
        if borders & 4:
            tile[i][0] = 7
        if borders & 8:
            tile[i][7] = 7
    return tile


def load_sheet(extra_sprites):
    """Tiles 0 to 127 with those made here, then the sprites the game draws with shapes."""
    cartridge = []
    for t in range(128):
        start = (t // 16) * 512 + (t % 16) * 4
        cartridge.append([[DATA[start + y * 64 + x // 2] >> (4 * (x & 1)) & 15 for x in range(8)] for y in range(8)])
    tiles = [[row[:] for row in tile] for tile in cartridge]

    # Colour 8 is see-through in these, and black is not.
    for t in (74, 75, 77, 118, 119, 120):
        tiles[t] = recolour(cartridge[t], {8: 0})
    tiles[88] = [row[::-1] for row in tiles[75]]
    for number, t in zip(TOKEN_COLLECTED, TOKEN_TURNING):
        tiles[number] = recolour(tiles[t], {12: 7, 1: 6})
    tiles[TOKEN_ALL_COLLECTED] = recolour(tiles[74], {12: 2, 1: 6})
    for t, front in MIRROR_TILES.items():
        tiles[t] = [[(f if f != 8 else g) if (f if f != 8 else g) != 8 else 0 for g, f in zip(glass, over)]
                    for glass, over in zip(cartridge[t], cartridge[front])]

    tiles[DREAM_INSIDE[0]] = dream_tile(0, [(1, 2, 8), (5, 6, 11)])
    tiles[DREAM_INSIDE[1]] = dream_tile(0, [(6, 1, 10), (2, 5, 8)])
    tiles[DREAM_INSIDE[2]] = dream_tile(0, [(3, 3, 11), (6, 6, 10)])
    for borders, number in DREAM_BORDERS.items():
        tiles[number] = dream_tile(borders, [(2 + borders % 4, 2 + borders % 3, (8, 10, 11)[borders % 3])])

    tiles += extra_sprites
    assert len(tiles) == FIRST_BADELINE
    tiles += [recolour(tiles[t], BADELINE_COLOURS) for t in range(1, 8)]
    tiles += [recolour(tiles[t], BADELINE_COLOURS) for t in (128, 129)]
    return tiles


def map_cell(x, y):
    return DATA[0x2000 + y * 128 + x] if y < 32 else DATA[0x1000 + (y - 32) * 128 + x]


def dream_rectangles(cells):
    """The cartridge's create_dream_blocks: (x, y, width, height) in tiles."""
    rectangles, visited = [], set()
    for y in range(16):
        for x in range(16):
            if cells[y * 16 + x] != DREAM_BLOCK or (x, y) in visited:
                continue
            free = lambda a, b: a < 16 and b < 16 and cells[b * 16 + a] == DREAM_BLOCK and (a, b) not in visited
            width = next(w for w in range(1, 17) if not free(x + w, y))
            height = next(h for h in range(1, 17) if not all(free(x + i, y + h) for i in range(width)))
            rectangles.append((x, y, width, height))
            visited |= {(x + i, y + j) for i in range(width) for j in range(height)}
    return rectangles


def load_rooms():
    """Tiles, objects and spawn point of every room, and the collision flags of every tile."""
    rooms = []
    for n in range(ROOM_COUNT):
        cells = [map_cell(n % 8 * 16 + x, n // 8 * 16 + y) for y in range(16) for x in range(16)]
        rectangles = dream_rectangles(cells)
        covered = sorted((y + j) * 16 + x + i for x, y, w, h in rectangles for i in range(w) for j in range(h))
        # What lets the game use a collision flag instead of rectangles (see game.h).
        assert covered == [i for i, t in enumerate(cells) if t == DREAM_BLOCK]

        # The cartridge goes down each column; springs first, for linking them to falling blocks.
        objects = [(t, i % 16, i // 16) for i, t in enumerate(cells) if t in OBJECTS]
        objects.sort(key=lambda o: (o[0] != SPRING, o[1], o[2]))
        assert len(objects) <= MAX_OBJECTS, (n, len(objects))
        assert sum(t in (11, 12) for t, x, y in objects) <= MAX_PLATFORMS, n
        spawn = [[i % 16, i // 16] for i, t in enumerate(cells) if t == 1]
        assert len(spawn) == (1 if n <= SUMMIT else 0)

        tiles = []
        for i, t in enumerate(cells):
            if t == DREAM_BLOCK:
                is_dream = lambda x, y: 0 <= x < 16 and 0 <= y < 16 and cells[y * 16 + x] == DREAM_BLOCK
                x, y = i % 16, i // 16
                borders = (1 * (not is_dream(x, y - 1)) | 2 * (not is_dream(x, y + 1))
                           | 4 * (not is_dream(x - 1, y)) | 8 * (not is_dream(x + 1, y)))
                tiles.append(DREAM_BORDERS[borders] if borders else DREAM_INSIDE[(x + 2 * y) % 3])
            else:
                assert t not in DREAM_TILES or not DATA[0x3000 + t] & DRAWN_FLAGS, t
                tiles.append(t if DATA[0x3000 + t] & DRAWN_FLAGS else 0)
        rooms.append(dict(tiles=tiles, objects=objects, spawn=spawn[0] if spawn else [0, 0], rectangles=rectangles))

    tile_collision = []
    for t in range(128):
        flags = DATA[0x3000 + t]
        tile_collision.append((COLLISION_SOLID if flags & FLAG_SOLID else 0) | (COLLISION_ICE if flags & FLAG_ICE else 0)
                              | SPIKES.get(t, 0))
    for t in DREAM_TILES:
        tile_collision[t] = COLLISION_DREAM
    for t in [t for tiles in OBJECT_TILES.values() for t in tiles]:
        tile_collision[t] = 0
    return rooms, tile_collision


def load_sounds():
    """Sounds as the PICO-8 has them, and three channels of every pattern of the music."""
    sounds = [DATA[0x3200 + 68 * n:0x3200 + 68 * (n + 1)] for n in range(63)]
    music = [DATA[0x3100 + 4 * p + c] for p in range(44) for c in range(3)]
    return sounds, music


def report(rooms):
    names = {8: "key", 11: "platform", 12: "platform", 18: "spring", 20: "chest", 22: "balloon", 23: "falling block",
             26: "strawberry", 28: "flying strawberry", 64: "fake wall", 74: "token", 86: "mirror", 96: "big chest", 118: "flag"}
    totals = {}
    for n, room in enumerate(rooms):
        for kind, _, _ in room["objects"]:
            totals[names[kind]] = totals.get(names[kind], 0) + 1
        print(f"room {n:2} ({(n + 1) * 100:4} m): {len(room['objects']):2} objects, {len(room['rectangles']):2} dream blocks "
              f"of {sum(w * h for _, _, w, h in room['rectangles']):3} tiles, {len(set(room['tiles'])):2} different tiles")
    print("objects:", ", ".join(f"{count} {name}" for name, count in sorted(totals.items())))
