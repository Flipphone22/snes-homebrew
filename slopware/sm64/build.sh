#!/bin/bash
# In WSL: builds the game, or a test: build.sh [TEST=fptest] [TAG=x] [EXTRA=-D...]; the ROM is build/NAME/sm64.sfc
# ALONE="a.c b.c": compiled by themselves (for finding faults)
# TOOLS: v329-sa1's binaries, SDK: v329's SDK prefix (README.md: Building)
cd "$(dirname "$0")" || exit 1
P=$(pwd); for a in "$@"; do export "${a?}"; done
TOOLS=${TOOLS:-$HOME/v329-sa1}; SDK=${SDK:-$HOME/mos-v329/sdk-prefix}; H=$HOME/sm64sa1; G=$H/gba
name=${TEST:-game}$TAG; mkdir -p /dev/shm/sm64w; W=/dev/shm/sm64w/$name; OUT=build/$name; mkdir -p "$W/src" "$OUT" "$H/objects"
rm -f "$W"/src/*; cp sa1/*.{S,h,ld} "$W/src/"; python3 tools/genrecip.py "$W/src/recip.bin" "$W/src/roots.bin"; python3 tools/genspans.py "$W/src/spans.S"; cp game/rommap.h game/mariomodel.h game/mariohead.h "$W/src/"
if [ -n "$TEST" ]; then cp test/$TEST.c test/*.h game/{objects,mul,render}.h "$W/src/"; [ -f test/$TEST.need ] && for f in $(cat test/$TEST.need); do cp $(eval echo $f) "$W/src/"; done
  rm -f "$W/src/render.S" "$W/src/head.S"
else for f in $(cat game/sources.txt); do cp $(eval echo $f) "$W/src/"; done; cp game/*.{c,h,inc} "$W/src/"; fi
[ -f "$W/src/mario.c" ] && sed -i "s/^struct Surface \*resolve_and_return_wall_collisions(/__attribute__((unused)) static struct Surface *resolve_of_the_n64(/" "$W/src/mario.c" # game/collision.c has it
mapfile -t be < <(python3 -c 'import json;print("\n".join(json.load(open("sa1/backend-options.json"))))')
M=(); L=(); for o in "${be[@]}"; do M+=(-mllvm "$o"); L+=("-Wl,--mllvm=$o"); done
[ -f sa1/near-records.txt ] && M+=(-mllvm "-mos-near-records=$(tr -s ' \n' ',' < sa1/near-records.txt | sed 's/,$//')" -mllvm -mos-near-record-bank=0x40)
[ -n "$CALLBACKS" ] && { M+=(-mllvm -mos-native-declarations-nocallback=false); L+=("-Wl,--mllvm=-mos-native-declarations-nocallback=false"); }
# NOOPT="name name": the compiler's options -mos-native-NAME off
for o in $NOOPT; do M=("${M[@]/-mos-native-$o=true/-mos-native-$o=false}"); L=("${L[@]/-mos-native-$o=true/-mos-native-$o=false}"); done
CFG="--config=$SDK/bin/mos-native65816-snes.cfg"
DEC="-nostdinc -DVERSION_US -DNON_MATCHING -DAVOID_UB -D_LANGUAGE_C -DF3D_OLD -DTARGET_N64 -DNO_SEGMENTED_MEMORY -DANIM_ZERO_COPY -DGAME_SURFACES -I$G/sm64/include -I$G/sm64/include/libc -I$G/sm64/src -I$G/sm64 -I$G/sm64/src/game -I$G/sm64/src/engine -I$G/src -I$G/src/opt -I$G/build"
[ -n "$NOLTO" ] && { LTO=; M+=(-mllvm -mos-native-declarations-nocallback=false); } || LTO=-flto=full
C=("$TOOLS/clang" "$CFG" ${LEVEL:--Os} ${LTO} -std=gnu11 -Xclang -target-abi -Xclang int32 -fno-short-enums -ffunction-sections -fdata-sections
 -fno-builtin -fno-vectorize -fno-slp-vectorize -fno-strict-aliasing -ffp-contract=off -w -include sa1.h $EXTRA)
{ [ -z "$TEST" ] || [ -f test/$TEST.need ]; } && C+=($DEC -DPOOL_BYTES=16 -DMARIO_ANIM_BUFFER_SIZE=64)
cd "$W/src" || exit 1; fail=0
[ "$TEST" = fptest ] && FLOAT=1
common=$( (cat *.h *.inc "$P/tools/fixfloat.py"; echo "$FLOAT"; echo "${C[@]}" "${M[@]}"; stat -Lc '%Y %s' "$TOOLS/clang") | sha256sum)
compile() {
  local LTO=$LTO M=("${M[@]}") alone= z=; case $1 in menu.c|screens.c|mario_actions_cutscene.c|mario_actions_automatic.c|mario_actions_object.c|mario_actions_submerged.c|mario_actions_stationary.c) z=-Oz;; esac;  # seldom or short: small rather than quick
  case " $ALONE " in *" $1 "*) alone=1; LTO=; M+=(-mllvm -mos-native-declarations-nocallback=false);; esac # these not in the whole program's compilation
  local key=$H/objects/$( (echo "$common $1 $alone$z"; cat "$1") | sha256sum | cut -c1-40)
  if [ -f "$key.o" ]; then :
  elif [ -n "$FLOAT" ]; then "${C[@]}" "${M[@]}" -I. -c "$1" -o "$key.$$" 2> "${1%.c}.log" && mv "$key.$$" "$key.o"
  else # floats become 16.16 before anything is optimised
    { "${C[@]}" $z -I. -fno-lto -Xclang -disable-llvm-passes -S -emit-llvm "$1" -o "$1.ll" && python3 "$P/tools/fixfloat.py" "$1.ll" "$1.fix.ll" &&
      "$TOOLS/clang" "$CFG" ${z:-${LEVEL:--Os}} ${LTO} -fno-vectorize -fno-slp-vectorize -ffunction-sections -fdata-sections "${M[@]}" -c "$1.fix.ll" -o "$key.$$"; } > "${1%.c}.log" 2>&1 && mv "$key.$$" "$key.o"
    grep -v "^warning" "${1%.c}.log" | head -4
  fi
  [ -f "$key.o" ] && cp "$key.o" "${1%.c}.o"
}
[ -n "$EXTRA$TEST" ] && sed -i "s/ORIGIN = 0xf20000, LENGTH = 0xAC000/ORIGIN = 0xf24000, LENGTH = 0xA8000/" link.ld       # a test has its script at F20000
printf "cc: %s\nld: %s\n" "$(printf "%q " "${C[@]}")" "$(printf "%q " "${C[@]}" "${L[@]}" "--ld-path=$TOOLS/ld.lld" -nostdlib -Wl,--gc-sections)" > ../cmd.txt
for f in *.c; do while [ "$(jobs -rp | wc -l)" -ge 8 ]; do wait -n; done; compile "$f" & done
# What assembly calls must not share its variables with the rest, which the whole program's compilation does
for f in "$P"/sa1/separate/*.c; do b=$(basename $f .c); "$TOOLS/clang" "$CFG" -Os -std=gnu11 -Xclang -target-abi -Xclang int32 -fno-builtin -w -mllvm -mos-native-data-bank=0x40 -c $f -o $b.sep.o || touch bad & done
mv spans.S spans.inc; sed -i "s/spans.S/spans.inc/" render.S 2>/dev/null; for f in *.S; do "$TOOLS/clang" "$CFG" -I. $EXTRA -c "$f" -o "${f%.S}.S.o" || touch bad & done
"$TOOLS/clang" "$CFG" -x assembler -c "$SDK/mos-platform/native65816-snes/lib/native65816-snes-near-globals.s" -o near.S.o || fail=1
wait
[ -f bad ] && exit 1
for f in *.c; do [ -f "${f%.c}.o" ] || { echo "== $f"; head -12 "${f%.c}.log"; fail=1; }; done
[ $fail = 0 ] || exit 1
K=("${L[@]}" "--ld-path=$TOOLS/ld.lld" -nostdlib -Wl,--gc-sections -Wl,-Map=../map.txt)
D=(-lcrt0 -lcrt-snes-softmath -lcrt); : > order.ld
oops() { grep -m12 -E "error|ERROR|undefined|Running pass|on function|peep.py|rror:" ../link.log | cut -c1-300; exit 1; }
if [ -n "$NOPEEP$NOLTO" ]; then
  "${C[@]}" "${K[@]}" *.o "${D[@]}" -o ../sm64.elf > ../link.log 2>&1 || oops
else
  rm -f ../all.s.lto.s ../opt.s ../opt.o ../sm64.elf    # or an old one would do for one that failed
  "${C[@]}" "${K[@]}" -Wl,--lto-emit-asm -Wl,--mllvm=-print-after=machine-cp -Wl,--mllvm=-print-after=mos-copy-opt *.o "${D[@]}" -o ../all.s 2>&1 | python3 "$P/tools/overlap.py" > ../link.log || { cat ../link.log; echo "a fault of the compiler: see tools/overlap.py"; exit 1; }
  [ -s ../all.s.lto.s ] || oops
  python3 "$P/tools/peep.py" ../all.s.lto.s ../opt.s *.S > ../link.log 2>&1 || oops
  "$TOOLS/clang" "$CFG" -x assembler -c ../opt.s -o ../opt.o >> ../link.log 2>&1 || oops
  python3 "$P/tools/order.py" "$TOOLS/llvm-readobj" ../opt.o link.ld order.ld >> ../link.log 2>&1 || { tail -1 ../link.log; exit 1; }; grep "^order.py" ../link.log
  "$TOOLS/clang" "$CFG" -Os "${K[@]}" ../opt.o ${ALONE//.c/.o} *.S.o *.sep.o "${D[@]}" -o ../sm64.elf >> ../link.log 2>&1 || oops
fi
"$TOOLS/llvm-nm" -n ../sm64.elf > ../nm.txt; python3 "$P/tools/checknear.py" ../nm.txt *.S > ../near.txt || { cat ../near.txt; exit 1; }
cd "$P"; CA=$(command -v ca65 || command -v ca65.exe) LD=$(command -v ld65 || command -v ld65.exe); B=$OUT/snes
sed -n 's/#define ROM_FONTS 0x\(.*\)/FONTZ = $\1/p' game/rommap.h > snes/fonts.inc; sed -n 's/#define ROM_MARIO_FRAMES 0x\(.*\)/FRAMES = $\1/p' game/rommap.h >> snes/fonts.inc; $CA -g -I snes -I game -l $B.lst snes/main.s -o $B.o > $B.log 2>&1 && $LD -C snes/snes.cfg -Ln $B.lbl -m $B.map $B.o -o $B.bin >> $B.log 2>&1 || { cat $B.log; exit 1; }
DATA=(); { [ -z "$TEST" ] || [ -f test/$TEST.need ]; } && DATA=($(cat $H/${DATADIR:-data}/list.txt) C06000:$H/menu/font.bin)
python3 tools/mkrom.py $B.bin "$W/sm64.elf" "$OUT/sm64.sfc" "${DATA[@]}"
