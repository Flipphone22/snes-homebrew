# For play.sh and objects.sh: scripted ROM DIR PICTURES FRAMES KEY: runs until all pictures are made: as many frames as the last time and
# some more (~/sm64sa1/last), and again with twice as many if that was not enough. What is short is reported by tools/playlog.py
scripted() {
  mkdir -p $H/last; local n=$4 l=$H/last/$5; [ -f $l ] && n=$(($(cat $l) * 110 / 100 + 40))
  for try in 1 2 3; do
    timeout ${LIMIT:-400} $H/st018run $1 -home $2/h -out $2 -trace -frames $n $SHOTS_ $MORE > $2/out 2>&1
    [ $(grep -c . $2/trace.txt) -ge $3 ] && { awk -v n=$3 '$1 == "V" && ++i == n { print $3 }' $2/times.txt > $l; [ -s $l ] || rm $l; return; }
    n=$((n * 2))
  done
}
export -f scripted
