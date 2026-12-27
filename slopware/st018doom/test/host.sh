#!/bin/bash
# In WSL: the reference. Plays the three demos in the engine's own headless build with the ST018's
# options and leaves their traces in build/host.
set -e
cd "$(dirname "$0")/.."
E=../ext/femto-doom
O=build/host
mkdir -p $O
opts="-DW_FETCH -DSCREEN_WIDTH=240 -DSCREEN_HEIGHT=160 -DVIEW_WINDOW_WIDTH=80 -DVIEW_WINDOW_HEIGHT=58 -DMAP_WIDTH=80
 -DNUKAGE_COLOR=104 -DMAX_DRAWSEGS=64 -DMAX_OPENINGS=512 -DMAX_INTERCEPTS=128 -DSMALL_TRIG -DST_PARTIAL_REFRESH"
gcc -std=c11 -fno-short-enums -O2 -w $opts -I$E/src -I$E/examples/host -o $O/headless \
  $E/tests/headless/headless.c $E/examples/host/screen.c $E/src/*.c
python3 - <<'P'
import struct
d = open('../build/femto.wad', 'rb').read()
n, _, o = struct.unpack_from('<hhi', d, 4)
for i in range(n):
    p, s, name = struct.unpack_from('<ii8s', d, o + 16 * i)
    name = name.rstrip(b'\0').decode()
    if name.startswith('DEMO'):
        open('build/host/%s.lmp' % name.lower(), 'wb').write(d[p:p + s])
P
for n in 1 2 3; do
  ./$O/headless ../build/femto.wad $O/demo$n.lmp -nodraw -trace $O/demo$n.trace > /dev/null &
done
wait
wc -l $O/*.trace
