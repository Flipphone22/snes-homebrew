#!/bin/bash
# In WSL: fuzz.sh [FRAMES=300]: the recorded paths, but every picture from a view made up by chance: the console's against the PC's, all areas. Then leave test/view.sh to make its files again.
cd "$(dirname "$0")/.."; F=${1:-300}
bash build.sh TAG=-fuzz "EXTRA=-DSCRIPT -DFUZZ" > /tmp/fuzz-build.txt 2>&1 || { tail -5 /tmp/fuzz-build.txt; exit 1; }
XTRA=-DFUZZ TAG=-fuzz bash test/view.sh $F 100000 400 2>&1 | grep -i " error"
sed 's#/view$1.log#/view-fuzz$1.log#' test/play.sh > test/play-fuzz.sh; bash test/play-fuzz.sh NAME=game-fuzz FRAMES=$F RATE=12 LIMIT=500 > build/fuzz.txt; rm test/play-fuzz.sh
echo "same: $(grep -c 'pictures the same' build/fuzz.txt) of 45, pictures: $(grep -o 'all [0-9]* pictures the same' build/fuzz.txt | awk '{s+=$2} END {print s}')"; grep -A2 -B4 "DIFF" build/fuzz.txt | head -20
