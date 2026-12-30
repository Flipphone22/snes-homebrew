#!/bin/bash
# In WSL: sound.sh: the songs and effects from the ROM, into ~/sm64sa1/data/sound.*, game/sounds.h; then tools/pack.py. snd/build.sh first
set -e; cd "$(dirname "$0")/../tools/sound"; R="${ROM64:?the cartridge image}"; export OPENBLAS_NUM_THREADS=1
if [ -z "$QUICK" ]; then     # QUICK=1: only what follows the conversion
  bash log.sh; bash effects.sh
  python3 convert.py "$R" effects 0x6F50
  grep -v '^#' jingles.txt | awk '{print $2, $3}' | xargs -P 6 -L1 python3 convert.py "$R" jingle
  grep -v '^#' songs.txt | awk '{print $1}' | while read n; do case $n in 26) k=25000;; 31|32) k=17000;; *) k=28672;; esac; echo $n 0x7800 $k; done | xargs -P 6 -L1 python3 convert.py "$R" song
fi
python3 convert.py "$R" finish ../../snd/driver.bin ~/sm64sa1/data ../../game ../../snes 0x7800
