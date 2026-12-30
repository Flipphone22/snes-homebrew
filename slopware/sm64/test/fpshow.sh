#!/bin/bash
# In WSL: fpshow.sh block: the operations of one block that differ from the PC's: a, b, ours, the PC's
cd "$(dirname "$0")/.."; b=$1; bash build.sh TEST=fptest TAG=-$b EXTRA=-DSHOW=$b >/dev/null || exit 1
gcc -O1 -msse2 -mfpmath=sse -ffp-contract=off -o /tmp/fphost-$b test/fphost.c -lm
LINES_=0 bash test/run.sh fptest-$b $((30 + b * 8)); grep -aoE "[0-9a-f]{8} [0-9a-f]{8} [0-9a-f]{8}$" build/run/fptest-$b/log.txt > /tmp/s1-$b
/tmp/fphost-$b $((b / 14 + 1)) $b > /tmp/s2-$b; echo "block $b: $(wc -l < /tmp/s1-$b) shown"; paste -d' ' /tmp/s1-$b /tmp/s2-$b | awk '$1!=$4||$2!=$5||$3!=$6' | head -${2:-6}
