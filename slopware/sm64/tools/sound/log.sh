#!/bin/bash
# In WSL: builds notelog and logs the songs of tools/sound/songs.txt to ~/sm64sa1/sound/songN.log
cd "$(dirname "$0")/../.." || exit 1
G=~/sm64sa1/gba; O=~/sm64sa1/sound; A=$G/sm64/src/audio; mkdir -p $O; R="${ROM64:?the cartridge image}"
python3 - $A/seqplayer.c $O/seqplayer.c <<'P'
import sys
s = open(sys.argv[1]).read(); a = s.index('switch', s.rindex('void sequence_player_process_sequence(')); t = 'state->pc = seqPlayer->seqData + u16v;'
b = s.index(t, s.index(t, a) + 1)
open(sys.argv[2], 'w').write(s[:b] + '{ extern void jumped(int); if (state->depth == 0 && u16v < state->pc - seqPlayer->seqData) jumped(u16v); ' + t + ' }' + s[b + len(t):])
P
F="-w -include stddef.h -include stdio.h -include stdlib.h -include string.h -O1 -fno-strict-aliasing -fcommon -DVERSION_US -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -DF3D_OLD -I$G/sm64/include -I$G/sm64/src -I$G/sm64 -I$A"
gcc $F tools/sound/notelog.c $O/seqplayer.c $A/playback.c $A/effects.c $A/data.c -o $O/notelog -lm || exit 1
[ -n "$NOSONGS" ] || for q in $(grep -v '^#' tools/sound/songs.txt | cut -d' ' -f1; grep -v '^#' tools/sound/jingles.txt | cut -d' ' -f2); do $O/notelog "$R" song $q 0 480 $O/song$q.log & done; wait
