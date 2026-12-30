"""Prove normal percussion refill ranges offline; retain the runtime fallback."""
import hashlib,struct

BASE=0x6f8000
CAPACITY=0x8000

def build(manifest,out):
    base=manifest.get('compact_layout',{}).get('delta_base',BASE)
    safe=manifest.get('safe_audio_layout')
    if not safe:return
    regions=[r for r in safe['regions'] if r['name']!='delta']
    sources=[(r['base'],(out/r['file']).read_bytes()) for r in regions]
    if manifest.get('bonus_tracks'):
        sources.append((manifest['game_layout']['bonus_pool_base'],(out/'bonus-pool.bin').read_bytes()))
    def read_physical(address,size):
        for base,body in sources:
            if base<=address and address+size<=base+len(body):return body[address-base:address-base+size]
        raise AssertionError(('delta source outside ROM',address,size))
    def read(address,size):
        if manifest.get('audio_source_map'):
            from audio_source_map import read_source
            return read_source(manifest,address,size,read_physical)
        return read_physical(address,size)
    pairs={};songs={}
    for song in manifest['songs']:
        music=song.get('music_stream',{})
        if music.get('mode')!=128:continue
        entries=music['rom_rows'];size=music['half_bytes']
        cache=entries[:8];slot=0;chunk=8;seen=set()
        # Eight traversals cover every ring phase, even for a loop whose
        # length is not divisible by eight. Unknown histories use the scanner.
        for _ in range(len(entries)*9):
            previous,current=cache[slot],entries[chunk]
            if previous!=current:
                key=(current,previous);seen.add(key)
                if key not in pairs:
                    before,after=read(previous,size),read(current,size)
                    first=0;end=size
                    while first<end and before[first:first+9]==after[first:first+9]:first+=9
                    while end>first and before[end-9:end]==after[end-9:end]:end-=9
                    assert before[:first]+after[first:end]+before[end:]==after
                    blocks=(end-first)//9
                    # Existing fields have11 spare bits: byte offset<4096,
                    # block count<512. Describe one exact C0/zero edge run.
                    zero=bytes([0xc0])+bytes(8);candidates=[]
                    at=first
                    while at<end and after[at:at+9]==zero:at+=9
                    candidates.append(((at-first)//9,0,0))
                    for pad in [0,1]:
                        at=end-pad*9;last=at
                        while at>first and after[at-9:at]==zero:at-=9
                        candidates.append(((last-at)//9,1,pad))
                    length,direction,pad=max(candidates)
                    if length<2:length=direction=pad=0
                    assert first<4096 and blocks<512 and length<512
                    if length:
                        start=first if not direction else end-pad*9-length*9
                        assert after[start:start+length*9]==zero*length
                    meta=length|(direction<<9)|(pad<<10)
                    pairs[key]=(first|((meta&15)<<12),blocks|((meta>>4)<<9))
            cache[slot]=current;slot=(slot+1)&7;chunk+=1
            if chunk==len(entries):chunk=music['loop_chunk']
        songs[song['name']]=len(seen)
    body=bytearray(struct.pack('<H',len(pairs)))
    for (current,previous),(first,blocks) in sorted(pairs.items()):
        body+=current.to_bytes(3,'little')+previous.to_bytes(3,'little')+struct.pack('<HH',first,blocks)
    assert len(body)<=CAPACITY,('music delta table exceeds reserved bank half',len(body))
    used=len(body)
    if manifest.get('compact_layout'):
        assert used==manifest['compact_layout']['delta_reserved_bytes'],('compact delta reservation changed',used)
    else:body+=bytes([255])*(CAPACITY-used)
    (out/'delta.bin').write_bytes(body)
    for region in regions:
        if region['base']==0x420000:
            assert region['base']+region['bytes']<=base,'raw audio reaches delta reservation'
            region['capacity']=base-region['base']
    regions.append(dict(name='delta',file='delta.bin',base=base,capacity=used if manifest.get('compact_layout')else CAPACITY,bytes=len(body),rom_offset=base))
    safe['regions']=regions;safe['version']=2
    safe['used_bytes']=sum(r['bytes'] for r in regions)
    safe['capacity_bytes']=sum(r['capacity'] for r in regions)
    manifest['music_delta_table']=dict(base=base,capacity=CAPACITY,used_bytes=used,
        pairs=len(pairs),songs=songs,sha256=hashlib.sha256(body).hexdigest(),
        zero_run_header=192,zero_run_meta='length bits0..8, suffix bit9, trailing literal block bit10; start low12/count low9 retain range, their spare bits retain meta',
        policy='Exact whole-BRR-block ranges and one proved C0/zero edge run. Sorted current/previous ROM pointers; unknown histories use the bounded runtime scanner.')
