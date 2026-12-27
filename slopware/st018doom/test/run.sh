#!/bin/sh
# run.sh NAME FRAMES [KEYS] [ROMDIR]: test/shots.lua in a private Mesen, results in build/shots/NAME
cd "$(dirname "$0")/.." || exit 1
here=$(pwd -W 2>/dev/null || pwd)
rom=${4:-build}
home=build/mesen-$1
mkdir -p "$home/Firmware" "build/shots/$1"
rm -f build/shots/$1/*.png build/shots/$1/log.txt
[ -f "$home/Mesen.exe" ] || ln "${MESEN:-../tools/mesen/Mesen.exe}" "$home/Mesen.exe" 2>/dev/null || cp "${MESEN:-../tools/mesen/Mesen.exe}" "$home/"
[ -f "$home/settings.json" ] || echo '{}' > "$home/settings.json"
cp "$rom/st018.rom" "$home/Firmware/"
SHOT_DIR=$here/build/shots/$1 SNES_LBL=$here/build/snes.lbl SHOT_FRAMES=$2 SHOT_KEYS=$3 \
timeout ${LIMIT:-55} "$home/Mesen.exe" --testRunner --doNotSaveSettings --snes.port1.type=SnesController --timeout=50 \
  --debug.scriptWindow.allowIoOsAccess=true "$here/${LUA:-test/shots.lua}" "$here/$rom/stdoom.sfc"
echo "exit $?"; cat build/shots/$1/log.txt
