# s140.sh: ship/sound.json: the numbers of bytes and the envelopes that a full search of every song and of the effects finds
. build/rc0/env.sh; W=$RC/web; bash build/rc0/s122.sh; export TREE=$W/tree ROMFILE="$Z"; export SOUND_RECORD=$RC/found; mkdir -p $SOUND_RECORD
songs=$(cd $W; python3 -c "
import re,sys; sys.path.insert(0,'.')
import jobs; print(' '.join(j for j in jobs.JOBS if re.match('song|effects$', j)))"); echo "$songs" | cut -c1-300
bash build/rc0/s123.sh $songs | cut -c1-200
python3 -c "
import glob, json, os
q = {os.path.basename(f)[:-5]: json.load(open(f)) for f in glob.glob('$SOUND_RECORD/*.json')}
json.dump(q, open('$W/home/sm64sa1/ship/sound.json', 'w')); print(len(q), 'found', os.path.getsize('$W/home/sm64sa1/ship/sound.json'))"
