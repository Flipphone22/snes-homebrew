#!/bin/bash
# In WSL: the three demos to their ends with every picture compared (after test/views.sh); some 25 minutes
cd "$(dirname "$0")/.." || exit 1
for d in 1:60000 2:46000 3:27000; do n=${d%:*}; ( r=$(LIMIT=3300 OUT=build/run/all-$n bash test/run.sh demo$n-views ${d#*:} | tail -1)
 echo "demo$n: $r; $(python3 test/cmpviews.py build/run/all-$n/log.txt build/host/demo$n.views)" ) & done; wait
