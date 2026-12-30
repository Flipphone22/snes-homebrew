#!/bin/bash
# In WSL: pics.sh OUT.png [ONLY=..]: a picture from the emulated console of each script of test/pics (and some of test/obj), side by side. The ROM: build.sh TAG=-script EXTRA=-DSCRIPT
cd "$(dirname "$0")/.."; O=$1; shift; for a in "$@"; do export "${a?}"; done; export H=~/sm64sa1
one() {
  k=$1; b=${3:-$(basename $k .keys)}; T=/dev/shm/sm64-pic-$b; rm -rf "/dev/shm/sm64-pic-${b:?}"; mkdir -p $T/h
  l=$(sed -n 's/^# level \([0-9]*\) frames \([0-9]*\).*/\1/p' $k); n=${2:-$(sed -n 's/^# level \([0-9]*\) frames \([0-9]*\).*/\2/p' $k)}
  python3 tools/keys.py $k $n $T/keys $l; cp build/game-script/sm64.sfc $T/r.sfc; dd if=$T/keys of=$T/r.sfc bs=65536 seek=50 conv=notrunc status=none
  timeout 200 $H/st018run $T/r.sfc -home $T/h -out $T -trace -frames $((n * 8 + 400)) -shots $(seq -s, 100 6 $((n * 8 + 395))) > $T/out 2>&1; rm $T/r.sfc
}
export -f one
{ for k in test/pics/${ONLY:-*}.keys; do echo "$k"; done; [ -n "$ONLY" ] || printf '%s\n' "test/obj/pole.keys 150" "test/obj/ride.keys 120" "test/obj/spin.keys 120" "test/obj/door.keys 9 closed" "test/obj/door.keys 60" "test/obj/star.keys 60 collected" "test/obj/painting.keys 14" "test/obj/bobomb.keys 95"; } > /tmp/pics.txt
xargs -P ${JOBS:-9} -L1 bash -c 'one "$@"' _ < /tmp/pics.txt
python3 - $O <<'P'
import glob,os,sys
from PIL import Image, ImageDraw
im=[]
for l in open('/tmp/pics.txt'):
    b=(l.split()+[0])[2] if len(l.split())>2 else os.path.basename(l.split()[0])[:-5]; g=glob.glob('/dev/shm/sm64-pic-%s/*.png'%b)
    if g: im.append((b,Image.open(sorted(g)[-2]).convert('RGB')))
    else: print('no picture:',b)
w,h=im[0][1].size; c=4; s=Image.new('RGB',(w*c,(h+12)*((len(im)+c-1)//c))); d=ImageDraw.Draw(s)
for i,(b,p) in enumerate(im): s.paste(p,(i%c*w,i//c*(h+12)+12)); d.text((i%c*w+3,i//c*(h+12)),b,fill=(255,255,0))
s.save(sys.argv[1]); print(s.size,len(im))
P
