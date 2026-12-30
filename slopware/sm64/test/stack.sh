#!/bin/bash
# In WSL: stack.sh: how much of the two stacks a played tour of each level leaves untouched.
# The ROM: build.sh TAG=-stack "EXTRA=-DMARKS -DSTACKS" (or -Wa,... for *.S: see build.sh)
# The first number (from $0500 + a pattern) misses frames with holes in them: a deep call leaves the pattern in its unused places. So the emulator itself
# also says how low the SA-1's stack pointer got (build/p14/spemu.sh makes that copy of it): it must stay above $0720, sa1/texture.h's code
cd "$(dirname "$0")/.."; [ -x ~/sm64sa1/st018sp ] && LEVELS= bash build/p14/splow.sh build/game-tour/sm64.sfc | cut -c1-80 | head -5 && ! grep -aoh 'SP lowest [0-9A-F]*' /dev/shm/sm64-fps3-*/out | awk '$3 < "740" {bad=1; print "TOO DEEP", $0} END {exit !bad}'
bash test/fps.sh NAME=game-stack FRAMES=1100 OFF=2 > /dev/null
python3 - <<'P'
def free(d, a, b):
    i = a
    while i < b and d[i:i+2] == b'\x5a\xa5': i += 2
    return i - a
for l in range(45):
    t = '/dev/shm/sm64-fps2-%d/' % l
    i, w = open(t + 'iram.bin', 'rb').read(), open(t + 'bwram.bin', 'rb').read()
    print('level %d: I-RAM stack %d of 80 bytes used (below are the columns of texture.h), software stack %d of 2048 used' % (l, 80 - free(i, 0x7b0, 0x7f0), 2048 - free(w, 0x7800, 0x8000)))
P
