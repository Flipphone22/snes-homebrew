# spd.sh: the three demos drawn, every tic one view, without checksums: the same work whatever the speed.
# How long 260 tics take from the level's start, and the profile
cd "$(dirname "$0")/.."; T=t
one(){ rm -f build/run/v108-demo$1-$T/cycles.txt; [ -n "$NOBUILD" ] || timeout 900 bash build.sh DEMO=demo$1 TAG=-$T > /tmp/v108-spd-$1-$T.txt 2>&1 || { echo "FAILED demo$1"; tail -c 600 /tmp/v108-spd-$1-$T.txt; return; }
 LIMIT=900 bash test/run.sh v108-demo$1-$T ${F:-2600} -profile 130:$((${F:-2600}-10)) > /tmp/v108-spr-$1-$T.txt; python3 tools/profile.py build/run/v108-demo$1-$T/cycles.txt ~/sadoom/v108-demo$1-$T/nm.txt 60 > /tmp/v108-spp-$1-$T.txt; }
for d in 1 2 3; do one $d & done; wait
for d in 1 2 3; do grep -q "^[0-9]* frames," build/run/v108-demo$d-$T/log.txt && [ -s build/run/v108-demo$d-$T/cycles.txt ] || { echo "demo$d-$T: DID NOT FINISH"; continue; }; echo "demo$d-$T: $(wc -l < build/run/v108-demo$d-$T/trace.txt) tics; $(grep differ /tmp/v108-spr-$d-$T.txt); $(head -1 /tmp/v108-spp-$d-$T.txt)"; done
[ -n "$H" ] && for d in 1 2 3; do head -$H /tmp/v108-spp-$d-$T.txt > /tmp/x-$d; done && paste /tmp/x-1 /tmp/x-2 /tmp/x-3 | cut -c1-230
