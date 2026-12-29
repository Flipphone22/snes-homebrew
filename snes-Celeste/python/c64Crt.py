#!/usr/bin/env python
"""Make an EasyFlash CRT file, as VICE reads, from the banks of 16K in a row.

Usage: c64Crt.py image.bin celeste.crt NAME
"""
import sys

EASYFLASH = 32
FLASH_ROM = 2
BANK_SIZE = 0x4000
CHIP_SIZE = 0x2000


def main():
    image = open(sys.argv[1], "rb").read()
    assert len(image) % BANK_SIZE == 0, "whole banks"
    header = (b"C64 CARTRIDGE   " + (0x40).to_bytes(4, "big") + (0x0100).to_bytes(2, "big")
              + EASYFLASH.to_bytes(2, "big") + bytes([1, 0]) + bytes(6) + sys.argv[3].encode().ljust(32, b"\0"))
    chips = b""
    for bank in range(len(image) // BANK_SIZE):
        for chip, address in enumerate((0x8000, 0xA000)):
            start = bank * BANK_SIZE + chip * CHIP_SIZE
            chips += (b"CHIP" + (0x10 + CHIP_SIZE).to_bytes(4, "big") + FLASH_ROM.to_bytes(2, "big")
                      + bank.to_bytes(2, "big") + address.to_bytes(2, "big") + CHIP_SIZE.to_bytes(2, "big")
                      + image[start:start + CHIP_SIZE])
    open(sys.argv[2], "wb").write(header + chips)


if __name__ == "__main__":
    main()
