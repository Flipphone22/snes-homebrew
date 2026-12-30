#!/bin/bash
# In WSL: fps.sh [NAME=game-marks] [FRAMES=1100] [OFF=1: without textures]: the game as it is, played with the pad (test/tourN.keys), 14 levels at once: pictures a second.
# The ROM: build.sh TAG=-marks EXTRA=-DMARKS. Leaves /dev/shm/sm64-fpsOFF-LEVEL with screenshots
cd "$(dirname "$0")/.."; NAME=game-marks; FRAMES=1100; OFF=0; for a in "$@"; do export "${a?}"; done
one() {
  T=/dev/shm/sm64-fps$OFF-$1; rm -rf "/dev/shm/sm64-fps$OFF-${1:?}"; mkdir -p $T/h
  K=$(python3 - $1 test/tour$1.keys $OFF <<'P'
import sys
names = dict(zip('RLXA><v^S.YB', 'r l x a right left down up start select y b'.split()))
import os
base = 240 + int(os.environ.get("SHIFT", 0))
out = (['%d:select:4' % (base - 4)] if sys.argv[3] == '1' else [])
for l in open(sys.argv[2]):
    f = l.split()
    if len(f) >= 3 and f[0].isdigit():
        for c in f[2]: out.append('%d:%s:%d' % (base + 2 * int(f[0]), names[c], 2 * (int(f[1]) - int(f[0]) + 1)))
print(','.join(out))
P
)
  cp build/$NAME/sm64.sfc $T/r.sfc; printf "\\x$(printf %02x $1)\\x00" | dd of=$T/r.sfc bs=65536 seek=50 conv=notrunc status=none
  timeout ${LIMIT:-160} ~/sm64sa1/st018run $T/r.sfc -home $T/h -out $T -trace -frames $FRAMES -keys $K -shots ${SHOTS:-300,420,560,760,900,1080} $MORE > $T/out 2>&1; rm $T/r.sfc
  python3 - $T $1 $FRAMES 250 <<'P'
import sys
v = [int(l.split()[2]) for l in open(sys.argv[1] + '/times.txt') if l[0] == 'V']
v = [f for f in v if int(sys.argv[4]) <= f < int(sys.argv[3])]
w = [b - a for a, b in zip(v, v[1:])]
stuck = int(sys.argv[3]) - v[-1] > 60
s = [sum(1 for f in v if a <= f < a + 60) for a in range(int(sys.argv[4]), int(sys.argv[3]) - 60, 60)]
print('level %s: %.1f pictures a second; by second %s; vblanks a picture: %s' % (sys.argv[2], len(w) * 60 / (v[-1] - v[0]), s, {k: w.count(k) for k in sorted(set(w))}) + (' STUCK from frame %d on' % v[-1] if stuck else ''))
P
}
export -f one; export NAME FRAMES OFF SHIFT; printf '%s\n' ${LEVELS:-$(seq 0 44)} | xargs -P ${JOBS:-14} -I{} bash -c 'one {}' | sort -k2n
