#!/usr/bin/env python3
"""mkrom.py boot.bin femto_ids.wad assets.bin prog.bin data.bin out.sfc
Joins the cartridge, fixes its checksum, and writes the ST018's ROM to st018.rom next to it."""
import os
import sys

boot, wad, assets, prog, data = (open(p, 'rb').read() for p in sys.argv[1:6])
assert len(boot) == 0x10000, hex(len(boot))
assert len(prog) <= 0x20000 and len(data) <= 0x8000, (len(prog), len(data))
rom = bytearray(b'\xff' * 0x400000)
rom[0:0x10000] = boot
rom[0x10000:0x10000 + len(wad)] = wad
rom[0x2A0000:0x2A0000 + len(assets)] = assets
rom[0xFFDC:0xFFE0] = b'\xff\xff\0\0'
s = sum(rom) & 0xFFFF
rom[0xFFDC:0xFFE0] = bytes([~s & 255, ~s >> 8 & 255, s & 255, s >> 8])
arm = prog.ljust(0x20000, b'\xff') + data.ljust(0x8000, b'\xff')
open(sys.argv[6], 'wb').write(rom)
os.makedirs(os.path.dirname(sys.argv[6]) or '.', exist_ok=True)
open(os.path.join(os.path.dirname(sys.argv[6]), 'st018.rom'), 'wb').write(arm)
# One file with the ST018's ROM after the cartridge's, for emulators that look for it there
open(os.path.splitext(sys.argv[6])[0] + '-embedded.sfc', 'wb').write(rom + arm)
print('ST018 program %d of 131072, data %d of 32768' % (len(prog), len(data)))
