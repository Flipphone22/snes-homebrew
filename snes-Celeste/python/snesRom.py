#!/usr/bin/env python
"""The two steps of the SNES build that the compiler does not do.

    snesRom.py sound driver.spc sound.bin   what the console sends to its sound processor:
                                            start address, size, and the memory from 0x0200
    snesRom.py checksum rom.sfc             fill in the header's checksum
"""
import sys

LOAD_ADDRESS = 0x0200
SPC_HEADER_SIZE = 0x100
SPC_START = 0x25  # where an .spc file has the program counter
CHECKSUM = 0xFFDC


def sound(spc_path, out_path):
    spc = open(spc_path, "rb").read()
    memory = spc[SPC_HEADER_SIZE:SPC_HEADER_SIZE + 0xFFC0]  # above are the sound chip's start-up ROM and the stack
    program = memory[LOAD_ADDRESS:].rstrip(b"\0") + b"\0"
    assert len(program) <= 0xFFFC, "the sound does not fit in its bank"
    open(out_path, "wb").write(spc[SPC_START:SPC_START + 2] + len(program).to_bytes(2, "little") + program)
    print(f"Sound: {len(program)} bytes")


def checksum(path):
    rom = bytearray(open(path, "rb").read())
    rom[CHECKSUM:CHECKSUM + 4] = b"\xFF\xFF\0\0"
    total = sum(rom) & 0xFFFF
    rom[CHECKSUM:CHECKSUM + 4] = (total ^ 0xFFFF).to_bytes(2, "little") + total.to_bytes(2, "little")
    open(path, "wb").write(rom)


if __name__ == "__main__":
    {"sound": sound, "checksum": checksum}[sys.argv[1]](*sys.argv[2:])
