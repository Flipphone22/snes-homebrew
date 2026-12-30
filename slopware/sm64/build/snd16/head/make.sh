H=~/sm64sa1/head; cd ~/sm64sa1/gba/sm64; mkdir -p $H/PR $H/pics
sed 's/(unsigned int)/(uintptr_t)/g; s/(unsigned)/(uintptr_t)/g; s/unsigned int w0;/uintptr_t w0;/; s/unsigned int w1;/uintptr_t w1;/' include/PR/gbi.h > $H/PR/gbi.h
sed "/typedef.*\\(size_t\\|ssize_t\\|uintptr_t\\|ptrdiff_t\\|intptr_t\\);/d" include/PR/ultratypes.h > $H/PR/ultratypes.h
F="-c -w -O1 -g -include stdint.h -include stddef.h -include sys/types.h -fno-pie -fno-stack-protector -fno-strict-aliasing -fwrapv -DVERSION_US -DNO_SEGMENTED_MEMORY -DF3DEX_GBI_2 -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -I$H -idirafter include -Isrc -I."
rm -f $H/*.o $H/*.x; for f in src/goddard/*.c src/goddard/dynlists/*.c; do gcc $F $f -o $H/$(basename $f .c).o 2>&1 | grep -i "error" | head -4 | cut -c1-200; done
gcc $F /path/to/sm64/build/snd16/head/run.c -o $H/run.o 2>&1 | grep error
gcc -c -w -O1 -fno-pie /path/to/sm64/build/snd16/head/os.c -o $H/os.o; cd $H; gcc -no-pie *.o -o run -lm 2>&1 | grep "undefined" | sed 's/.*undefined/undefined/' | sort | uniq -c
