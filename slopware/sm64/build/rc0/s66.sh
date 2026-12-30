. build/rc0/env.sh; B=/path/to/sm64/build/rc0; cd $B/web; step strip python3 strip.py $O/gba $L/files.txt "$Z" $B/web/pack/decomp.bin; tail -1 $L/strip.txt | cut -c1-200; rm -rf $RC/fill; step fill python3 -c "
import sys; sys.path.insert(0,'.'); import refill as R
R.tree(open('$B/web/pack/decomp.bin','rb').read(), R.pool(open('$Z','rb').read()), '$RC/fill')"; grep -v "/gba/tools/" $L/files.txt > /tmp/ff; python3 same.py $RC/fill $O/gba /tmp/ff | cut -c1-300; cp -r $RC/fill/* $RC/web/home/sm64sa1/gba/
