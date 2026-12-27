# finish.sh: the final ROM: frame rates, speeds, whole demos and pictures against the PC's, stacks of functions, registers
cd "$(dirname "$0")/.."; export TOOLS=$HOME/v340-sa1
echo "ROM: $(md5sum < build/v108-game/sadoom.sfc | cut -c1-32), $(stat -c %s build/v108-game/sadoom.sfc) bytes"
echo "== speed, test/fps.sh"; bash test/fps.sh v108-game
echo "== speed, build/spd.sh"; bash build/spd.sh
echo "== whole demos, build/long2.sh"; bash build/long2.sh 32000
echo "== pictures, build/chk.sh"; bash build/chk.sh 4300
echo "== frames, build/gate.sh"; bash build/gate.sh
echo "== registers, build/regw.sh"; bash build/regw.sh v108-game 5000 '~/keep/x136/att.nm'
echo "== status bar in VRAM, test/barchk.sh"; bash test/barchk.sh v108-game:2925 v108-game:2960 v108-game:4100 v108-game:5100 v108-game:7000
echo "finish.sh done"
