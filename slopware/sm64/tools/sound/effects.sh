#!/bin/bash
# In WSL: logs all of tools/sound/effects.txt with notelog, to ~/sm64sa1/sound/sfx-BANK-NUMBER.log
O=~/sm64sa1/sound; R="${ROM64:-/path/to/baserom.us.z64}"
grep -v '^#' tools/sound/effects.txt | while read n b i t; do for k in $([ -n "$t" ] && seq 0 7 || echo 0); do v=$((0x$i + k)); echo "$b $v"; done; done | sort -u | R="$R" O=$O xargs -P 12 -L1 bash -c '$O/notelog "$R" sfx $0 $1 6 $O/sfx-$0-$1.log'
