#!/usr/bin/env python3
"""trim_anims.py anims.full.bin anims.bin: Mario's animation table with only what the game itself reads: the
headers and the three tracks of the root's translation (mario.c: find_mario_anim_flags_and_translation, animation of
the position). His pictures come from tools/mario.py.
The tracks only for those animations that move him, the others have one of 0: update_mario_pos_for_anim, return_mario_anim_y_translation and
end_obj_set_visual_pos are only reached with these (mario_actions_automatic.c, mario_actions_cutscene.c)."""
import os
import re
import struct
import sys

MOVE = """START_HANDSTAND RETURN_FROM_HANDSTAND HANDSTAND_IDLE UNLOCK_DOOR SUMMON_STAR RETURN_STAR_APPROACH_DOOR PULL_DOOR_WALK_IN PUSH_DOOR_WALK_IN
FINAL_BOWSER_RAISE_HAND_SPIN FINAL_BOWSER_WING_CAP_TAKE_OFF""".split()
names = [x[11:] for x in re.findall(r'\*/ (MARIO_ANIM_\w+)', open(os.path.expanduser('~/sm64sa1/gba/sm64/include/mario_animation_ids.h')).read())]
assert all(m in names for m in MOVE)

src = open(sys.argv[1], 'rb').read()
count, addr = struct.unpack_from('<II', src)
table = [struct.unpack_from('<II', src, 8 + 8 * i) for i in range(count)]
out = bytearray(8 + 8 * count)
struct.pack_into('<II', out, 0, count, addr)
done, still = {}, []
for i, (off, size) in enumerate(table):
    if names[i] not in MOVE:
        while len(out) & 3:
            out.append(0)
        struct.pack_into('<II', out, 8 + 8 * i, len(out), 24)
        still.append(len(out))
        out += src[off:off + 24]
        continue
    if (off, size) not in done:
        h = bytearray(src[off:off + 24])
        values, index = struct.unpack_from('<II', h, 12)      # offsets from the header
        attr = struct.unpack_from('<6H', src, off + index)
        data, new = b'', []
        for k in range(3):
            n, first = attr[2 * k], attr[2 * k + 1]
            new += [n, len(data) // 2]
            data += src[off + values + 2 * first:off + values + 2 * (first + n)]
        struct.pack_into('<II', h, 12, 24 + 12, 24)
        rec = bytes(h) + struct.pack('<6H', *new) + data
        while len(out) & 3:
            out.append(0)
        done[(off, size)] = (len(out), len(rec))
        out += rec
    struct.pack_into('<II', out, 8 + 8 * i, *done[(off, size)])
for o in still:        # one place for all of these: 0, 0, 0
    struct.pack_into('<II', out, o + 12, len(out) + 12 - o, len(out) - o)
out += struct.pack('<6Hh', 1, 0, 1, 0, 1, 0, 0)
open(sys.argv[2], 'wb').write(out)
# the same values as before, for every animation and frame
for i, (off, size) in enumerate(table):
    noff = struct.unpack_from('<I', out, 8 + 8 * i)[0]
    def tracks(b, o):
        values, index = struct.unpack_from('<II', b, o + 12)
        a = struct.unpack_from('<6H', b, o + index)
        return b[o:o + 12], b[o + 20:o + 24], [[struct.unpack_from('<h', b, o + values + 2 * (a[2 * k + 1] + min(f, a[2 * k] - 1)))[0] for f in range(400)] for k in range(3)]
    a, b = tracks(src, off), tracks(out, noff)
    assert a == b if names[i] in MOVE else a[:2] == b[:2] and b[2] == [[0] * 400] * 3, i
print('%d animations: %d bytes, were %d' % (count, len(out), len(src)))
