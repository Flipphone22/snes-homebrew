"""Precompute rounded BG2 light stamps and their shared 4bpp gradient tiles."""
import math
import struct

LEVELS = 10

def generate_lighting(root, planar):
    patterns = set()
    stamps = []
    def canonical(p):
        variants = [p, tuple(p[y*8+7-x] for y in range(8) for x in range(8)),
                    tuple(p[(7-y)*8+x] for y in range(8) for x in range(8)), tuple(reversed(p))]
        k = min(range(4), key=lambda i: variants[i])
        return variants[k], (k & 1)*0x4000 + (k >> 1)*0x8000
    for radius in range(1, 9):
        outer, inner = (radius+1)*16, (radius-1)*16
        side = outer//4+1
        for py in (0, 4):
            for px in (0, 4):
                entries = []
                for ty in range(side):
                    for tx in range(side):
                        a,b,c,d = [round(max(0, min(1, (math.hypot(tx*8+x-outer-px,
                                   ty*8+y-outer-py)-inner)/(outer-inner)))*(LEVELS-1))
                                   for y in (0,8) for x in (0,8)]
                        p = tuple(1+round((a*(8-x)*(8-y)+b*x*(8-y)+c*(8-x)*y+d*x*y)/64)
                                  for y in range(8) for x in range(8))
                        p, flip = canonical(p)
                        patterns.add(p); entries.append((p, flip))
                stamps.append((side, entries))
    # Comparing character IDs chooses the less opaque tile when lights overlap.
    ordered = sorted(patterns, key=lambda p: (sum(p), p))
    ids = {p:i for i,p in enumerate(ordered)}
    graphics = b''.join(planar(p) for p in ordered)
    words, offsets = [], []
    for side, entries in stamps:
        offsets.append(len(words)*2)
        words.extend(ids[p] | flip | 0x1400 for p,flip in entries)
    # PackBits-style word runs, expanded once at boot into $7F:6000.
    packed = bytearray(); i = 0
    while i < len(words):
        n = 1
        while i+n < len(words) and n < 128 and words[i+n] == words[i]: n += 1
        if n >= 3:
            packed.append(0x80 | (n-1)); packed += struct.pack('<H', words[i]); i += n
        else:
            start = i; i += n
            while i < len(words) and i-start < 128:
                if i+2 < len(words) and words[i] == words[i+1] == words[i+2]: break
                i += 1
            packed.append(i-start-1)
            packed += struct.pack('<'+'H'*(i-start), *words[start:i])
    payload = graphics + packed
    assert len(ordered) <= 512 and len(graphics) <= 16384
    assert len(payload) <= 32768, len(payload)
    assert len(words)*2 <= 0xa000
    dest = root/'src/assets'
    (dest/'lighting.bin').write_bytes(payload)
    (dest/'lighting.h').write_text('#pragma once\n'+
        '#define LIGHT_GFX_BYTES %du\n#define LIGHT_MAP_WORDS %du\n#define LIGHT_DARK_TILE %du\n#define LIGHT_MAP_CHECKSUM %du\n' %
        (len(graphics), len(words), len(ordered)-1, sum((i+1)*w for i,w in enumerate(words))&0xffffffff) +
        'static const uint16_t light_offsets[32] = {'+','.join(map(str, offsets))+'};\n')
    print('BG2 lighting:', len(ordered), 'tiles,', len(payload), 'ROM bytes,', len(words)*2, 'WRAM stamp bytes')
