#!/bin/bash
# In WSL: the float routines against the PC's
cd "$(dirname "$0")/.."; bash build.sh TEST=fptest || exit 1
gcc -O1 -msse2 -mfpmath=sse -ffp-contract=off -o /tmp/fphost test/fphost.c -lm
LINES_=0 bash test/run.sh fptest ${1:-500}
grep -aoE "[0-9a-f]{4} [0-9a-f]{8}$" build/run/fptest/log.txt > /tmp/fp1; n=$(wc -l < /tmp/fp1)
/tmp/fphost $((n / 14 + 1)) | head -$n | awk '{printf "%04x %s\n",$1,$2}' > /tmp/fp2
diff /tmp/fp1 /tmp/fp2 > /tmp/fpd; echo "$((n * 256)) operations, $(grep -c '^<' /tmp/fpd) of $n blocks differ"
awk '/^</{print strtonum("0x"$2) % 14}' /tmp/fpd | sort | uniq -c
