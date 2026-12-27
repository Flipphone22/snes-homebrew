# closevar.sh: lim.sh of the loop for steps below 86 and of the runs that go around, each on its own, both and neither
cd "$(dirname "$0")/.."
[ -n "$COUNT" ] && python3 - <<'P'
C={}
for l in open('/tmp/scpu.txt'):
    a,c,n=l.split(); C[int(a,16)&0xffff]=C.get(int(a,16)&0xffff,0)+int(n)
g=lambda a:C.get(a,0)/1032
print('SNES, columns a view: steps up to 384 %.2f, of these below 86 %.2f, runs that go around %.2f'%(g(0x40a8),g(0x40a8)-g(0x40ad),g(0x4831)))
P
go(){ n=$1; o=$2; d=; for x in $o; do d="$d -D ${x#-D}"; done; (export CADEF="$d"; TOP=0 bash build/lim.sh $n $o 2>&1 | grep -E 'fps|FAIL|FINISH|rror'; grep -E 'rror|reaches|OVERLAP' /tmp/lim-$n.txt | cut -c1-300 | head -8) & sleep 3; }
go cnone "-DNOCLOSE -DNOAROUND"; go cclose -DNOAROUND; go caround -DNOCLOSE; go cboth ""; wait
