# barchk.sh name:frame ...: runs to that frame, then compares the bar in VRAM with what was drawn
cd "$(dirname "$0")/.."
for a; do while [ $(jobs -rp|wc -l) -ge 10 ]; do wait -n; done; r=${a%:*}; f=${a#*:}
(LIMIT=550 OUT=build/run/bc-$r-$f bash test/run.sh $r $f >/dev/null; python3 test/barchk.py build/run/bc-$r-$f $r) & done; wait
