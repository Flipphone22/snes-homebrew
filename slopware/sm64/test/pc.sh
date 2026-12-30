#!/bin/bash
# In WSL: the game's own sources with 16.16 fixed point on the PC, all 23 scripts of sm64-gba, whole: how far they get from the
# N64's floats (tools/drift.py). The logs in ~/sm64sa1/fixed are what test/phys.sh compares the SA-1 with, bit for bit
cd "$(dirname "$0")/.."; P=$(pwd); . test/fixcc.sh; H=~/sm64sa1; O=$H/pc; mkdir -p $O $H/fixed; rm -f $O/*.o; cd $H/gba; jobs=()
for f in $P/game/{collision,items,levels}.c src/harness.c $MARIO; do fixcc $O/$(basename $f .c).o $f $CORE & jobs+=($!); done
for f in pc_cartridge fixed_pc; do $CC32 $IPC -c $P/test/$f.c -o $O/$f.o & jobs+=($!); done
for j in "${jobs[@]}"; do wait $j || exit 1; done
cp $H/host/platform_stdio.o $H/host/mario_anim_data.o $O/ 2>/dev/null
$CC32 $LL $O/*.o -o $O/harness || exit 1
for f in inputs/*.inp; do $O/harness < $f > $H/fixed/$(basename $f .inp).log 2>/dev/null & done; wait
python3 $P/tools/drift.py $H/ref $H/fixed
