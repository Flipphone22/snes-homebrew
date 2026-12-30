#!/bin/bash
# (some numbers of a TERRAIN effect are none: notelog may fall over them.) In WSL: logs all of tools/sound/effects.txt with notelog, to ~/sm64sa1/sound/sfx-BANK-NUMBER.log
cd "$(dirname "$0")/../.." || exit 1
O=~/sm64sa1/sound; R="${ROM64:?the cartridge image}"
grep -v '^#' tools/sound/effects.txt | while read n b i t; do for k in $([ -n "$t" ] && seq 0 7 || echo 0); do v=$((0x$i + k)); echo "$b $v"; done; done | sort -u | R="$R" O=$O xargs -P 12 -L1 bash -c '$O/notelog "$R" sfx $0 $1 6 $O/sfx-$0-$1.log 2> /dev/null; exit 0'
