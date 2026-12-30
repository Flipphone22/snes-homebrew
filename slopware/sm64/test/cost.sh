#!/bin/bash
# In WSL: cost.sh [LEVELS=..] [JOBS=10]: what the objects cost in each area, SA-1 cycles a picture, logic and drawing, played as test/fps.sh does.
# The ROM: build.sh TAG=-cost "EXTRA=-DMARKS -DOBJCOST"
cd "$(dirname "$0")/.."; for a in "$@"; do export "${a?}"; done
OFF=c NAME=game-cost bash test/fps.sh OFF=c NAME=game-cost SHOTS=9999 > /dev/null 2>&1
for l in ${LEVELS:-$(seq 0 44)}; do echo "level $l: $(python3 tools/objcost.py /dev/shm/sm64-fpsc-$l/times.txt)"; done
