# lim.sh name EXTRA...: a throwaway ROM of the sources as they are with these options, measured in the attract demo
cd "$(dirname "$0")/.."; export THROWAWAY=1 TOOLS=$HOME/v340-sa1; n=$1; shift
timeout 900 bash build.sh TAG=-$n "EXTRA=$*" > /tmp/lim-$n.txt 2>&1 || { echo "$n: BUILD FAILED"; tail -c 900 /tmp/lim-$n.txt; exit 1; }
rm -f build/run/lim-$n/cycles.txt; LIMIT=900 OUT=build/run/lim-$n bash test/run.sh v108-game-$n ${FR:-5110} -profile 2100:$((${FR:-5110}-10)) > /tmp/lim-r-$n.txt
grep -q "frames," build/run/lim-$n/log.txt || { echo "$n: DID NOT FINISH"; exit 1; }
python3 tools/profile.py build/run/lim-$n/cycles.txt ~/sadoom/v108-game-$n/nm.txt ${TOP:-12}  | sed "s/^/$n /"
python3 - build/run/lim-$n/cycles.txt $n ${FR:-5110} <<'P'
import sys
v=int(open(sys.argv[1]).readline()); print('%s: %.2f fps in attract (%d views)'%(sys.argv[2],v*60.0988/(int(sys.argv[3])-2110),v))
P
