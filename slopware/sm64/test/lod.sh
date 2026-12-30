#!/bin/bash
# In WSL: lod.sh "FROM SIZE" ...: how lists without far, small polygons do (tools/build_world.c, LOD_FROM and LOD_SIZE): each in a copy, nothing here changes
cd "$(dirname "$0")/.."; P=$(pwd); R=$HOME
make_lists() { # one after the other: each uses all processors
  T=$HOME/sm64sa1/trial/$1-$2; rm -rf "$R/sm64sa1/trial/${1:?}-${2:?}"; mkdir -p $T/p/build $T/h/sm64sa1/data
  for f in $R/sm64sa1/*; do b=$(basename $f); case $b in data|view*|w|objects|lod*|trial) ;; *) ln -s $f $T/h/sm64sa1/$b;; esac; done
  cp $R/sm64sa1/data/* $T/h/sm64sa1/data/; cp -r game test tools sa1 $T/p/
  (cd $T/p; HOME=$T/h FROM=$1 SIZE=$2 bash test/world.sh > $T/world.txt 2>&1; D=$T/h/sm64sa1/data; python3 tools/pack.py $D game/rommap.h $D/list.txt sa1/data.ld $D/rom.bin > $T/pack.txt)
}
[ -n "$KEEP" ] || for v in "$@"; do make_lists $v; done
one() { T=$HOME/sm64sa1/trial/$1-$2; (cd $T/p; HOME=$T/h bash test/view.sh 300 20 40 > $T/view.txt 2>&1); }
say() { T=$HOME/sm64sa1/trial/$1-$2; echo "== from $1, size $2: $(cat $T/pack.txt)"; grep -E "^(considered|drawn|vertices|edges|spans)" $T/view.txt; grep against $T/view.txt | grep -oE "[0-9.]+% of the pixels|[0-9.]+% are holes" | paste - - ; }
for v in "$@"; do one $v & done; wait
for v in "$@"; do say $v; done
