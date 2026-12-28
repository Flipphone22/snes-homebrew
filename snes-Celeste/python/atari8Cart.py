#!/usr/bin/env python
"""Put the CART header that Atari800 and Altirra read on a 128K MegaCart image.

Usage: atari8Cart.py image.bin celeste.car
"""
import sys

MEGACART_128K = 29


def main():
    image = open(sys.argv[1], "rb").read()
    assert len(image) == 128 * 1024, "a 128K MegaCart"
    header = b"CART" + MEGACART_128K.to_bytes(4, "big") + (sum(image) & 0xFFFFFFFF).to_bytes(4, "big") + bytes(4)
    open(sys.argv[2], "wb").write(header + image)


if __name__ == "__main__":
    main()
