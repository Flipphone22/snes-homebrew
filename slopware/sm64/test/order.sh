#!/bin/bash
# In WSL: order.sh [PICTURES=300] [LEVELS="0 1"]: is anything painted over what is nearer? test/pc_order.c, in all areas; test/view.sh first
cd "$(dirname "$0")/.."; P=$(pwd); PICTURES=300; LEVELS="$(seq -s" " 0 44)"; for a in "$@"; do export "${a?}"; done; . test/fixcc.sh; H=~/sm64sa1; O=$H/order$TAG; mkdir -p $O; cd $H/gba
for f in $P/game/{collision,items,levels,game,objects,sound}.c $MARIO; do o=$O/$(basename $f .c).o; fixcc $o $f $CORE & done
$CC32 $CORE -I$P/game -c ${RENDER:-$P/game/render.c} -o $O/render.o & for f in pc_cartridge pc_order fixed_pc; do $CC32 $IPC -c $P/test/$f.c -o $O/$f.o & done; wait
rm -f $O/order; $CC32 $LL $O/*.o -lm -o $O/order || exit 1; cd $P
export O PICTURES; printf '%s\n' $LEVELS | xargs -P ${JOBS:-14} -I{} bash -c '$O/order {} $PICTURES 1 > $O/{}.txt 2> /dev/null'; for l in $LEVELS; do tail -2 $O/$l.txt; done
