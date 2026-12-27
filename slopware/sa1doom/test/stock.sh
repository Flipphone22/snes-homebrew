#!/bin/sh
# stock.sh NAME FRAMES [KEYS]: build/game/sadoom.sfc in an unmodified Mesen; results in build/run/stock-NAME
cd "$(dirname "$0")/.." || exit 1
here=$(pwd -W); O=build/run/stock-$1; home=build/mesen-$1; mkdir -p "$O" "$home"; rm -f "$O"/*.png
[ -f "$home/Mesen.exe" ] || cp ../tools/mesen/Mesen.exe "$home/"
[ -f "$home/settings.json" ] || echo '{}' > "$home/settings.json"
SHOT_DIR=$here/$O SNES_LBL=$here/build/game/snes.lbl SHOT_FRAMES=$2 SHOT_KEYS=$3 \
timeout ${LIMIT:-55} "$home/Mesen.exe" --testRunner --doNotSaveSettings --snes.port1.type=SnesController --timeout=50 \
  --debug.scriptWindow.allowIoOsAccess=true "$here/../st018doom/test/shots.lua" "$here/build/game/sadoom.sfc"
echo "exit $?"; cat "$O/log.txt"
