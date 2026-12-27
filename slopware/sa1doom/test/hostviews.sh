#!/bin/bash
# In WSL: the checksum of every view of the three demos from the engine's own C, to build/host/demoN.views
cd "$(dirname "$0")/.." || exit 1
W=$(mktemp -d); E=../ext/femto-doom; cp -r $E/src $W/src; cp engine/r_view.c engine/r_view.h engine/doomdef.h $W/src/; python3 build/lowref.py $W/src/r_draw.c || exit 1; O=build/host; mkdir -p $O ~/sadoom/host54
opts="-DW_FETCH -DSCREEN_WIDTH=240 -DSCREEN_HEIGHT=160 -DVIEW_WINDOW_WIDTH=54 -DVIEW_WINDOW_HEIGHT=144 -DMAP_WIDTH=108
 -DNUKAGE_COLOR=104 -DMAX_DRAWSEGS=64 -DMAX_OPENINGS=2048 -DMAX_INTERCEPTS=128 -DST_PARTIAL_REFRESH"
C="gcc -std=gnu11 -fno-short-enums -fwrapv -O2 -w $opts -I$W/src -I$E/examples/host"
for f in $W/src/*.c test/hostviews.c; do $C -c $f -o $W/$(basename $f .c).o & done
$C -DI_FinishUpdate=headless_finish -c $E/tests/headless/headless.c -o $W/headless.o & wait
gcc $W/*.o -o ~/sadoom/host54/views; rm -r "$W"
for n in 1 2 3; do ~/sadoom/host54/views ../build/femto.wad ../st018doom/build/host/demo$n.lmp 2> $O/demo$n.views > /dev/null & done; wait
wc -l $O/*.views
