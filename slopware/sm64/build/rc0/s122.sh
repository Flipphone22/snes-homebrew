. build/rc0/env.sh; W=$RC/web; tail -c +17 $W/home/sm64sa1/cut/mirror.bin > $W/home/sm64sa1/ship/mirror.of; ls -la $W/home/sm64sa1/ship/mirror.of | cut -c20-80; find $W/tree $W/home/sm64sa1/gba/tools -name "_accel.bin" -delete
export P=/path/to/sm64; python3 build/rc0/e3.py $W/tree.new $W/home/sm64sa1/gba && for q in tools game snd warm.py; do cp -r $W/tree.new/$q $W/tree/; done; echo tree $?
for q in tools tools/sound; do (cd $W/tree/$q; python3 -c 'import accel') & done; (cd $W/home/sm64sa1/gba/tools; python3 -c 'import accel'); wait    # precompiled
