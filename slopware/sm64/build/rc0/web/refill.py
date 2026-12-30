"""refill.py: the source files that the tools read, with their data put back from the cartridge image. Runs in the page.
pool(rom): the image and behind it all its MIO0 blocks unpacked. fill(text, pool, chars): a file as strip.py left it, whole again.
Marks: \\x01KIND OFFSET COUNT\\x01 lines; \\x02OFFSET COUNT\\x02 the first of COUNT numbers, \\x03 each further one; \\x04OFFSET\\x04 a text"""
import re, struct


def mio0(b, at, native=None):
    if native:
        return native(b, at)
    n, comp, raw = struct.unpack_from('>3I', b, at + 4)
    out, bits, c, r, i = bytearray(), at + 16, at + comp, at + raw, 0
    while len(out) < n:
        if b[bits + (i >> 3)] >> (7 - (i & 7)) & 1:
            out.append(b[r]); r += 1
        else:
            v = b[c] << 8 | b[c + 1]; c += 2
            k, d = (v >> 12) + 3, (v & 4095) + 1
            for _ in range(k):
                out.append(out[-d])
        i += 1
    return bytes(out[:n])


def pool(rom, native=None):
    out, at = [rom], rom.find(b'MIO0')
    while at >= 0:
        if at % 4 == 0:
            q = mio0(rom, at, native)
            out.append(q + bytes(-len(q) % 16))
        at = rom.find(b'MIO0', at + 4)
    return b''.join(out)


def charmap(text):
    """bytes -> what stands in the source for them; Latin before Japanese where one byte is both"""
    m = {}
    for l in text.split('\n'):
        g = re.match(r"\s*'(\\?.|[^']+)'\s*=\s*(.+)$", l.split('//')[0].rstrip())
        if g:
            v = bytes(int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]+)', g.group(2)))
            if v and not any('\u3000' <= c <= '\u30ff' or c > '\uff00' for c in g.group(1)):
                m.setdefault(v, "'" if g.group(1) == "\\'" else g.group(1))
    return m


def string(b, at, n, m):
    s, end = '', at + n
    while at < end:
        s += m[b[at:at + 1]]; at += 1
    return s


def lines(kind, b, at, n):
    if kind == 'V':
        return ''.join('    {{{%d, %d, %d}, %d, {%d, %d}, {0x%02x, 0x%02x, 0x%02x, 0x%02x}}},\n' % q for q in struct.iter_unpack('>3hH2h4B', b[at:at + 16 * n]))
    if kind in 'CD':
        return ''.join('    COL_VERTEX(%d, %d, %d),\n' % q if kind == 'C' else '    COL_TRI(%d, %d, %d),\n' % q for q in struct.iter_unpack('>3h', b[at:at + 6 * n]))
    if kind == 'E':
        return ''.join('    COL_TRI_SPECIAL(%d, %d, %d, %d),\n' % q for q in struct.iter_unpack('>4h', b[at:at + 8 * n]))
    if kind == 'T':
        return ''.join('    gsSP1Triangle(%d, %d, %d, 0x%x),\n' % (b[i + 5] // 10, b[i + 6] // 10, b[i + 7] // 10, b[i + 4]) for i in range(at, at + 8 * n, 8))
    if kind == 'U':
        return ''.join('    gsSP2Triangles(%d, %d, %d, 0x%x, %d, %d, %d, 0x%x),\n' % (b[i + 5] // 10, b[i + 6] // 10, b[i + 7] // 10, b[i + 4], b[i + 13] // 10, b[i + 14] // 10, b[i + 15] // 10, b[i + 12]) for i in range(at, at + 16 * n, 16))
    if kind == 'L':
        a, d = b[at:at + 3], b[at + 8:at + 11]
        return ' = gdSPDefLights1(\n    0x%02x, 0x%02x, 0x%02x,\n    0x%02x, 0x%02x, 0x%02x, 0x%02x, 0x%02x, 0x%02x\n);' % (*a, *d, *b[at + 16:at + 19])
    if kind in 'SAI':               # with a sign: 2, 1, 4 bytes
        w = {'S': 2, 'A': 1, 'I': 4}[kind]
        v = [str(int.from_bytes(b[i:i + w], 'big', signed=True)) for i in range(at, at + w * n, w)]
        return ''.join('    ' + ', '.join(v[i:i + 8]) + ',\n' for i in range(0, n, 8))
    if kind in 'HBW':
        w = {'H': 2, 'B': 1, 'W': 4}[kind]
        v = ['0x%0*X' % (2 * w, int.from_bytes(b[i:i + w], 'big')) for i in range(at, at + w * n, w)]
        return ''.join('    ' + ', '.join(v[i:i + 8]) + ',\n' for i in range(0, n, 8))
    raise ValueError(kind)


def fill(t, b, m):
    left, near = [], [0]

    def place(s):
        near[0] += int(s, 36) if s[0] != '-' else -int(s[1:], 36)
        return near[0]

    def one(g):
        s = g.group(0)
        if s[0] == '\x01':
            k, a, n = s[1], *s[2:-1].split(' ')
            return lines(k, b, place(a), int(n))
        if s[0] == '\x02':
            a, n = s[1:-1].split(' ')
            left[:] = struct.unpack_from('>%dh' % int(n), b, place(a))
            return str(_first(left))
        if s[0] == '\x03':
            return str(_first(left))
        a, n = s[1:-1].split(' ')
        return string(b, place(a), int(n), m)
    return re.sub('\x01[^\x01]*\x01|\x02[^\x02]*\x02|\x03|\x04[^\x04]*\x04', one, t)


def _first(l):
    v = l[0]
    del l[0]
    return v


def tree(blob, b, root):
    """blob: all files: name, 0, length of the text, itself..."""
    import os
    i, chars, files = 0, None, []
    while i < len(blob):
        j = blob.index(b'\0', i)
        n, = struct.unpack_from('<I', blob, j + 1)
        files.append((blob[i:j].decode(), blob[j + 5:j + 5 + n].decode('utf8')))
        i = j + 5 + n
    chars = charmap(dict(files)['sm64/charmap.txt'])
    for name, t in files:
        p = root + '/' + name
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'w', encoding='utf8', newline='') as f:
            f.write(fill(t, b, chars) if '\x01' in t or '\x02' in t or '\x04' in t else t)
