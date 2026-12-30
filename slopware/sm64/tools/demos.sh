#!/bin/bash
# In WSL: demos.sh: the title's demos, DATA/demo*.bin. test/view.sh first
cd "$(dirname "$0")/.."; P=$(pwd); export DATA=${DATA:-data-23}; . test/fixcc.sh; H=~/sm64sa1; D=$H/demo; mkdir -p $D; cd $H/gba
F="-O2 -w -nostdinc -fno-builtin -fno-strict-aliasing -fno-pie -fno-stack-protector -ffp-contract=off -DVERSION_US -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -DF3D_OLD -DTARGET_N64 -DNO_SEGMENTED_MEMORY -Ism64/include -Ism64/include/libc -Ism64/src -Ism64 -Ism64/src/game -Isrc -Ibuild"
$CC32 $F -c sm64/src/game/camera.c -o $D/camera.o && $CC32 $F -c $P/tools/demo/camlib.c -o $D/camlib.o || exit 1
# their own copies of all they need, with other names; what nobody has does nothing
O="$D/camlib.o $D/camera.o $(ls $H/host/*.o | grep -v "/harness.o\|/levels.o\|platform_stdio")"
ld -m elf_i386 -r -z muldefs $O -o $D/all.o && objcopy --prefix-symbols=cam_ $D/all.o || exit 1
nm -u $D/all.o | awk '{print $2}' | sort -u > $D/none; echo "nobody has: $(tr '\n' ' ' < $D/none)"
{ echo '.section .none,"awx",@progbits'; while read s; do echo ".globl $s"; echo "$s:"; done < $D/none; echo 'xorl %eax,%eax; ret; .zero 64'; echo '.section .note.GNU-stack,"",@progbits'; } > $D/none.s; $CC32 -c $D/none.s -o $D/none.o
fixcc $D/side.o $P/tools/demo/side.c $CORE && $CC32 $IPC -c $P/tools/demo/record.c -o $D/record.o || exit 1
$CC32 $LL $D/record.o $D/side.o $D/all.o $D/none.o $(ls $H/${VIEW:-view-menu}/*.o | grep -v "/pc_view.o") -lm -o $D/record || exit 1
# the same with nothing but the original's code: ref.c
$CC32 -I$P/tools/demo $F -c $P/tools/demo/ref.c -o $D/ref.o && $CC32 $IPC -c $P/tools/demo/refmain.c -o $D/refmain.o || exit 1
sed 's/^\.globl cam_/.globl /; s/^cam_//' $D/none.s > $D/none2.s; $CC32 -c $D/none2.s -o $D/none2.o
$CC32 $LL -Wl,-z,muldefs $D/ref.o $D/refmain.o $D/camera.o $(ls $H/host/*.o | grep -v "/harness.o\|/levels.o") $D/none2.o -lm -o $D/ref || exit 1
cd $P; R="${ROM64:?the cartridge image}"; python3 tools/demos.py raw "$R" $D $H/$DATA
for k in 0 1 2 3 4 5 6; do { $D/ref $k $D/$k.raw $D/$k.ref; $D/record $k $D/$k.raw $D/$k.yaw $([ $k = 0 ] || echo $D/$k.ref 8) > $D/$k.txt 2> $D/$k.err; } & done; wait
for k in 0 1 2 3 4 5 6; do echo "$k: $(tail -1 $D/$k.txt); $(tail -2 $D/$k.txt | head -1 | cut -c1-40); the original's: $(tail -1 $D/$k.ref | cut -d' ' -f2-4)"; done
python3 tools/demos.py pack "$R" $D $H/$DATA
