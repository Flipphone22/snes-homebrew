#!/bin/bash
# fill.sh ROM FRAMES fill...: the same ROM from different contents of BW-RAM; a fill is a byte, rN (random, seed N) or a file
cd "$(dirname "$0")/.."; R=$1; F=$2; D=${R:0:5}; shift 2; i=0
for f; do i=$((i+1)); ( h=~/sadoom/fill/$R-$i; rm -rf $h; mkdir -p $h/Saves $h/out
 python3 - "$f" $h/Saves/sadoom.srm <<'P'
import sys,random,os
f=sys.argv[1]
if os.path.exists(f): d=open(f,'rb').read()
elif f[0]=='r': random.seed(int(f[1:])); d=bytes(random.getrandbits(8) for _ in range(131072))
else: d=bytes([int(f,16)])*131072
open(sys.argv[2],'wb').write(d)
P
 cp $h/Saves/sadoom.srm $h/start.srm
 timeout 200 ~/mesen-st018/bin/st018run build/$R/sadoom.sfc -home $h -out $h/out -trace -frames $F > $h/out.txt 2>&1
 echo "$f: $(python3 test/cmpviews.py $h/out/log.txt build/host/$D.views) $(python3 ../st018doom/test/compare.py ../st018doom/build/host/$D.trace $h/out/trace.txt | tail -1 | cut -c1-60)" ) & done; wait
