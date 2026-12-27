# long.sh frames: the game logic of all three demos over many frames, each tic against the PC's
export TOOLS=$HOME/v340-sa1; cd "$(dirname "$0")/.."
for d in 1 2 3; do (timeout 900 bash build.sh DEMO=demo$d TAG=-l > /tmp/v108-long-$d 2>&1 || { echo "demo$d: no build"; exit; }
 LIMIT=3000 bash test/run.sh v108-demo$d-l $1 > /tmp/v108-longr-$d; grep differ /tmp/v108-longr-$d; tail -1 build/run/v108-demo$d-l/log.txt) & done; wait
