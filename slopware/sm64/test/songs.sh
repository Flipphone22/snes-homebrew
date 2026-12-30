#!/bin/bash
# In WSL: songs.sh [SECONDS=40]: each song as the console plays it, in one of its areas, against the original's notes (tools/sound/cmp.py). The ROM: build.sh TAG=-marks EXTRA=-DMARKS
cd "$(dirname "$0")/.."; export S=${1:-40} H=~/sm64sa1 OPENBLAS_NUM_THREADS=1
one() {
  T=/dev/shm/sm64-song-$1; mkdir -p $T/h; l=$(grep -v '^#' tools/levels.txt | awk -v n=$2 '$1==n{print NR-1}'); cp build/${SONGROM:-game-marks}/sm64.sfc $T/r.sfc
  s=0; [ -n "$l" ] || { l=12; s=$(grep -v '^#' tools/sound/songs.txt | awk -v n=$2 '$2==n{print NR}'); }     # no area has it: the test ROM starts the song itself
  printf "\\x$(printf %02x $l)\\x$(printf %02x $s)" | dd of=$T/r.sfc bs=65536 seek=50 conv=notrunc status=none
  timeout 300 $H/st018run $T/r.sfc -home $T/h -out $T -frames $((S * 60 + 200)) -wav $T/a.wav > $T/out 2>&1; rm $T/r.sfc
  python3 - $T <<'P'
import sys, wave, numpy as np
w = wave.open(sys.argv[1] + '/a.wav'); a = np.frombuffer(w.readframes(-1), '<i2').reshape(-1, 2).astype(float); n = int(len(a) * 32000 / w.getframerate())
x = np.arange(n) * w.getframerate() / 32000; i = np.minimum(x.astype(int), len(a) - 2); f = (x - i)[:, None]; b = a[i] * (1 - f) + a[i + 1] * f; s = np.flatnonzero(np.abs(b).max(1) > 60)[0]
o = wave.open(sys.argv[1] + '/b.wav', 'w'); o.setnchannels(2); o.setsampwidth(2); o.setframerate(32000); o.writeframes(b[s:].astype('<i2').tobytes()); print('first sound after %.1f s' % (s / 32000), end='; ')
P
  python3 tools/sound/cmp.py $1 $S $T/b.wav | head -2
}
export -f one; grep -v '^#' tools/sound/songs.txt | awk '{print $1, $2}' | xargs -P ${JOBS:-11} -L1 bash -c 'echo "== $1: $(one $0 $1)"'
