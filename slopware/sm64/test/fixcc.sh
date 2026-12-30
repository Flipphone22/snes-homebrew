FIXCC_P=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
# For the PC scripts here: fixcc OUT.o FILE.c FLAGS...: compiled for the PC (32 bits) with floats as 16.16 fixed point
fixcc() {
  local o=$1 f=$2; shift 2
  /usr/bin/clang --target=i386-linux-gnu -msse2 "$@" -Xclang -disable-llvm-passes -S -emit-llvm $f -o $o.ll &&
  python3 $FIXCC_P/tools/fixfloat.py $o.ll $o.fix.ll > $o.txt && /usr/bin/clang --target=i386-linux-gnu -O2 -fno-pie -w -c $o.fix.ll -o $o
}
CORE="-O2 -w -nostdinc -fno-builtin -fno-strict-aliasing -fno-pie -ffp-contract=off -DON_PC -DPOOL_BYTES=16 -DVERSION_US -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -DF3D_OLD -DTARGET_N64 -DNO_SEGMENTED_MEMORY -DANIM_ZERO_COPY -DGAME_SURFACES -Ism64/include -Ism64/include/libc -Ism64/src -Ism64 -Ism64/src/game -Ism64/src/engine -I$FIXCC_P/game -Isrc -Ibuild $XTRA"
M=~/sm64sa1/m32; CC32="gcc -m32 -msse2 -mfpmath=sse -B$M/usr/lib32 -B$M/usr/lib/gcc/x86_64-linux-gnu/11/32"; LL="-static -no-pie -L$M/usr/lib32 -L$M/usr/lib/gcc/x86_64-linux-gnu/11/32"
IPC="-I$M/usr/include -I$M/usr/include/x86_64-linux-gnu -I$FIXCC_P/test/pc -DON_PC -O2 -w -fno-pie"
MARIO="sm64/src/game/mario.c sm64/src/game/mario_step.c $(cd ~/sm64sa1/gba; ls sm64/src/game/mario_actions_*.c) sm64/src/engine/math_util.c src/stubs.c src/anim.c src/bhv_dummies.c"
