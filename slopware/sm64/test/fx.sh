#!/bin/bash
# In WSL: the fixed point routines against the PC's: 65536 operations of all sizes
cd "$(dirname "$0")/.."; both() { FLOAT=1 bash build.sh TEST=fxtest TAG=$1 "EXTRA=$2" > /tmp/fxb$1 || { cat /tmp/fxb$1; exit 1; }; gcc -O1 -w -DON_PC $2 test/fxtest.c test/fixed_pc.c -o /tmp/fxpc$1
  LINES_=0 OUT=fx$1 bash test/run.sh fxtest$1 2000 > /dev/null; grep -aoE "[bs][0-9a-f]+ [0-9a-f ]+$" build/run/fx$1/log.txt > /tmp/fxs$1; /tmp/fxpc$1 > /tmp/fxp$1; }
both "" ""; echo "$(wc -l < /tmp/fxs) of 512 blocks; different: mul $(diff /tmp/fxs /tmp/fxp | awk '/^</{n=strtonum("0x" substr($2,2))%3; print n}' | grep -c 0), div $(diff /tmp/fxs /tmp/fxp | awk '/^</{print strtonum("0x" substr($2,2))%3}' | grep -c 1), sqrt $(diff /tmp/fxs /tmp/fxp | awk '/^</{print strtonum("0x" substr($2,2))%3}' | grep -c 2)"
bad=$(diff /tmp/fxs /tmp/fxp | awk '/^</{n=strtonum("0x" substr($2,2)); if(!(n%3 in s)){s[n%3]; printf "%s%d", c, n; c=","}}')
[ -z "$bad" ] || { case $bad in *,*) ;; *) bad=$bad,$bad;; esac; both -show "-DSHOW=$bad"; diff /tmp/fxs-show /tmp/fxp-show | grep -A3 -B3 "s[0-2]" | head -24; }
