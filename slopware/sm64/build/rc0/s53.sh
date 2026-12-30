. build/rc0/env.sh; export W=$RC/web; export HOME=$W/home TREE=$W/tree ROMFILE="$Z" BIN=$W/bin; N=$HOME/sm64sa1; mkdir -p $N/build/rc0; cp build/rc0/web/{jobs,shim,pc,refill}.py $W/; cp build/rc0/web/warm.py $W/tree/; cd $W; JOBS=${1:-7} python3 pc.py "${@:2}" 2>&1
[ -f $N/out.sfc ] && sha1sum $N/out.sfc | cut -c1-41
