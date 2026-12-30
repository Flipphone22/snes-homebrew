#!/usr/bin/env python3
"""intro.py GBA OUT.h: the camera's way in the decomp's intro (src/game/camera.c), for game/menu.c"""
import re
import sys
src = open(sys.argv[1] + '/sm64/src/game/camera.c').read()
out = '/* tools/intro.py, from the decomp\'s camera.c: index, speed, x, y, z */\n#pragma once\n'
for name, what in (('INTRO_FLY_FROM', 'sIntroStartToPipePosition'), ('INTRO_FLY_TO', 'sIntroStartToPipeFocus'), ('INTRO_PIPE_FROM', 'sIntroPipeToDialogPosition'), ('INTRO_PIPE_TO', 'sIntroPipeToDialogFocus'),
                   ('INTRO_GUIDE_AT', 'gIntroLakituStartToPipeFocus'), ('INTRO_GUIDE_LOOKS', 'gIntroLakituStartToPipeOffsetFromCamera')):
    body = re.findall(r'struct CutsceneSplinePoint %s\[\] = \{(.*?)\n\};' % what, src, re.S)[-1]      # the last one: not the European
    p = [tuple(int(v) for v in q) for q in re.findall(r'\{\s*(-?\d+),\s*(-?\d+),\s*\{\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\s*\}\s*\}', body)]
    assert p[-1][0] == -1 and len(p) > 8, (what, p)
    out += '#define %s %s\n' % (name, ', '.join('{ %d, %d, %d, %d, %d }' % q for q in p))
open(sys.argv[2], 'w', newline='\n').write(out)
