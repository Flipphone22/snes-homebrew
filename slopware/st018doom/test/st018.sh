#!/bin/bash
# In WSL: st018.sh demos             the three demos against build/host, all at once
#         st018.sh run NAME [args]   st018run on the game, results in build/shots/NAME
#         st018.sh profile FROM TO [NAME] [args]
cd "$(dirname "$0")/.." || exit 1
RUN=${RUN:-$HOME/mesen-st018/bin/st018run}
[ -x "$RUN" ] || { echo "no $RUN: tools/build_mesen.sh"; exit 1; }
go() { # name rom args
  local name=$1 rom=$2; shift 2
  mkdir -p build/shots/$name
  rm -f build/shots/$name/*.png build/shots/$name/*.txt
  timeout ${LIMIT:-100} $RUN $rom -home /tmp/st018-$name -out build/shots/$name "$@" > /dev/null
  local r=$?
  [ $r -le 1 ] || echo "$name: st018run exit $r"
}
case $1 in
demos)
  for d in ${DEMOS:-demo1 demo2 demo3}; do
    ( go $d build/$d-nodraw/stdoom-embedded.sfc -trace -frames ${FRAMES:-20000}
      echo "== $d
$(tail -4 build/shots/$d/log.txt)
$(python3 test/compare.py build/host/$d.trace build/shots/$d/trace.txt)" ) &
  done; wait ;;
run) n=$2; shift 2; go $n build/stdoom-embedded.sfc "$@"; cat build/shots/$n/log.txt ;;
profile) a=$2 b=$3 n=${4:-profile}; shift; shift; shift; shift
  go $n build/stdoom-embedded.sfc -profile $a:$b -watch $(grep -w W_Fetch build/st018.elf.sym | cut -d" " -f1) "$@"
  tail -2 build/shots/$n/log.txt; cat build/shots/$n/profile.txt
  python3 test/symbols.py build/st018.elf.sym build/shots/$n; python3 test/where.py $n ;;
esac
