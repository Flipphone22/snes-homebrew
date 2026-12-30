#!/bin/bash
# In WSL: make.sh: the original's own code for the title's face (src/goddard), run on the PC: how the face moves, for tools/head.py and head2.py. Into ~/sm64sa1/head
P=$(cd "$(dirname "$0")" && pwd); H=~/sm64sa1/head; mkdir -p $H/PR; cd ~/sm64sa1/gba/sm64 || exit 1
sed 's/(unsigned int)/(uintptr_t)/g; s/(unsigned)/(uintptr_t)/g; s/unsigned int w0;/uintptr_t w0;/; s/unsigned int w1;/uintptr_t w1;/' include/PR/gbi.h > $H/PR/gbi.h
sed "/typedef.*\\(size_t\\|ssize_t\\|uintptr_t\\|ptrdiff_t\\|intptr_t\\);/d" include/PR/ultratypes.h > $H/PR/ultratypes.h
# its pictures are not looked at: only where the corners go
mkdir -p $H/textures/intro_raw; grep -rhoE "textures/intro_raw/[A-Za-z0-9_.]+\.inc\.c" src/goddard | sort -u | while read t; do echo "0" > $H/$t; done
F="-c -w -O1 -g -include stdint.h -include stddef.h -include sys/types.h -fno-pie -fno-stack-protector -fno-strict-aliasing -fwrapv -DVERSION_US -DNO_SEGMENTED_MEMORY -DF3DEX_GBI_2 -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -I$H -idirafter include -Isrc -I. -Isrc/goddard"
rm -f $H/*.o; for f in src/goddard/*.c src/goddard/dynlists/*.c $P/run2.c; do gcc $F $f -o $H/$(basename $f .c).o || exit 1; done
gcc -c -w -O1 -fno-pie $P/os.c -o $H/os.o && cd $H && gcc -no-pie *.o -o run2 -lm || exit 1
r() { mkdir -p pg$1; ./run2 $2 pg$1 $3 /dev/null "${@:4}" > /dev/null; rm -rf pg$1; }
{ for j in 0 1 2 3 4 5 6 7 8; do echo "$j 720 2 dg$j.bin $j"; done; echo "a 170 3 dgo.bin -1 loggo.txt"; echo "b 720 2 dg.bin -1"; echo "e 720 2 dge.bin -2"; echo "f 1000 2 dump.bin -3 log.txt"; echo "g 170 3 dump3.bin"; } | { export -f r; xargs -P ${JOBS:-4} -L1 bash -c 'r "$@"' r; }
ls -l dump.bin dump3.bin dgo.bin loggo.txt > /dev/null
