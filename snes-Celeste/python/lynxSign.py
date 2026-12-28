"""Sign the first stage of the Atari Lynx boot loader, so the console runs it.

    python lynxSign.py BOOT.bin KEYS.h OUT.s

BOOT.bin is the first stage, assembled for 0x0200 (see src/port/lynx_boot.s).
KEYS.h holds the keys as C arrays named lynx_private_exp and lynx_public_mod,
as in keys.h of lynx-encryption-tools; it is not part of this project.
OUT.s gets the signed bytes, which go at the start of the cartridge.

The console reads a count byte and blocks of 51 bytes, raises each block to
the third power modulo the public key, and adds up the bytes from the lowest:
the running sums are the code. Signing does all that the other way round.
"""
import re
import sys

BLOCK = 51
CODE_PER_BLOCK = BLOCK - 1


def key(text, name):
    body = re.search(name + r"\s*\[[^]]*\]\s*=\s*\{([^}]*)\}", text).group(1)
    return int.from_bytes(bytes(int(b, 16) for b in re.findall(r"0x[0-9a-fA-F]+", body)), "big")


def sign(code, private, public):
    out, before = [], 0
    for start in range(0, len(code), CODE_PER_BLOCK):
        part = code[start:start + CODE_PER_BLOCK]
        steps = [(part[i] - part[i - 1]) & 0xFF for i in range(CODE_PER_BLOCK - 1, 0, -1)]
        block = bytes([0x15] + steps + [(part[0] - before) & 0xFF])
        before = part[-1]
        out += pow(int.from_bytes(block, "big"), private, public).to_bytes(BLOCK, "little")
    return bytes([256 - len(out) // BLOCK]) + bytes(out)


def unsign(signed, public):
    """What the console's boot ROM does."""
    code, total = [], 0
    blocks = 256 - signed[0]
    for n in range(blocks):
        value = int.from_bytes(signed[1 + n * BLOCK:1 + (n + 1) * BLOCK], "little")
        plain = pow(value, 3, public).to_bytes(BLOCK, "big")
        for b in reversed(plain[1:]):
            total = (total + b) & 0xFF
            code.append(total)
    return bytes(code)


def main():
    boot, keys, out = sys.argv[1:4]
    code = open(boot, "rb").read()
    assert len(code) <= CODE_PER_BLOCK, f"the first stage is {len(code)} bytes; one block holds {CODE_PER_BLOCK}"
    code += bytes(CODE_PER_BLOCK - len(code))
    text = open(keys).read()
    public = key(text, "lynx_public_mod")
    signed = sign(code, key(text, "lynx_private_exp"), public)
    assert unsign(signed, public) == code
    rows = [", ".join(f"0x{b:02x}" for b in signed[i:i + 8]) for i in range(0, len(signed), 8)]
    with open(out, "w", newline="\n") as f:
        f.write("; Made by python/lynxSign.py from src/port/lynx_boot.s: the first stage of\n")
        f.write("; the boot loader, signed so that the console runs it.\n\n")
        f.write('        .section .start, "a"\n')
        f.writelines(f"        .byte   {row}\n" for row in rows)
    print(f"{out}: {len(signed)} bytes")


if __name__ == "__main__":
    main()
