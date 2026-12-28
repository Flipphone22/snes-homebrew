"""Signs an Atari 7800 cartridge, as the console's own ROM checks it.

At power-on an NTSC console hashes the cartridge from the page in the high
nibble of 0xFFF9 to 0xFFFF, leaving out the signature at 0xFF80 to 0xFFF7. The
signature, squared modulo Atari's public number, must equal the hash, or the
console starts the cartridge as a 2600 game. Signing takes a square root, which
needs Atari's private numbers: they are not in this project.

    a7800Sign.py sign ROM 7800sign.c OUT.s   write the signature as assembly
    a7800Sign.py check ROM                    warn if the signature is wrong

7800sign.c is Bruce Tomlin's signing program, from the 7800basic project; this
reads its numbers and does what it does.
"""
import re
import sys

SIGNATURE = 0xFF80
SIGNATURE_SIZE = 120

# Atari's public number, as the console's ROM has it.
PUBLIC = int(
    "09CAC9C6B412081B6058814B8601D8BFD925A07BDC3279843B7CBC2FE2E2FA8D0A003BC5ECAF2D8ACD06936AA5144677"
    "C46AB25336EF8CCE0CA26871D373E8F76D06B520EF23470C5155C8FEF458C43F20A76738B076E2C4D80563F83C583B2D"
    "22CC88B3718F1D800A87BDA15923E970E2D3EC4668804239", 16)


def cartridge(path):
    """The 64K the processor sees with the last bank at 0xC000: the end of the file."""
    data = open(path, "rb").read()
    memory = bytearray(0x10000)
    end = data[-0xC000:]
    memory[0x10000 - len(end):] = end
    return memory


def cart_hash(memory):
    """What the console's ROM computes; bytes 0 (high bits) and 4 are left free."""
    permutation = PERMUTATION
    start = memory[0xFFF9] & 0xF0
    acc = list(memory[0xFF00:0x10000])
    acc[0x80:0xF8] = [0] * SIGNATURE_SIZE

    def mix(page, table, a, carry):
        for i in range(256):
            n = a + acc[i] + carry
            carry = n >> 8 & 1
            n = (n & 0xFF) + memory[(page << 8) + i] + carry
            a = table[n & 0xFF]
            acc[i] = a
            carry = n >> 8 & 1
        return a, carry

    def rotate(carry):
        for i in range(256):
            n = (acc[i] << 1) + carry
            acc[i] = n & 0xFF
            carry = n >> 8 & 1
        return carry

    a, carry = 0, 1
    for page in range(start, 0xFF):
        a, carry = mix(page, permutation, a, carry)
        carry = 0
    carry = rotate(rotate(1))
    for page in range(0xFE, start - 1, -1):
        a, carry = mix(page, permutation[8:], a, carry)
        carry = 1
    result = [acc[i] ^ acc[i + 0x50] ^ acc[i + 0x88] for i in range(SIGNATURE_SIZE)]
    result[0] &= 0x07
    result[4] = 0
    return result


def unsign(signature):
    value = pow(int.from_bytes(bytes(signature), "big"), 2, PUBLIC)
    result = list(value.to_bytes(SIGNATURE_SIZE, "big"))
    result[0] &= 0x07
    result[4] = 0
    return result


def private_numbers(path):
    text = open(path).read()
    numbers = {}
    for name in ("p", "pexp", "q", "qexp", "n", "ap", "aq"):
        body = re.search(r"\b%s\[\]\s*=\s*\{([^}]*)\}" % name, text).group(1)
        numbers[name] = int.from_bytes(bytes(int(v, 16) for v in re.findall(r"0x[0-9A-Fa-f]+", body)), "big")
    assert numbers["n"] == PUBLIC, "these are not the numbers for Atari's public one"
    return numbers


def sign(memory, keys):
    k = private_numbers(keys)
    wanted = cart_hash(memory)
    for free in range(256):  # only some numbers have a square root
        wanted[4] = free
        value = int.from_bytes(bytes(wanted), "big")
        root = (k["aq"] * pow(value % k["q"], k["qexp"], k["q"])
                + k["ap"] * pow(value % k["p"], k["pexp"], k["p"])) % k["n"]
        if pow(root, 2, k["n"]) == value:
            return list(root.to_bytes(SIGNATURE_SIZE, "big"))
    sys.exit("No signature found.")


def main():
    if sys.argv[1] == "sign":
        memory = cartridge(sys.argv[2])
        signature = sign(memory, sys.argv[3])
        assert unsign(signature) == cart_hash(memory)
        lines = ["; Made by python/a7800Sign.py from the cartridge. Do not edit.",
                 '        .section .signature, "a"']
        for i in range(0, SIGNATURE_SIZE, 12):
            lines.append("        .byte   " + ", ".join("0x%02x" % b for b in signature[i:i + 12]))
        open(sys.argv[4], "w", newline="\n").write("\n".join(lines) + "\n")
    else:
        memory = cartridge(sys.argv[2])
        if unsign(memory[SIGNATURE:SIGNATURE + SIGNATURE_SIZE]) != cart_hash(memory):
            print("warning: the signature does not match 0x%04X-0xFFFF: an NTSC console will not start this."
                  " Sign it again: make -f Makefile.a7800 sign KEYS=path/to/7800sign.c"
                  % ((memory[0xFFF9] & 0xF0) << 8))


# The console's two byte permutations; the second starts eight bytes into the first.
PERMUTATION = bytes.fromhex(
    "C765ABCAEEF78309E1D0926762B672558E91DCC581BE782059B7E63D0645AFC8083138D1FB7384A9"
    "17FC3487A394FA90B8EDCE3B5B0A43D9F35382B30D6D5A609D51A7B91110BCE47F8041E7E3F65626"
    "35ECD6DF0C7FF49EAC5246EFCFBFA23FA41315974A1CB0428CB105588018772B023EA8491A6ACB6E"
    "0B8AEBF14F14798BD89F9B5719F82A2D760EE82E4BF90703DE93167ED4E5B2F07D7ADAD2A1CC1DE0"
    "5E23A095221E3685FE1F39AA8996AD0F2FC047275D24EAC3A5F5215F1B408FAE7425DDC17CCDA670"
    "D7337B2C75BB8699BD549A6C6332484C8DBA5C61C44E293712C6989CD5696BE2044DE9C2883ADB64"
    "01446FB5F23028FD50713CB46668C9D3CA83C7ABF76509EE")

if __name__ == "__main__":
    main()
