. build/rc0/env.sh; B=/path/to/sm64/build/rc0; W=$RC/web; cp $W/tree/tools/lists.c $W/tree/tools/accel.c $W/tree/tools/brr.c $B/csrc/; mkdir -p $B/web/pack
cat > /tmp/bundle.py <<'P'
import os, struct, sys
out, *roots = sys.argv[1:]
b = bytearray(); n = 0
for r in roots:
    src, dst = r.split('=')
    for d, ds, fs in os.walk(src):
        ds[:] = [q for q in ds if q not in ('__pycache__',)]
        for f in fs:
            if f.endswith(('.pyc', '.o', '.so', '.c', '.S', '.s', '.sh', '_accel.bin')) or '.tex.' in f: continue
            x = open(d + '/' + f, 'rb').read(); p = dst + (d + '/' + f)[len(src):]; b += p.encode() + b'\0' + struct.pack('<I', len(x)) + x; n += 1
open(out, 'wb').write(b); print(out.split('/')[-1], n, 'files', len(b) >> 10, 'KB')
P
rm -rf /tmp/wt; mkdir -p /tmp/wt /tmp/wtweb; cp -r $W/tree/tools /tmp/wt/; rm -rf /tmp/wt/tools/demo; mkdir /tmp/wt/game /tmp/wt/snd /tmp/wt/ref; cp $W/tree/warm.py /tmp/wt/; cp $W/tree/snd/driver.bin* /tmp/wt/snd/; cp -r $W/tree/ref/snes_spc /tmp/wt/ref/; cp $B/web/{jobs,shim,refill}.py /tmp/wtweb/; cp $B/web/accel.py /tmp/wtweb/
python3 /tmp/bundle.py $B/web/pack/tree.bin /tmp/wt=/tree /tmp/wtweb=/web $W/home/sm64sa1/gba/tools=/home/sm64sa1/gba/tools $W/home/sm64sa1/ship=/home/sm64sa1/ship $W/home/sm64sa1/demo=/home/sm64sa1/demo
