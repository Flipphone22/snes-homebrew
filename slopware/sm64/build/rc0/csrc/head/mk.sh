P=/path/to/sm64/build/p14/head; python3 $P/ed.py; H=~/sm64sa1/head; cd ~/sm64sa1/gba/sm64
F="-c -w -O1 -g -include stdint.h -include stddef.h -include sys/types.h -fno-pie -fno-stack-protector -fno-strict-aliasing -fwrapv -DVERSION_US -DNO_SEGMENTED_MEMORY -DF3DEX_GBI_2 -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -I$H -idirafter include -Isrc -I. -Isrc/goddard"
gcc $F $P/run2.c -o $H/run2.x 2>&1 | grep error; cd $H; gcc -no-pie $(ls *.o | grep -v '^run.o') run2.x -o run2 -lm 2>&1 | grep undefined | head; mkdir -p pg
./run2 720 pg 2 /dev/null dg.bin -1 log.txt | tail -14
