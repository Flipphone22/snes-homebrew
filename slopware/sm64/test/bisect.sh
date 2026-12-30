#!/bin/bash
# In WSL: bisect.sh FILE.c [INPUT]: recompiles one file of the built test "phys" without each backend option in
# turn (and without all of them, and at other levels) and says which results are the PC's. Needs build.sh TEST=phys NOLTO=1
cd "$(dirname "$0")/.."; P=$(pwd); f=$1; inp=${2:-bob_run_turn}; H=~/sm64sa1; W=/dev/shm/sm64w/phys; B=/dev/shm/sm64-bisect; rm -rf $B; mkdir -p $B
mapfile -t be < <(python3 -c 'import json;print("\n".join(json.load(open("sa1/backend-options.json"))))')
(head -${N:-60} $H/gba/inputs/$inp.inp; printf '\377') > $B/in
grep -E "^cc: " $W/cmd.txt | cut -c5- > $B/cc; grep -E "^ld: " $W/cmd.txt | cut -c5- > $B/ld
try() { # number: 0..n-1 without that one, "none", "all", "O1", "O2"
  n=$1; d=$B/$n; mkdir -p $d/h; cp -r $W/src $d/src; cd $d/src; o=(); L=
  for i in "${!be[@]}"; do case $n in none) [ $i = 0 ] && o+=(-mllvm "${be[$i]}");; "$i") ;; *) o+=(-mllvm "${be[$i]}");; esac; done
  case $n in O*) L=-$n;; esac
  eval "$(cat $B/cc) $L" '"${o[@]}"' -I. -c $f -o ${f%.c}.o 2> $d/err || { echo "$n: does not compile"; return; }
  eval "$(cat $B/ld)" *.o -lcrt0 -lcrt-snes-softmath -lcrt -o $d/e.elf > $d/err 2>&1 || { echo "$n: does not link $(tail -1 $d/err)"; return; }
  cd $P; python3 tools/mkrom.py build/phys/snes.bin $d/e.elf $d/r.sfc $(cat $H/data/list.txt) F20000:$B/in > /dev/null
  timeout 60 $H/st018run $d/r.sfc -home $d/h -out $d -frames 500 > $d/out 2>&1
  grep -aoE "[0-9]+ [0-9a-f]{8} [0-9a-f]{4} [0-9a-f]{4} .*" $d/log.txt > $d/log; l=$(wc -l < $d/log); grep -E "^[0-9]+ " $H/ref/$inp.log | head -$l > $d/ref
  r=$(cmp $d/log $d/ref 2>&1 | grep -oE "line [0-9]+"); echo "$n: ${r:-SAME} of $l ${be[$n]}"; rm -rf $d/src $d/r.sfc
}
for n in none all O1 O2 $(seq 1 $((${#be[@]} - 1))); do while [ $(jobs -rp | wc -l) -ge 10 ]; do wait -n; done; try $n & done; wait
