#!/bin/bash
# The demos to their ends, from copies of the ROMs so that builds and other tests can go on.
cd "$(dirname "$0")/.." || exit 1
RUN=${RUN:-$HOME/mesen-st018/bin/st018run}
work=$(mktemp -d)
cp $RUN $work/run
for d in demo1 demo2 demo3; do cp build/$d-nodraw/stdoom-embedded.sfc $work/$d.sfc; done
for d in demo1 demo2 demo3; do
  ( o=build/shots/full-$d; mkdir -p $o
    timeout ${LIMIT:-550} $work/run $work/$d.sfc -home $work/home-$d -out $o -trace -frames ${FRAMES:-13000} > /dev/null
    echo "== $d exit $?
$(tail -2 $o/log.txt)
$(python3 test/compare.py build/host/$d.trace $o/trace.txt)" ) &
done; wait
rm -rf "$work"
