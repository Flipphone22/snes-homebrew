#!/bin/bash
# In WSL: the reference harness (unmodified decomp, x86-32, strict IEEE) in ~/sm64sa1/host,
# its logs for inputs/*.inp in ~/sm64sa1/ref, the imported looks in ~/sm64sa1/import
set -e
cd "$(dirname "$0")/.."; P=$(pwd); bash test/host_setup.sh
G=$P/ref/sm64-gba; H=~/sm64sa1; mkdir -p $H/host $H/ref $H/gba
[ -f $H/gba/.synced ] || { rsync -a --exclude .git $G/ $H/gba/   # pinned: once
( cd $H/gba; find src demo inputs tools gba -type f \( -name '*.c' -o -name '*.h' -o -name '*.inp' -o -name '*.py' -o -name '*.txt' -o -name '*.s' \) -exec sed -i 's/\r$//' {} +; touch .synced ); }
cd $H/gba
mkdir -p build; [ -s build/mario_anim_data.c ] || (cd sm64 && python3 tools/mario_anims_converter.py > ../build/mario_anim_data.c)
M=$H/m32
CC32="gcc -m32 -msse2 -mfpmath=sse -B$M/usr/lib32 -B$M/usr/lib/gcc/x86_64-linux-gnu/11/32"
CORE="-O2 -w -nostdinc -fno-builtin -fno-strict-aliasing -fno-pie -ffp-contract=off -fno-fast-math -DVERSION_US -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -DF3D_OLD -DTARGET_N64 -DNO_SEGMENTED_MEMORY -Ism64/include -Ism64/include/libc -Ism64/src -Ism64 -Ism64/src/game -Isrc -Ibuild"
SRC="$(for f in mario mario_step mario_actions_moving mario_actions_airborne mario_actions_stationary mario_actions_automatic mario_actions_submerged mario_actions_object mario_actions_cutscene macro_special_objects; do echo sm64/src/game/$f.c; done) sm64/src/engine/surface_collision.c sm64/src/engine/surface_load.c sm64/src/engine/math_util.c src/harness.c src/stubs.c src/anim.c src/levels.c src/bhv_dummies.c build/mario_anim_data.c"
for f in $SRC; do o=$H/host/$(basename $f .c).o; [ $o -nt $f ] || $CC32 $CORE -c $f -o $o & done; wait
I="-I$M/usr/include -I$M/usr/include/x86_64-linux-gnu"
[ $H/host/platform_stdio.o -nt src/platform_stdio.c ] || $CC32 $I -O2 -fno-pie -Isrc -c src/platform_stdio.c -o $H/host/platform_stdio.o
[ $H/host/sqrtf_host.o -nt src/sqrtf_host.c ] || $CC32 -O2 -fno-pie -fno-math-errno -c src/sqrtf_host.c -o $H/host/sqrtf_host.o
[ -z "$(find $H/host -name "*.o" -newer $H/harness 2>/dev/null)" ] && [ -x $H/harness ] || $CC32 -static -no-pie -L$M/usr/lib32 -L$M/usr/lib/gcc/x86_64-linux-gnu/11/32 $H/host/*.o -o $H/harness
for f in inputs/*.inp; do o=$H/ref/$(basename $f .inp).log; [ $o -nt $H/harness ] || $H/harness < $f > $o 2>/dev/null & done; wait
tail -qn1 $H/ref/*.log | sort | uniq | wc -l; head -3 $H/ref/bob_jump_chain.log
