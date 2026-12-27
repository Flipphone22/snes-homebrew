#!/bin/bash
# In WSL: views.sh [frames]: the pictures of the three demos against the ones the engine's own C draws on a PC
cd "$(dirname "$0")/.." || exit 1
[ -f build/host/demo3.views ] || bash test/hostviews.sh
for n in 1 2 3; do ( bash build.sh DEMO=demo$n TAG=-views EXTRA=-DVIEW_SUM > /tmp/views-$n.txt 2>&1 || { echo "demo$n: no build"; tail -5 /tmp/views-$n.txt; exit; }
 bash test/run.sh v108-demo$n-views ${1:-3500} > /dev/null; echo "demo$n: $(python3 test/cmpviews.py build/run/v108-demo$n-views/log.txt build/host/demo$n.views)" ) & done; wait
