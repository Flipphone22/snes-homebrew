#!/bin/bash
# In Linux or WSL: ROM64=/path/to/baserom.us.z64 bash setup.sh: everything the game needs from your cartridge image and the decompilation, then the game:
# build/game/sm64.sfc. Works in ~/sm64sa1. What is done is not done again: a step that failed is where it goes on; REDO="NAME NAME" does steps again.
# TOOLS, SDK: the compiler and its SDK (README.md: Building). JOBS: how much at once (4)
set -o pipefail; cd "$(dirname "$0")" || exit 1; P=$(pwd); H=~/sm64sa1; D=$H/data; W=$H/world50; G=$H/gba; L=$H/log
export ROM64=${ROM64:?the cartridge image, Super Mario 64 (USA), .z64} JOBS=${JOBS:-4} TOOLS=${TOOLS:-$HOME/v329-sa1} SDK=${SDK:-$HOME/mos-v329/sdk-prefix} OPENBLAS_NUM_THREADS=1 H D W G P SCENES=$H/objs
ROM64=$(realpath "$ROM64")
[ "$(sha1sum < "$ROM64" | cut -c1-40)" = 9bef1128717f958171a4afac3ed78ee2bb4e86ce ] || { echo "not Super Mario 64 (USA) as .z64: $ROM64"; exit 1; }
for t in gcc clang make git python3 rsync objcopy patch; do command -v $t > /dev/null || { echo "missing: $t"; exit 1; }; done
command -v ca65 ca65.exe > /dev/null || { echo "missing: ca65 (cc65)"; exit 1; }
python3 -c 'import numpy, PIL' || exit 1
for t in clang ld.lld llvm-nm llvm-readobj; do [ -x "$TOOLS/$t" ] || { echo "missing: $TOOLS/$t"; exit 1; }; done; [ -f "$SDK/bin/mos-native65816-snes.cfg" ] || { echo "missing: the SDK, $SDK"; exit 1; }
mkdir -p $D $L $H/{objs,worldall,newall,head,import,menu,cut,demo,sound/out} $W
LEVELS=$(grep -v '^#' tools/levels.txt | cut -d' ' -f1)
step() {        # step NAME COMMAND...
  local n=$1 t=$(date +%s); shift; [[ " $REDO " == *" $n "* ]] && rm -f $L/$n.ok; [ -f $L/$n.ok ] && return
  if "$@" > $L/$n.txt 2>&1; then touch $L/$n.ok; echo "$n: $(($(date +%s) - t)) s"; else echo "$n FAILED, see $L/$n.txt"; tail -5 $L/$n.txt | cut -c1-300; return 1; fi
}
all() { local p bad=0; for p in $(jobs -p); do wait $p || bad=1; done; [ $bad = 0 ] || exit 1; }

