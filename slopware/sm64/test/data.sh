#!/bin/bash
# In WSL: the cartridge's data in ~/sm64sa1/data, from the decomp and the import
set -e
cd "$(dirname "$0")/.."; P=$(pwd); H=~/sm64sa1; D=$H/data; mkdir -p $D; cd $H/gba; M=$H/m32
CC32="gcc -m32 -msse2 -mfpmath=sse -B$M/usr/lib32 -B$M/usr/lib/gcc/x86_64-linux-gnu/11/32"; LL="-static -no-pie -L$M/usr/lib32 -L$M/usr/lib/gcc/x86_64-linux-gnu/11/32"
DEF="-DVERSION_US -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -DF3D_OLD -DTARGET_N64 -DNO_SEGMENTED_MEMORY -Ism64/include -Ism64/src -Ism64 -Ism64/src/game -Isrc -Ibuild"
I="-I$M/usr/include -I$M/usr/include/x86_64-linux-gnu"
[ -s $H/worldall/world_data.c ] || bash $P/test/import.sh   # the levels' polygons and textures, some 5 minutes
bash $P/test/collision.sh; cp $H/newall/levels.c $P/game/levels.c
[ -s $D/anims.full.bin ] || { $CC32 $I $DEF -w -fno-pie $LL $P/tools/dump_anims.c -o $D/dump_anims; $D/dump_anims > $D/anims.full.bin; }
python3 $P/tools/trim_anims.py $D/anims.full.bin $D/anims.bin
ls -l $D/*.bin | awk '{print $5,$9}'
bash $P/test/world.sh             # what is seen from where, some minutes
python3 $P/tools/tables.py $D
python3 $P/tools/mario.py $H/gba $H/import/import_data.c $D $P/game/mariomodel.h 100 640 $P/build/mario.ppm
[ -s $D/sound.driver ] || bash $P/test/sound.sh
python3 $P/tools/pack.py $D $P/game/rommap.h $D/list.txt $P/sa1/data.ld $D/rom.bin
