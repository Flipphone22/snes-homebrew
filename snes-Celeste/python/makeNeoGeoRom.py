#!/usr/bin/env python
"""Put the Neo Geo's ROMs together in one .neo file, for emulators and flash carts.

Usage: makeNeoGeoRom.py program.bin sound.bin text.bin sprites.bin output.neo NAME
"""
import struct
import sys
from pathlib import Path


def padded(path, unit):
    data = Path(path).read_bytes()
    size = unit
    while size < len(data):
        size *= 2
    return data + b"\xFF" * (size - len(data))


def main():
    program, sound, text, sprites, output, name = sys.argv[1:]
    program = padded(program, 0x20000)
    sound = padded(sound, 0x10000)
    text = padded(text, 0x20000)
    sprites = padded(sprites, 0x100000)
    samples = bytes(0x10000)
    header = b"NEO\x01" + struct.pack("<6I", len(program), len(text), len(sound), len(samples), 0, len(sprites))
    header += struct.pack("<4I", 2026, 2, 0, 0x1337)  # year, genre (platformer), screenshot, game number
    header += name.encode().ljust(33, b"\0") + b"Homebrew".ljust(17, b"\0")
    # The program is stored with the bytes of every word swapped.
    swapped = bytearray(program)
    swapped[0::2], swapped[1::2] = program[1::2], program[0::2]
    Path(output).write_bytes(header.ljust(4096, b"\0") + swapped + text + sound + samples + sprites)


if __name__ == "__main__":
    main()
