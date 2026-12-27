# regw.sh rom frames nm: functions of this ROM that return with a callee-saved register changed
R=$(cd "$(dirname "$0")/.." && pwd); cd ~/mesen-t; python3 "$R/build/regcheck.py"
nice make -j8 LTO=false st018run > build3.log 2>&1 || { grep -i "error" build3.log | head; exit 1; }
cd "$R"; mkdir -p build/run/regw-$1; echo -n > /tmp/regw-$1
REGW=/tmp/regw-$1 timeout 900 ~/mesen-t/bin/st018run build/$1/sadoom.sfc -home /tmp/home-regw-$1 -out build/run/regw-$1 -trace -frames $2 > /tmp/regw-$1.log 2>&1; echo "exit $?; $(grep 'frames,' build/run/regw-$1/log.txt)"
python3 - /tmp/regw-$1 $3 <<'E'
import sys,os,bisect
L=sorted((int(l.split()[0],16),l.split()[2]) for l in open(os.path.expanduser(sys.argv[2])) if len(l.split())==3); K=[a for a,_ in L]
def nm(a): i=bisect.bisect_right(K,a)-1; return '%s+%x'%(L[i][1],a-K[i])
R=[l.split() for l in open(sys.argv[1])]; print(len(R),'cases; in the order of their first')
for to,fr,r,n,s in sorted(R,key=lambda x:int(x[4]))[:60]: print('%-30s called at %-30s $%s changed (%s) first at step %s'%(nm(int(to,16)),nm(int(fr,16)),r,n,s))
E
