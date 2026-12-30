#!/bin/bash
# In WSL: phys.sh [LINES=n] [ROM=phys]: the 23 input scripts of sm64-gba on the SA-1, against the PC (test/pc.sh first) bit for bit.
# LINES: only that many frames of each (400; 0: all of them, some minutes)
cd "$(dirname "$0")/.."; for a in "$@"; do export "${a?}"; done
export N=${LINES:-400} ROM=${ROM:-phys} H=~/sm64sa1; T=/dev/shm/sm64-phys-$ROM; export T; rm -rf $T; mkdir -p $T
one() {
  i=$(basename $1 .inp); mkdir -p $T/$i/h; if [ $N = 0 ]; then cat $1; else head -$((N + 6)) $1; fi > $T/$i/in; printf '\377' >> $T/$i/in
  cp build/$ROM/sm64.sfc $T/$i/r.sfc; dd if=$T/$i/in of=$T/$i/r.sfc bs=65536 seek=50 conv=notrunc status=none
  timeout 900 $H/st018run $T/$i/r.sfc -home $T/$i/h -out $T/$i -trace -frames $((N == 0 ? 30000 : N * 12 + 200)) > $T/$i/out 2>&1
  grep -aoE "[0-9]+ [0-9a-f]{8} [0-9a-f]{4} [0-9a-f]{4} .*" $T/$i/log.txt > $T/$i/log; n=$(wc -l < $T/$i/log)
  grep -E "^[0-9]+ " $H/fixed/$i.log | head -$n > $T/$i/ref; d=$(cmp $T/$i/log $T/$i/ref 2>&1 | grep -oE "line [0-9]+")
  echo "$i: $n frames, $([ $n -gt 1 ] && [ -z "$d" ] && echo same || echo "DIFFERENT $d")"; rm $T/$i/r.sfc
}
export -f one; ls $H/gba/inputs/*.inp | xargs -P 12 -I{} bash -c 'one {}' | sort
