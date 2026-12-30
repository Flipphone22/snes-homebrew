#!/bin/bash
# In WSL: the levels' starts and collision from the decomp, into ~/sm64sa1/newall
cd "$(dirname "$0")/.."; P=$(pwd); H=~/sm64sa1; D=$H/newall; mkdir -p $D; cd $H/gba; M=$H/m32
eval "$(grep '^CC32=\|^DEF=\|^I=' $P/test/data.sh)"
A="bob wf ccm bitdw castle_grounds sl jrb lll thi wdw castle_courtyard bits castle_inside castle_inside2 castle_inside3 bbh hmc ssl ssl2 ssl3 ttm ttc rr ddd ddd2 bitfs bowser_1 bowser_2 bowser_3 pss totwc cotmc vcutm wmotr sa ccm2 jrb2 lll2 sl2 thi2 thi3 ttm2 ttm3 ttm4 wdw2"
python3 $P/tools/make_levels.py $H/gba $D $A || exit 1
$CC32 $I $DEF -O2 -w -fno-pie -c $D/levels_pc.c -o $D/levels_pc.o || exit 1
$CC32 $I $DEF -O2 -w -fno-pie -fno-strict-aliasing -c $P/tools/dump_levels.c -o $D/dump_levels.o || exit 1
objcopy --redefine-sym main=harness_main $H/host/harness.o $D/harness.o
$CC32 $LL $D/dump_levels.o $D/harness.o $D/levels_pc.o $(ls $H/host/*.o | grep -v "harness.o\|/levels.o") -lm -o $D/dump_levels || exit 1
n=$(echo $A | wc -w); for l in $(seq 0 $((n-1))); do echo $l; done | xargs -P 6 -I{} sh -c "$D/dump_levels $D {} 2>&1 || echo FAILED {}"
