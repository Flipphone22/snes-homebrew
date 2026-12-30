"""Lossless row templates and shared four-row map groups for Core composites."""
from collections import Counter


def pack(rows, maps):
    assert len(rows) % 20 == 0
    rows = [tuple(rows[i:i+20]) for i in range(0, len(rows), 20)]
    templates = [rows[i] for i, _ in Counter(maps).most_common(32)]
    data = bytearray()
    offsets = []
    for row in rows:
        offsets.append(len(data))
        index = min(range(len(templates)), key=lambda k: sum(a != b for a, b in zip(row, templates[k])))
        changed = [i for i in range(20) if row[i] != templates[index][i]]
        if 4 + 2*len(changed) >= 41:
            data.append(255)
            for word in row:
                data.extend(word.to_bytes(2, 'little'))
        else:
            data.append(index)
            data.extend(sum(1 << i for i in changed).to_bytes(3, 'little'))
            for i in changed:
                data.extend(row[i].to_bytes(2, 'little'))
        # Independent decode of every emitted row, including flips/priority.
        at = offsets[-1]
        tag = data[at]
        if tag == 255:
            decoded = [int.from_bytes(data[j:j+2], 'little') for j in range(at+1, at+41, 2)]
        else:
            decoded = list(templates[tag])
            mask = int.from_bytes(data[at+1:at+4], 'little')
            pos = at+4
            for i in range(20):
                if mask & (1 << i):
                    decoded[i] = int.from_bytes(data[pos:pos+2], 'little')
                    pos += 2
        assert tuple(decoded) == row
    assert len(data) < 1 << 24 and max(maps) < 1 << 14
    groups = []
    words = []
    dictionary = {}
    for i in range(0, len(maps), 4):
        group = tuple(maps[i:i+4])
        group += (0,)*(4-len(group))
        if group not in dictionary:
            dictionary[group] = len(words)//4
            words.extend(group)
        groups.append(dictionary[group])
    assert len(groups) <= 65536 and len(words) <= 65536
    for i, n in enumerate(maps):
        assert words[groups[i//4]*4+(i&3)] == n
    arrays = [
        ('cs_core_row_templates', 'uint16_t', [v for row in templates for v in row]),
        ('cs_core_row_data', 'uint8_t', data),
        ('cs_core_row_offsets', 'uint16_t', [n & 65535 for n in offsets]),
        ('cs_core_row_banks', 'uint8_t', [n >> 16 for n in offsets]),
        ('cs_core_map_groups', 'uint16_t', groups),
        ('cs_core_map_words', 'uint16_t', words),
    ]
    size = sum(len(values)*(2 if typ == 'uint16_t' else 1) for _, typ, values in arrays)
    return arrays, dict(codec='template32-delta20/raw; dictionary4 row IDs',
                        map_groups=len(groups), unique_map_groups=len(dictionary),
                        decoded_row_bytes=len(rows)*40, decoded_map_bytes=len(maps)*2,
                        packed_bytes=size, saved_bytes=len(rows)*40+len(maps)*2-size,
                        verified_rows=len(rows), verified_map_ids=len(maps))
