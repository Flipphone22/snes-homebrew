#!/bin/bash
# In WSL: sounds.sh [ONLY=door]: test/obj/*.keys without music: are the effects that the game asked for in what the console played? (tools/soundcheck.py)
# The ROM: build.sh TAG=-fx "EXTRA=-DSCRIPT -DNOSONG"; the PC's: TAG=-fx X=-DSOUND_LOG LEVELS=0 bash test/view.sh 20; tools/sound/fx.py for the effects alone
cd "$(dirname "$0")/.."; for a in "$@"; do export "${a?}"; done; export H=~/sm64sa1 OPENBLAS_NUM_THREADS=1
one() {
  k=$1; b=$(basename $k .keys); T=/dev/shm/sm64-snd-$b; rm -rf "/dev/shm/sm64-snd-${b:?}"; mkdir -p $T/h $T/pc
  l=$(sed -n 's/^# level \([0-9]*\) frames \([0-9]*\).*/\1/p' $k); n=$(sed -n 's/^# level \([0-9]*\) frames \([0-9]*\).*/\2/p' $k)
  $H/view-fx/view $k $n $T/pc 5000 5000 $l $T/pc.pic > $T/pc.log 2> $T/pc.txt
  python3 tools/keys.py $k $n $T/keys $l; cp build/game-fx/sm64.sfc $T/r.sfc; dd if=$T/keys of=$T/r.sfc bs=65536 seek=50 conv=notrunc status=none
  timeout 200 $H/st018run $T/r.sfc -home $T/h -out $T -frames $((n * 5 + 300)) -wav $T/a.wav > $T/out 2>&1; rm $T/r.sfc
  echo "== $b: $(python3 tools/soundcheck.py $T/pc.log $T/a.wav $H/sound/out $H/sound/out/effects.json 2>&1 | tail -3)"
}
export -f one; ls test/obj/${ONLY:-*}.keys | xargs -P ${JOBS:-12} -I{} bash -c 'one {}'