decomp() { [ -d ref/sm64-gba/sm64/src ] || make -C ref/sm64-gba fetch; }
snes_spc() { local d=ref/snes_spc; [ -d $d/snes_spc ] || { git init -q $d && git -C $d fetch -q --depth 1 https://github.com/blarggs-audio-libraries/snes_spc.git ec8ee2bbe30451614c1d02a83f7af1c97d497d45 && git -C $d checkout -q FETCH_HEAD; }; }
host() { bash test/host.sh && python3 tools/patch_decomp.py $G/sm64; }
ours() { patch -N -p1 -d $G < tools/gba.patch; }        # few lines of sm64-gba and the decompilation: what the game has itself is weak there, tables are const
tables() { mkdir -p $H/menu/t; python3 tools/tables.py $D && python3 tools/tables.py $H/menu/t && cp $H/menu/t/font.bin $H/menu/ && cp tools/sixths.bin $D/ && cp tools/demo/*.yaw $H/demo/ &&
  python3 -c "import struct; open('$D/anywhere.bin', 'wb').write(struct.pack('<272H', *[512] * 256 + [2] * 16))"; }
headers() { python3 tools/intro.py $G game/intro.h && python3 tools/exits.py $G game/exits.h; }
anims() { ( eval "$(grep '^CC32=\|^DEF=\|^I=' test/data.sh | sed 's/\$M/$H\/m32/g')"; cd $G && $CC32 $I $DEF -w -fno-pie $LL $P/tools/dump_anims.c -o $D/dump_anims && $D/dump_anims > $D/anims.full.bin ) &&
  python3 tools/trim_anims.py $D/anims.full.bin $D/anims.bin && cp $D/anims.full.bin $H/cut/; }
import_() { python3 $G/tools/import_rom.py "$ROM64" --decomp $G/sm64 --out $H/import; }
mario() { python3 tools/mario.py $G $H/import/import_data.c $D game/mariomodel.h 80 560; }
shapes() { python3 tools/mirror.py $G $H/import/import_data.c $H/cut && cp $H/cut/mirror.* $D/ && python3 tools/cutouts.py $G "$ROM64" $D/shapes.bin $D/shapes.pal &&
  python3 tools/icons.py $G "$ROM64" $D/icons.bin $D/shapes.pal && python3 tools/fonts.py $G "$ROM64" $D/shapes.pal $D/fonts.bin game/fonts.h && python3 tools/ending.py $G game/ending.h tools/levels.txt; }
levels() { bash test/collision.sh && cp $H/newall/levels.c game/levels.c && cp $H/newall/*.water $D/; }
pictures() { python3 tools/skies.py $G "$ROM64" $D && python3 tools/wipes.py $G "$ROM64" $D/wipes.bin && python3 tools/cake.py $G "$ROM64" $D/cake.lz; }
talk() { python3 tools/dialogs.py $G $D/talk.bin; }
head_() { bash tools/head/make.sh && python3 tools/head.py $H/head/dump.bin,$H/head/dump3.bin $H/head/head.npz 700 2 2000 && python3 tools/head2.py $H/head $H/head/head.npz $D/head.bin game/head.h $H/head/z.png 8 4 .7; }
known() { python3 tools/known.py $G "$ROM64" $H/objs; }
screens() { python3 tools/screens.py $G "$ROM64" $W/castle_grounds.pal $D/screens.bin game/screens.h; }
titles() { python3 tools/titles.py $G "$ROM64" $D/shapes.pal $H/head/head.npz $D/title.bin game/titles.h; }
demos() { python3 tools/demos.py raw "$ROM64" $H/demo $D && python3 tools/demos.py pack "$ROM64" $H/demo $D; }
squeeze() { cp $W/*.{pvs,pal} $D/; echo "$LEVELS" | xargs -P $JOBS -I{} sh -c '$H/squeeze $H/newall $W $D {} > /dev/null || { echo {} FAILED; exit 1; }'; }
# finish and squeeze need each other: how many textures, corners and polygons there are (LEVEL.textures) and the objects. So: counted first, then until it goes
first() { python3 - $W $D $LEVELS <<'Q'
import os, sys
w, d = sys.argv[1:3]
for l in sys.argv[3:]:
    n = lambda e: os.path.getsize('%s/%s.%s' % (w, l, e))
    open('%s/%s.textures' % (d, l), 'w').write('%d %d %d\n' % (open('%s/%s.tex' % (w, l), 'rb').read(1)[0], n('verts') // 8, n('polys') // 20))
Q
}
finish() { local k; for k in 1 2 3 4 5 6; do python3 tools/objects.py $G "$ROM64" $H/objs -finish -dirs=$W:$D -all=$H/worldall && python3 tools/shades.py $D tools/levels.txt && return; echo "== once more"; squeeze; done; return 1; }
pack() { squeeze && python3 tools/pages.py $D && $H/crunch $D $LEVELS sky{0..9} $(cd $D; ls textures?.parts | cut -d. -f1) screens0 screens1 screens2 cake title && python3 tools/pack.py $D game/rommap.h $D/list.txt sa1/data.ld $D/rom.bin; }

step decomp decomp && step snes_spc snes_spc && step host host && step ours ours || exit 1
step tables tables & step headers headers & step import import_ & step anims anims & all
step mario mario & step levels levels & step pictures pictures & step head head_ & step heads env CENTRE=128,20,0 python3 tools/heads.py $G "$ROM64" $D/heads.bin $H/heads.png $D/bare.bin $D/wings.bin & all
step shapes shapes & step sound bash test/sound.sh & step worldimport bash test/import.sh & all
step known known & step talk talk & step world env FIRST=1 bash test/world.sh & step titles titles & step demos demos & all
cp $W/*.{pvs,pal} $D/ && step screens screens && step first first && step finish finish && step pack pack && step finish2 finish && step pack2 pack || exit 1      # twice: the first time the final palettes are not there yet
rm -f $L/game.ok; step game bash build.sh "$@" || exit 1; ls -l build/game*/sm64.sfc
