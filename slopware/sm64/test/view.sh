#!/bin/bash
# In WSL: view.sh [FRAMES=300] [FIRST] [STEP]: the game on the PC, with the C renderer, all levels, the first four side by side; pictures in build/view/, a sheet of them in build/view.png
cd "$(dirname "$0")/.."; P=$(pwd); . test/fixcc.sh; H=~/sm64sa1; O=$H/view$TAG; mkdir -p $O build/view; rm -f build/view/*.ppm; cd $H/gba; jobs=(); objects=
for f in $P/game/{collision,items,levels,game,objects,sound}.c $MARIO; do o=$O/$(basename $f .c).o; fixcc $o $f $CORE $X & jobs+=($!); objects+=" $o"; done
$CC32 $CORE $X -c $P/game/render.c -o $O/render.o & jobs+=($!)
for f in pc_cartridge pc_view pc_truth fixed_pc; do $CC32 $IPC -c $P/test/$f.c -o $O/$f.o & jobs+=($!); objects+=" $O/$f.o"; done
for j in "${jobs[@]}"; do wait $j || exit 1; done
$CC32 $LL $objects $O/render.o -lm -o $O/view || exit 1
cd $P; for l in ${LEVELS:-$(seq 0 44)}; do while [ $(jobs -r | wc -l) -ge 15 ]; do wait -n; done; $O/view test/tour$l.keys ${1:-300} build/view ${2:-20} ${3:-50} $l $H/view$TAG$l.pic > $H/view$TAG$l.log 2> $O/$l.txt & done; wait; paste $O/[0-3].txt | cut -c1-150 | awk -F'\t' 'NR<=9{printf "%-12s", substr($1,1,12); for(i=1;i<=4;i++) printf "%s", substr($i,13); print ""}'
grep -A2 against $O/[0-9]*.txt | sed 's/.*view[^/]*.//'; grep -h overflow $O/[0-9]*.txt; python3 tools/sheet.py build/view.png build/view/*.ppm
