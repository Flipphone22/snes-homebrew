#!/usr/bin/env python3
"""patch_decomp.py SM64DIR: struct Surface as this game has it (-DGAME_SURFACES; game/collision.c): the records of a level are 44 and 34 bytes, so only
what the decomp's code reads of a floor or wall is in it. Without the flag nothing changes. Once is enough; again does nothing"""
import re
import sys
d = sys.argv[1]
def patch(path, find, make):
    s = open(path, encoding='utf8').read()
    if 'GAME_SURFACES' in s:
        return
    m = re.search(find, s, re.S)
    assert m, path
    open(path, 'w', encoding='utf8').write(s[:m.start()] + make(m.group(0)) + s[m.end():])
    print('patched', path)
patch(d + '/include/types.h', r'struct Surface \{.*?\n\};\n', lambda t: '''#ifdef GAME_SURFACES
struct Surface { s16 type, force; s8 flags, room; s16 y; struct { f32 x, y, z; } normal; struct Object *object; f32 originOffset; };
#else
''' + t + '#endif\n')
patch(d + '/src/game/mario_step.c', r'struct Surface gWaterSurfacePseudoFloor = \{.*?\n\};\n', lambda t: '''#ifdef GAME_SURFACES
struct Surface gWaterSurfacePseudoFloor = { .type = SURFACE_VERY_SLIPPERY, .normal = { 0.0f, 1.0f, 0.0f } };
#else
''' + t + '#endif\n')
# (the opening, the ending and the credits, 12 KB, were left out here once: game/ending.inc plays them now)
