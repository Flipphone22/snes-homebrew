#!/bin/bash
# In WSL: prof.sh SCRIPT [FRAMES] [ROM]: what the physics of one script costs, by function (after build.sh TEST=phys)
cd "$(dirname "$0")/.."; i=$1; n=${2:-300}; ROM=${3:-phys}; T=/dev/shm/sm64-prof-$i; rm -rf $T; mkdir -p $T/h
(head -$n ~/sm64sa1/gba/inputs/$i.inp; printf '\377') > $T/in; cp build/$ROM/sm64.sfc $T/r.sfc; dd if=$T/in of=$T/r.sfc bs=65536 seek=50 conv=notrunc status=none
~/sm64sa1/st018run $T/r.sfc -home $T/h -out $T -frames 6000 -profile ${RANGE:-50:250} > $T/out 2>&1; rm $T/r.sfc
python3 tools/profile.py $T/cycles.txt /dev/shm/sm64w/$ROM/nm.txt | head -${TOP:-45}
