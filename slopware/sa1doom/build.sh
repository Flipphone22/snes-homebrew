#!/bin/bash
# In WSL: builds SaDoom. build.sh [DEMO=demo1 [NODRAW=1]] [WARP=8] [OUT=dir]
# TOOLS: the compiler's binaries, SDK: its SDK prefix. FEMTO, GEN, CC65: femto-doom, StDoom's generated files, cc65 (README.md)
cd "$(dirname "$0")" || exit 1
for a in "$@"; do export "${a?}"; done
FEMTO=${FEMTO:-../ext/femto-doom}; GEN=${GEN:-../st018doom/build/gen}; CC65=${CC65:-../tools/cc65}
TOOLS=${TOOLS:-$HOME/v329-sa1}; SDK=${SDK:-$HOME/mos-v329/sdk-prefix}
name=v108-${TEST:-${DEMO:-game}}${NODRAW:+-nodraw}${WARP:+-warp$WARP}$TAG; W=$HOME/sadoom/$name; OUT=${OUT:-build/$name}
mkdir -p "$W/src" "$OUT"
rsync -a --delete "$FEMTO/src/" "$W/src/"; cp engine/* sa1/* "$W/src/"; cp $GEN/assets.h "$W/src/"
[ -n "$TEST" ] || python3 tools/arrays.py "$W/src"
# The linker's inliner would put most of the game into D_DoomStep.
names=$(tr -s ' \n' '|' < sa1/noinline.txt); sed -E -i "s/^((static |const |CONSTFUNC |PUREFUNC )*[a-z][a-z0-9_]*\*? +\*?(PUREFUNC |CONSTFUNC )?(${names%|}) *\([^;]*)\$/__attribute__((noinline)) \1/" "$W"/src/*.c
python3 tools/genrecip.py "$W/src/recip.bin"
OPTIONS="-DSCREEN_WIDTH=240 -DSCREEN_HEIGHT=160 -DVIEW_WINDOW_WIDTH=54 -DVIEW_WINDOW_HEIGHT=144 -DMAP_WIDTH=108
 -DNUKAGE_COLOR=104 -DMAX_DRAWSEGS=64 -DMAX_OPENINGS=2048 -DMAX_INTERCEPTS=128 -DST_PARTIAL_REFRESH -D_Noreturn= -DRECIPROCAL_DIV=SA1_Reciprocal $EXTRA"
ONLY=()   # what only platform.c looks at
[ -n "$DEMO" ] && ONLY+=("-DDEMO_TEST=\"$DEMO\"" "-DDEMO_ARGS=\"-${NODRAW:+no}draw\"")
[ -n "$WARP" ] && ONLY+=("-DWARP_TEST=$WARP")
if [ -n "$TEST" ]; then
  mkdir -p "$W/keep"; mv "$W"/src/*.{h,ld} "$W/src/m_fixed.c" "$W/src/crt0.S" "$W/src/math.S" "$W/src/div.S" "$W/src/block.S" "$W/src/play.S" "$W/src/walk.S" "$W/src/recip.bin" "$W/keep/"; rm "$W"/src/*; mv "$W"/keep/* "$W/src/"
  cp test/$TEST.c test/mathcall.S "$W/src/"; python3 test/genmath.py > "$W/src/vectors.h"
fi
mapfile -t backend < <(python3 -c 'import json,sys;print("\n".join(json.load(open(sys.argv[1]))))' "${OPTS:-sa1/backend-options.json}")
M=(); L=(); for o in "${backend[@]}"; do M+=(-mllvm "$o"); L+=("-Wl,--mllvm=$o"); done
# structures that are only ever in bank $40: of a pointer to one, the low word will do
[ -n "$FAR" ] || M+=(-mllvm "-mos-near-records=$(tr -s ' \n' ',' < sa1/near-records.txt | sed 's/,$//')" -mllvm -mos-near-record-bank=0x40)
C=("$TOOLS/clang" "--config=$SDK/bin/mos-native65816-snes.cfg" ${LEVEL:--Os} -flto=full -std=gnu11 -Xclang -target-abi -Xclang int32
 -fno-short-enums -ffunction-sections -fdata-sections -fno-builtin -fno-vectorize -fno-slp-vectorize -w -include sa1.h $OPTIONS)
cd "$W/src" || exit 1
export W; fail=0
# The builds share their objects: the same source, headers, options and compiler, the same object.
CACHE=$HOME/sadoom/objects; mkdir -p "$CACHE"; find "$CACHE" -mmin +600 -type f -delete 2>/dev/null || true
common=$( (cat *.h; echo "${C[@]}" "${M[@]}" "$FAST"; stat -Lc '%Y %s' "$TOOLS/clang") | sha256sum)
compile() {
  local only=() key; [ "$1" = platform.c ] && only=("${ONLY[@]}")
  key=$CACHE/$( (echo "$common $1 ${only[*]}"; cat "$1") | sha256sum | cut -c1-40)
  ( flock 9
    if [ ! -f "$key.o" ]; then
      "${C[@]}" "${only[@]}" $(case " $FAST " in *" $1 "*) echo -O2;; esac) "${M[@]}" -I. -c "$1" -o "$key.tmp" 2> "${1%.c}.log" && mv "$key.tmp" "$key.o"
    fi ) 9> "$key.lock"
  [ -f "$key.o" ] && cp "$key.o" "${1%.c}.o"
}
for f in *.c; do
  while [ "$(jobs -rp | wc -l)" -ge 12 ]; do wait -n || fail=1; done
  compile "$f" & done
for f in *.S; do "$TOOLS/clang" "--config=$SDK/bin/mos-native65816-snes.cfg" $EXTRA -c "$f" -o "${f%.S}.S.o" || fail=1; done
for p in $(jobs -rp); do wait "$p" || fail=1; done
"$TOOLS/clang" "--config=$SDK/bin/mos-native65816-snes.cfg" -x assembler -c "$SDK/mos-platform/native65816-snes/lib/native65816-snes-near-globals.s" -o near.S.o || fail=1
for f in *.c; do [ -f "${f%.c}.o" ] || { echo "== $f"; head -12 "${f%.c}.log"; fail=1; }; done
[ $fail = 0 ] || exit 1
K=("${L[@]}" "--ld-path=$TOOLS/ld.lld" -nostdlib -Wl,--gc-sections -Wl,-Map=../map.txt -Wl,--why-extract=../why.txt)
D=(-lcrt0 -lcrt-snes-softmath -lcrt)
PY=python3; [ -x ~/pypy/run ] && PY=~/pypy/run   # several times as fast
oops() { grep -m12 -E "error|ERROR|undefined|Running pass|on function|peep.py" ../link.log | cut -c1-300; exit 1; }
if [ -n "$NOPEEP" ]; then
  "${C[@]}" "${K[@]}" *.o "${D[@]}" -o ../sadoom.elf > ../link.log 2>&1 || oops
else                                    # the whole program's assembly, through tools/peep.py
  "${C[@]}" "${K[@]}" -Wl,--lto-emit-asm *.o "${D[@]}" -o ../all.s > ../link.log 2>&1 || oops
  while [ -n "$AFTER" ] && [ -e "$AFTER" ]; do sleep .2; done         # another build whose results can be used
  $PY "$OLDPWD/tools/peep.py" --cache=$HOME/sadoom/game/opt.s ../all.s.lto.s ../opt.s *.S > ../link.log 2>&1 || oops
  python3 "$OLDPWD/tools/frames.py" apart ../opt.s > ../frames.log 2>&1 || { tail -3 ../frames.log; exit 1; }
  "$TOOLS/clang" "--config=$SDK/bin/mos-native65816-snes.cfg" -x assembler -c ../opt.s -o ../opt.o >> ../link.log 2>&1 || oops
  "$TOOLS/clang" "--config=$SDK/bin/mos-native65816-snes.cfg" -Os "${K[@]}" ../opt.o *.S.o "${D[@]}" -o ../sadoom.elf >> ../link.log 2>&1 || oops
fi
[ -n "$NOPEEP" ] || python3 "$OLDPWD/tools/frames.py" check ../opt.s ../sadoom.elf "$TOOLS/llvm-objdump" *.S >> ../frames.log 2>&1 || { echo "FRAMES OVERLAP"; tail -12 ../frames.log | cut -c1-250; [ -n "$THROWAWAY" ] || exit 1; }
"$TOOLS/llvm-nm" ../sadoom.elf > ../nm.txt && python3 "$OLDPWD/tools/checknear.py" ../nm.txt *.S > ../near.txt || { cat ../near.txt; exit 1; }
cd - > /dev/null
A=$CC65/bin; B=$OUT/snes
$A/ca65.exe -g $CADEF -I snes -I $GEN -l $B.lst snes/main.s -o $B.o > $B.log 2>&1 && $A/ld65.exe -C snes/snes.cfg -Ln $B.lbl -m $B.map $B.o -o $B.bin || { cat $B.log; exit 1; }
python3 tools/mkrom.py $B.bin "$W/sadoom.elf" $GEN/femto_ids.wad $GEN/assets.bin "$OUT/sadoom.sfc"
