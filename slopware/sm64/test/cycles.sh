#!/bin/bash
# In WSL: cycles.sh [ROM]: SA-1 cycles that one game frame of physics took in the last test/phys.sh run
cd /dev/shm/sm64-phys-${1:-phys}; for i in */; do awk -v n=${i%/} '/^V/{v=$2} /^T/&&v{c=($2-v)/2; v=0; s+=c; if(c>m)m=c; a[++k]=c} END{asort(a); printf "%-24s mean %7d  95%% %7d  max %7d\n", n, s/k, a[int(k*.95)], m}' $i/times.txt; done
