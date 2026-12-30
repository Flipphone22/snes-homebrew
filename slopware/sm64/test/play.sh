#!/bin/bash
# In WSL: play.sh [FRAMES=300] [NAME=game-script] [LEVELS="0 1 2"] [SHOTS="-shots 200"]: plays test/tourN.keys on the emulated console, all
# levels at once, one step a picture, compares every picture with the PC's (test/view.sh first) and says what they cost.
# The ROM: build.sh TAG=-script EXTRA=-DSCRIPT. Leaves /dev/shm/sm64-play-NAME-LEVEL
cd "$(dirname "$0")/.."; FRAMES=300; NAME=game-script; LEVELS="$(seq -s" " 0 44)"; for a in "$@"; do export "${a?}"; done; H=~/sm64sa1; . test/run.sh
one() {
  T=/dev/shm/sm64-play-$NAME-$1; rm -rf "/dev/shm/sm64-play-${NAME:?}-$1"; mkdir -p $T/h
  python3 tools/keys.py test/tour$1.keys $FRAMES $T/keys $1; cp build/$NAME/sm64.sfc $T/r.sfc; dd if=$T/keys of=$T/r.sfc bs=65536 seek=50 conv=notrunc status=none
  SHOTS_=$SHOTS scripted $T/r.sfc $T $FRAMES $((FRAMES * ${RATE:-6} + 200)) play-$NAME-$FRAMES-$1
  python3 tools/playlog.py $T $H/view$1.log $FRAMES > $T/report; rm $T/r.sfc
}
export -f one; export FRAMES NAME H; printf '%s\n' $LEVELS | xargs -P ${JOBS:-14} -I{} bash -c 'one {}'; for l in $LEVELS; do echo "== level $l"; cat /dev/shm/sm64-play-$NAME-$l/report; done
