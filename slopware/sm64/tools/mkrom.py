#!/usr/bin/env python3
"""mkrom.py snes.bin program.elf out.sfc [address:file...]: joins the cartridge (8 MB, SA-1).
Addresses from 1000000 on: the place in the ROM + 1000000, for the megabytes that come to D00000 when a level wants them"""
import struct
import sys

boot, elf = (open(p, 'rb').read() for p in sys.argv[1:3])
rom = bytearray(b'\xff' * 0x800000)
rom[:0x8000] = boot
rom[0x7800:0x7F00] = b'\xff' * 0x700                    # the SA-1's start: snes.cfg
taken = []


def put(address, data, what):
    at = address - 0xF800 + 0x7800 if address < 0x10000 else address - 0x1000000 if address >= 0x1000000 else address - 0xC00000
    assert 0 <= at and at + len(data) <= len(rom), '%s does not fit: %X' % (what, address)
    for a, b, other in taken:
        assert at + len(data) <= a or at >= b, '%s overlaps %s at %X' % (what, other, address)
    assert at >= 0x7800 or not any(boot[at:min(at + len(data), 0x7800)]), '%s overlaps the SNES\'s own program at %X' % (what, address)
    taken.append((at, at + len(data), what))
    rom[at:at + len(data)] = data


phoff, = struct.unpack_from('<I', elf, 28)
phsize, phnum = struct.unpack_from('<HH', elf, 42)
used = 0
for i in range(phnum):
    kind, offset, _, address, size, _, _, _ = struct.unpack_from('<8I', elf, phoff + i * phsize)
    if kind == 1 and size:
        put(address, elf[offset:offset + size], 'program')
        used += size
extra = 0
for a in sys.argv[4:]:
    address, path = a.split(':', 1)
    data = open(path, 'rb').read()
    put(int(address, 16), data, path)
    extra += len(data)
rom[0x7FDC:0x7FE0] = b'\xff\xff\0\0'
s = sum(rom) & 0xFFFF
rom[0x7FDC:0x7FE0] = bytes([~s & 255, ~s >> 8 & 255, s & 255, s >> 8])
open(sys.argv[3], 'wb').write(rom)
print('SA-1 program: %d bytes, data: %d' % (used, extra))
