#!/bin/bash
# In WSL: passes.sh FILE.c [INPUT]: which optimization pass breaks it (after build.sh TEST=phys NOLTO=1): 10 limits at a time
cd "$(dirname "$0")/.."; P=$(pwd); f=$1; inp=${2:-bob_run_turn}; H=~/sm64sa1; W=/dev/shm/sm64w/phys; B=/dev/shm/sm64-passes; rm -rf $B; mkdir -p $B
mapfile -t be < <(python3 -c 'import json;print("\n".join(json.load(open("sa1/backend-options.json"))))')
o=(); for b in "${be[@]}"; do o+=(-mllvm "$b"); done
(head -${N:-60} $H/gba/inputs/$inp.inp; printf '\377') > $B/in
grep -E "^cc: " $W/cmd.txt | cut -c5- > $B/cc; grep -E "^ld: " $W/cmd.txt | cut -c5- > $B/ld
try() {
  n=$1; d=$B/$n; mkdir -p $d/h; cp -r $W/src $d/src; cd $d/src
  eval "$(cat $B/cc)" '"${o[@]}"' -mllvm -opt-bisect-limit=$n -I. -c $f -o ${f%.c}.o 2> $d/err || { echo bad > $d/r; return; }
  eval "$(cat $B/ld)" *.o -lcrt0 -lcrt-snes-softmath -lcrt -o $d/e.elf > $d/lerr 2>&1 || { echo bad > $d/r; return; }
  cd $P; python3 tools/mkrom.py build/phys/snes.bin $d/e.elf $d/r.sfc $(cat $H/data/list.txt) F20000:$B/in > /dev/null
  timeout 60 $H/st018run $d/r.sfc -home $d/h -out $d -frames 500 > $d/out 2>&1
  grep -aoE "[0-9]+ [0-9a-f]{8} [0-9a-f]{4} [0-9a-f]{4} .*" $d/log.txt > $d/log; l=$(wc -l < $d/log); grep -E "^[0-9]+ " $H/ref/$inp.log | head -$l > $d/ref
  [ $l -gt 20 ] && cmp -s $d/log $d/ref && echo good > $d/r || echo bad > $d/r; rm -rf $d/src $d/r.sfc
}
cp -r $W/src $B/s; (cd $B/s; eval "$(cat $B/cc)" '"${o[@]}"' -mllvm -opt-bisect-limit=-1 -I. -c $f -o x.o 2> $B/all); lo=0; hi=$(grep -c BISECT $B/all); echo "$hi passes"
while [ $((hi - lo)) -gt 1 ]; do
  s=$(( (hi - lo + 10) / 11 )); l=(); for ((i = lo + s; i < hi; i += s)); do l+=($i); try $i & done; wait
  for i in "${l[@]}"; do [ "$(cat $B/$i/r)" = good ] && lo=$i || { hi=$i; break; }; done; echo "good $lo, bad $hi"
done
grep -E "\($hi\)" $B/all
