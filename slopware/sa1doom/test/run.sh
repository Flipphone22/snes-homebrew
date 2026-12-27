#!/bin/bash
# In WSL: run.sh name [frames] [runner options]: runs build/name/sadoom.sfc without a window
cd "$(dirname "$0")/.." || exit 1
n=$1; f=${2:-1200}; shift 2; O=${OUT:-build/run/$n}; mkdir -p "$O"
rm -f "$O"/0*.png
timeout ${LIMIT:-110} ~/mesen-st018/bin/st018run build/$n/sadoom.sfc -home /tmp/home-$n -out "$O" -trace -frames $f "$@" > "$O/out.txt" 2>&1; echo "$n: exit $?"
tail -${LINES_:-6} "$O/log.txt"
case $n in v108-demo*) python3 ../st018doom/test/compare.py ../st018doom/build/host/${n:5:5}.trace "$O/trace.txt";; esac
