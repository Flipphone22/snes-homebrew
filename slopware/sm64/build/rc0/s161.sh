# s161.sh: after s140.sh: the qualities of the samples, into ship/sound.json
. build/rc0/env.sh; W=$RC/web; bash build/rc0/s122.sh | tail -1; export TREE=$W/tree ROMFILE="$Z" QUALITY_RECORD=$RC/found; rm -f $RC/found/*.q; S=$W/home/sm64sa1/ship/sound.json
bash build/rc0/s123.sh effects song1 song20 song21 song23 song26 song27 song31 song32 | grep == | sed 's/sound.sfx[^ ]* *//g' | cut -c1-160
put() { python3 -c "
import glob, json, os
q = json.load(open('$S'))
for f in glob.glob('$RC/found/*.q'):
    l = json.load(open(f))
    if l: q[os.path.basename(f)[:-2]]['q'] = l
json.dump(q, open('$S', 'w')); print({k: len(v['q']) for k, v in q.items() if 'q' in v})"; }; put
unset QUALITY_RECORD; rm -r $RC/profn/effects/sm64sa1/sound; bash build/rc0/s123.sh effects song1 song20 song27 | grep == | sed 's/sound.sfx[^ ]* *//g' | cut -c1-160
