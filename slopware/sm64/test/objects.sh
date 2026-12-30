#!/bin/bash
# In WSL: objects.sh [NAME=game-script] [ONLY=door]: test/obj/*.keys, scripts that open a door, warp, collect, ride, fight, get hurt, on the PC
# and on the emulated console: every picture and what the objects do must be the same, and tools/objcheck.py looks if it happened.
# test/view.sh first (it compiles the PC's), and build.sh TAG=-script EXTRA=-DSCRIPT
cd "$(dirname "$0")/.."; NAME=game-script; for a in "$@"; do export "${a?}"; done; export NAME H=~/sm64sa1; . test/run.sh
one() {
  k=$1; b=$(basename $k .keys); T=/dev/shm/sm64-obj-$b; rm -rf "/dev/shm/sm64-obj-${b:?}"; mkdir -p $T/h $T/pc
  l=$(sed -n 's/^# level \([0-9]*\) frames \([0-9]*\).*/\1/p' $k); n=$(sed -n 's/^# level \([0-9]*\) frames \([0-9]*\).*/\2/p' $k); s=$(sed -n 's/^# shots //p' $k)
  FOES=1 $H/${VIEW:-view}/view $k $n $T/pc ${FIRST:-20} ${STEP:-40} $l $T/pc.pic > $T/pc.log 2> $T/pc.txt
  if [ -z "$PCONLY" ]; then
    python3 tools/keys.py $k $n $T/keys $l; cp build/$NAME/sm64.sfc $T/r.sfc; dd if=$T/keys of=$T/r.sfc bs=65536 seek=50 conv=notrunc status=none
    SHOTS_="${SHOTS:+-shots $SHOTS}" scripted $T/r.sfc $T $n $((n * 6 + 300)) obj-$b; rm $T/r.sfc
    python3 tools/playlog.py $T $T/pc.log $n > $T/report
  fi
  echo "== $b: $(python3 tools/objcheck.py $k $T/pc.log) $([ -z "$PCONLY" ] && tail -1 $T/report)"
}
export -f one; ls test/obj/${ONLY:-*}.keys | xargs -P ${JOBS:-10} -I{} bash -c 'one {}'
