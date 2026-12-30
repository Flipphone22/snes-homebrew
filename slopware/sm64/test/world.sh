#!/bin/bash
# In WSL: world.sh [LEVELS="bob wf"] [ONLY=pack]: everything of a level but its collision (build/coll-all.sh), into ~/sm64sa1/data:
# what is seen from where (tools/build_world.c, minutes; not with ONLY=pack), the lists (tools/lists.c), tiles, and the compressed part (tools/squeeze.c, tools/crunch.c)
cd "$(dirname "$0")/.."; for a in "$@"; do export "${a?}"; done
export SCENES=${SCENES:-~/sm64sa1/objs} H=~/sm64sa1 W=${W:-~/sm64sa1/world50} C=~/sm64sa1/newall O=${OUT:-~/sm64sa1/data} ONLY EYES=${EYES:-$(pwd)/tools/eyes.txt}; mkdir -p $W $O
gcc -O3 -march=native -w -I${ALL:-$H/worldall} -Itools tools/build_world.c -o $H/build_world -lm -lpthread && gcc -O2 -w tools/lists.c -o $H/lists -lm && gcc -O2 -w tools/squeeze.c -o $H/squeeze && gcc -O3 -march=native -w tools/crunch.c -o $H/crunch -lm -lpthread || exit 1
cp ${ALL:-$H/worldall}/textures.bin ${ALL:-$H/worldall}/deep.txt tools/sixths.bin $O/
one() {
  set -- $1; t=$(date +%s); [ "$6" = nolevel ] && export NOLEVEL=1; [ $1 = hmc ] && export CUT_CORNERS=2195 WELD=6   # it is cut at the water afterwards: room for that
  [ -n "$FIRST" ] && [ $W/$1.done -nt ${ALL:-$H/worldall}/world_data.c ] && return     # FIRST=1 (setup.sh): only what is seen from where, each level once
  if [ -z "$ONLY" ]; then FEW=${FEW:-1} LOD_FROM=$3 LOD_SIZE=$4 $H/build_world $W $1 ${5:-10} $2 4 || { echo "$1 FAILED build_world"; return; }; fi
  [ $W/$1.order -nt $W/$1.raw ] || { rm -f $W/$1.order; for k in 1 2; do STEPS=15000000 RENUMBER=1 $H/lists $W $1 $C > /dev/null; done; }     # the polygons' numbers, so that the lists are short
  [ -n "$FIRST" ] && { $H/lists $W $1 $C && touch $W/$1.done && cp $C/$1.water $O/ && echo "$1 took $(($(date +%s) - t)) s" || echo "$1 FAILED"; return; }
  $H/lists $W $1 $C && $H/squeeze $C $W $O $1 || { echo "$1 FAILED"; return; }
  for e in pvs pal; do cp $W/$1.$e $O/; done; cp $C/$1.water $O/
  echo "$1 took $(($(date +%s) - t)) s"
}
export -f one; export FIRST ALL
grep -v '^#' tools/levels.txt | while read l r; do [ -z "$LEVELS" ] || [[ " $LEVELS " == *" $l "* ]] && echo "$(stat -c %s $W/$l.raw 2>/dev/null || echo 0) $l $r"; done | sort -nr | cut -d' ' -f2- | xargs -P ${JOBS:-4} -d '\n' -I{} bash -c 'one "{}"'
python3 - $O <<'P'
import struct, sys
for i in range(10):       # the skies as if they were levels
    b = open(sys.argv[1] + '/skies.%d' % (i // 5), 'rb').read()[i % 5 * 11840:][:11840]
    open(sys.argv[1] + '/sky%d.parts' % i, 'wb').write(struct.pack('<II', 0x0C420000, len(b)) + b)
b = open(sys.argv[1] + '/textures.bin', 'rb').read()       # and the textures, 64 in each pack
for i in range(0, len(b), 680 * 64):
    open(sys.argv[1] + '/textures%d.parts' % (i // 680 // 64), 'wb').write(b''.join(struct.pack('<II', 0x0D430800, 680) + b[j:j + 680] for j in range(i, min(len(b), i + 680 * 64), 680)))
P
[ -n "$FIRST" ] && { for l in $(grep -v "^#" tools/levels.txt | cut -d" " -f1); do [ -f $W/$l.done ] || exit 1; done; exit 0; }
$H/crunch $O $(grep -v '^#' tools/levels.txt | cut -d' ' -f1) sky{0..9} $(cd $O; ls textures?.parts | cut -d. -f1)     # all together: their codes are the same
