"""Makes the ROM of the SG-1000, ColecoVision or MSX game from the linker's
Intel HEX file, whose addresses are bank * 0x10000 + where the data is when
the console reads it (see the start-up file of each)."""
import sys

BANK = 0x4000
ROM_SIZE = 4 * BANK

# For each console: where each bank's addresses start, and where in the ROM
# the program's own addresses (bank 0) go.
CONSOLES = {
    # Banks 0 and 1 at 0x0000; bank 2 read at 0x4000, bank 3 copied to 0xA000.
    "sg1000": {"program": lambda a: a, "bases": {2: 0x4000, 3: 0xA000}},
    # Banks 0 and 1 at 0x4000; banks 2 and 3 read at 0x8000, so what runs then must be in
    # bank 0: all but the game itself, which must start there.
    "msx": {"program": lambda a: a - 0x4000 if 0x4000 <= a < 0xC000 else -1, "bases": {2: 0x8000, 3: 0x8000},
            "before": ("s__GAME", 0x8000)},
    # The last bank at 0x8000 and bank 0 at 0xC000, but for 0xFFC0 on, where reading
    # chooses the bank; banks 1 and 2 copied to 0x2000 and 0x4600.
    "coleco": {"program": lambda a: (a - 0x8000 + 3 * BANK if a < 0xC000 else a - 0xC000) if a < 0xFFC0 else -1,
               "bases": {1: 0x2000, 2: 0x4600}, "copied": "s__DATA"},
}


def read_hex(path):
    data, upper = {}, 0
    for line in open(path):
        line = line.strip()
        if not line.startswith(":"):
            continue
        raw = bytes.fromhex(line[1:])
        count, address, kind = raw[0], raw[1] << 8 | raw[2], raw[3]
        if kind == 0:
            for i, b in enumerate(raw[4:4 + count]):
                data[(upper << 16) + address + i] = b
        elif kind == 4:
            upper = raw[4] << 8 | raw[5]
    return data


def symbol(map_path, name):
    for line in open(map_path):
        words = line.split()
        if len(words) >= 2 and words[1] == name:
            return int(words[0], 16)
    sys.exit(f"{name} is not in {map_path}")


def main(console, hex_path, rom_path, map_path=None):
    rules = CONSOLES[console]
    if "before" in rules:
        name, limit = rules["before"]
        if symbol(map_path, name) > limit:
            sys.exit(f"{name} is after 0x{limit:04X}")
    variables = symbol(map_path, rules["copied"]) if "copied" in rules else None
    rom = bytearray([0xFF]) * ROM_SIZE
    used = set()
    for address, value in read_hex(hex_path).items():
        bank, low = address >> 16, address & 0xFFFF
        if bank == 0:
            offset = rules["program"](low)
        else:
            offset = bank * BANK + low - rules["bases"][bank]
            if not 0 <= low - rules["bases"][bank] < BANK:
                sys.exit(f"0x{address:06X} is outside bank {bank}")
            if variables is not None and low >= variables:
                sys.exit(f"0x{address:06X} would be copied over the variables, from 0x{variables:04X}")
        if not 0 <= offset < ROM_SIZE or offset in used:
            sys.exit(f"0x{address:06X} has no place in the ROM, or shares it")
        used.add(offset)
        rom[offset] = value
    open(rom_path, "wb").write(rom)


if __name__ == "__main__":
    main(*sys.argv[1:5])
