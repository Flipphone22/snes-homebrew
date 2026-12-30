# the clean chain's own home: nothing outside ~/sm64sa1/rc0 is written
export RC; REAL=$(getent passwd $(id -u) | cut -d: -f6); RC=$REAL/sm64sa1/rc0; export HOME=$RC/home; H=$HOME/sm64sa1; D=$H/data; T=$RC/tree; L=$RC/log; Z="/path/to/baserom.us.z64"
mkdir -p $D $H/sound/out $H/objs $H/worldall $H/newall $H/cut $H/head $H/import $L
for l in gba m32 host; do [ -e $H/$l ] || ln -s $REAL/sm64sa1/$l $H/$l; done; [ -e $H/data-23 ] || ln -s data $H/data-23
LEV="bob wf ccm bitdw castle_grounds sl jrb lll thi wdw castle_courtyard bits castle_inside castle_inside2 castle_inside3 bbh hmc ssl ssl2 ssl3 ttm ttc rr ddd ddd2 bitfs bowser_1 bowser_2 bowser_3 pss totwc cotmc vcutm wmotr sa ccm2 jrb2 lll2 sl2 thi2 thi3 ttm2 ttm3 ttm4 wdw2"
export OPENBLAS_NUM_THREADS=1 ROM64="$Z" H D T Z
step() { n=$1; shift; local TIMEFORMAT='%U %R'; t=$( { time "$@" > $L/$n.txt 2>&1; echo $? > $L/$n.exit; } 2>&1 ); r=$(cat $L/$n.exit); set -- $t; echo "$n: exit $r, $1 s cpu, $2 s$([ $r = 0 ] || tail -2 $L/$n.txt | cut -c1-300)"; }
export O=$REAL/sm64sa1
cmpd() { for f in "$@"; do cmp -s $D/$f $O/data-23/$f && echo "same $f" || echo "DIFFERS $f $(stat -c %s $D/$f $O/data-23/$f 2>&1 | tr '\n' ' ') $(cmp -l $D/$f $O/data-23/$f 2>/dev/null | wc -l) bytes"; done; }
