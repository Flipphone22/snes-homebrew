# fps.sh rom...: views a second, from the difference between two runs' counts
cd "$(dirname "$0")/.."
K="-keys 200:start:12,280:a:12,360:a:12,440:a:12"
for v; do for f in 2100 5100; do (LIMIT=${LIMIT:-280} OUT=build/run/fps-$v-$f bash test/run.sh $v $f >/dev/null) & done
 for f in 500 900; do (LIMIT=${LIMIT:-280} OUT=build/run/fps-$v-e$f bash test/run.sh $v $f $K >/dev/null) & done; done; wait
s() { grep -oE "[0-9]+ shown" build/run/fps-$1/log.txt | cut -d' ' -f1; }
for v; do for f in 2100 5100 e500 e900; do [ -n "$(s $v-$f)" ] || { echo "$v: the run of $f frames did not finish"; exit 1; }; done; done
for v; do echo "$v: attract $(s $v-2100) $(s $v-5100), E1M1 $(s $v-e500) $(s $v-e900)" | awk '{gsub(",","");printf "%s attract %.2f fps (%d views), E1M1 start %.2f fps (%d views)\n",$1,($4-$3)*60.0988/3000,$4-$3,($7-$6)*60.0988/400,$7-$6}'; done
