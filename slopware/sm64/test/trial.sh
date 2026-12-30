#!/bin/bash
# In WSL: does the decomp's core compile for the SA-1, and how large is each file?
T=~/v329-sa1; S=~/mos-v329/sdk-prefix; O=~/sm64sa1/trial; mkdir -p $O; cd ~/sm64sa1/gba
mapfile -t be < <(python3 -c 'import json;print("\n".join(json.load(open("/path/to/snes-homebrew/SaDoom/sa1/backend-options.json"))))')
M=(); for o in "${be[@]}"; do M+=(-mllvm "$o"); done
C=($T/clang --config=$S/bin/mos-native65816-snes.cfg -Os -std=gnu11 -Xclang -target-abi -Xclang int32 -fno-short-enums -ffunction-sections -fdata-sections -fno-builtin -fno-vectorize -fno-slp-vectorize -fno-strict-aliasing -ffp-contract=off -w -nostdinc -DVERSION_US -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -DF3D_OLD -DTARGET_N64 -DNO_SEGMENTED_MEMORY -DANIM_ZERO_COPY -Ism64/include -Ism64/include/libc -Ism64/src -Ism64 -Ism64/src/game -Ism64/src/engine -Isrc -Isrc/opt -Ibuild)
for f in sm64/src/game/mario{,_step,_actions_moving,_actions_airborne,_actions_stationary,_actions_automatic,_actions_submerged,_actions_object,_actions_cutscene}.c src/opt/surface_collision.c sm64/src/engine/math_util.c src/stubs.c src/anim.c; do
 ( b=$(basename $f .c); timeout 100 "${C[@]}" "${M[@]}" -c $f -o $O/$b.o 2> $O/$b.err; echo "$b exit $? $(stat -c %s $O/$b.o 2>/dev/null) $(grep -m2 error $O/$b.err)" ) & done; wait
$T/llvm-nm -u $O/*.o | grep -E " U _?_" | sort | uniq -c | sort -rn | head -40
