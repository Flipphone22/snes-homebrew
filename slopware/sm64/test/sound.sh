#!/bin/bash
# In WSL: sound.sh: the songs and effects from the ROM, into ~/sm64sa1/data/sound.*, game/sounds.h; then tools/pack.py. snd/build.sh first (Git Bash)
set -e; cd "$(dirname "$0")/../tools/sound"; R="/path/to/baserom.us.z64"; export OPENBLAS_NUM_THREADS=1
if [ -z "$QUICK" ]; then     # QUICK=1: only what follows the conversion
  bash log.sh; bash effects.sh
  python3 convert.py "$R" effects 0x6F90
  grep -v '^#' jingles.txt | awk '{print $2, $3}' | xargs -P 6 -L1 python3 convert.py "$R" jingle
  grep -v '^#' songs.txt | awk '{print $1}' | xargs -P 6 -I{} python3 convert.py "$R" song {} 0x7800 28672
fi
python3 convert.py "$R" finish ../../snd/driver.bin ~/sm64sa1/data ../../game ../../snes 0x7800
