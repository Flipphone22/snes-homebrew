"""Pack exact SPC images as shared ROM literals and IPL constant-fill spans.

No music is reencoded here. Every uploaded byte from $0200 through $FFDD
must reconstruct its original image, including guards and initial state.
The game may explicitly omit only its declared unowned SFX cache; music
samples, stream buffers, pattern pages, code and guards remain initialized.
"""
from pathlib import Path
import hashlib,json,math,re,struct
from itfile import ITFile
ROOT=Path(__file__).resolve().parents[2]
class Pool:
    base=0xc10000
    def __init__(self):self.data=bytearray();self.parts={}
    def add(self,data):
        key=hashlib.sha256(data).digest()
        if key not in self.parts:self.parts[key]=len(self.data);self.data+=data
        offset=self.parts[key];assert self.data[offset:offset+len(data)]==data
        return self.base+offset

def image_segments(image,record,apu,*,skip_unowned_cache=False):
    fresh=apu['symbols'].get('GameEchoInitialized')
    if fresh is not None:
        # The game driver may skip its first echo clear only because these
        # exact owned bytes are supplied by the full-image loader.
        echo_start=0xff00-max(256,image[apu['module_base']+21]*2048)
        assert image[fresh]==1,('fresh echo initialization marker',record['name'])
        fill=apu.get('zero_fill_program')
        music=record.get('music_stream') or record.get('paging',{}).get('music_stream')
        if fill and music and music.get('mode')==128:
            assert image[apu['module_base']+21]==0 and echo_start==0xfe00
            assert not any(image[echo_start:fill['start']]) and not any(image[fill['end']:0xff00])
            assert image[fill['start']:fill['end']]==bytes.fromhex(fill['data_hex'])
        else:assert not any(image[echo_start:0xff00]),('dirty initial echo',record['name'])
    source=ROOT/'res'/(record['name']+'.it')
    if record['name']=='SFX ONLY':source=ROOT/'out/audio-harness/solo.it'
    module=ITFile(source);base=apu['module_base'];directories=set()
    for i in range(module.sample_count):
        meta=image[base+0x1e8+i]+256*image[base+0x228+i]
        directories.add(image[meta+4]);right=image[meta+8]
        if right<64:directories.add(right)
        for j in range(image[meta+9]):
            alias=image[meta+11+j*4]
            if alias<64:directories.add(alias)
    intervals=[]
    for directory in directories:
        start=int.from_bytes(image[0x200+4*directory:0x202+4*directory],'little');end=start
        assert 0x200<=start<0xff00
        while not image[end]&1:end+=9;assert end<0xff00
        intervals.append((start,end+9))
    music=record.get('music_stream') or record.get('paging',{}).get('music_stream')
    if music:
        for start in music['ring']:intervals.append((start,start+music['half_bytes']))
        for cached in music.get('resident_rows',[]):intervals.append((cached['address'],cached['address']+music['half_bytes']))
        if 'attack_tail' in music:intervals.append((music['attack_tail'],music['attack_tail']+music['attack_bytes']-music['head_bytes']))
    parents=[]
    for start,end in sorted(set(intervals),key=lambda p:(p[0],-p[1])):
        if parents and start<parents[-1][1]:
            assert end<=parents[-1][1],'partially overlapping source bodies'
            continue
        parents.append((start,end))
    omitted=None
    if skip_unowned_cache:
        omitted=(record['cache_start'],record['cache_end'])
        lo,hi=omitted
        assert base+630<=lo<hi<=0xff00,('invalid unowned cache extent',omitted)
        echo_start=0xff00-max(256,image[base+21]*2048)
        assert hi<=echo_start-16,('cache overlaps echo/guard',omitted)
        assert parents and lo>=max(end for _,end in parents)+16,('cache precedes live data/guard',omitted)
        assert all(hi<=start or lo>=end for start,end in parents),('cache overlaps source/stream data',omitted)
        if record.get('paging'):
            paging=record['paging']
            assert all(hi<=start or lo>=start+paging['capacity']+18 for start in paging['slots']),('cache overlaps pattern page',omitted)
    cuts={0x200,0x400,apu['low_end'],base,0xff00,apu['high_end'],0xffde}
    for begin,end in apu.get('pitch_midpoint_ranges',[]):cuts.update([begin,end])
    for name,size in [('HarnessMusicEnabled',1),('HarnessMusicTrigger',1),('HarnessMusicRing',16),('HarnessMusicFirstLoop',2),('HarnessMusicPhase',1),('HarnessMusicBurstBlocks',1),('HarnessBusEntry',3)]:
        address=apu['symbols'][name];cuts.update([address,address+size])
    for start,end in parents:cuts.update([start,end])
    if omitted:cuts.update(omitted)
    cuts=sorted(c for c in cuts if 0x200<=c<=0xffde)
    for begin,end in zip(cuts,cuts[1:]):
        if omitted and omitted[0]<=begin and end<=omitted[1]:continue
        data=image[begin:end];cursor=0
        for run in re.finditer(rb'(.)\1{31,}',data,re.S):
            if run.start()>cursor:yield 0,begin+cursor,data[cursor:run.start()]
            yield 1,begin+run.start(),data[run.start():run.end()]
            cursor=run.end()
        if cursor<len(data):yield 0,begin+cursor,data[cursor:]
    fill=apu.get('zero_fill_program')
    if fill:yield 0,fill['guard_start'],image[fill['guard_start']:fill['guard_end']]

def pack(out,manifest):
    pool=Pool();reports=[]
    for record in manifest['songs']:
        if record['status']=='blocked':record['packed_descriptor']=0;continue
        image_path=out/('image-'+str(record['bank']-192)+'.bin');image=image_path.read_bytes()
        assert hashlib.sha256(image).hexdigest()==record['image_sha256']
        segments=[];rebuilt=bytearray(65536)
        for kind,target,data in image_segments(image,record,manifest['apu']):
            address=data[0] if kind else pool.add(data)
            segments.append((kind,address,len(data),target))
            recovered=bytes([address])*len(data) if kind else pool.data[address-pool.base:address-pool.base+len(data)]
            rebuilt[target:target+len(data)]=recovered
        assert rebuilt[0x200:0xffde]==image[0x200:0xffde],record['name']
        assert 0<len(segments)<256
        descriptor=bytearray([len(segments)])
        for kind,address,size,target in segments:
            descriptor+=bytes([kind,address&255,(address>>8)&255,(address>>16)&255])+struct.pack('<HH',size,target)
        record['packed_descriptor']=pool.add(descriptor)
        reports.append(dict(song=record['name'],segments=len(segments),uploaded_bytes=sum(s[2] for s in segments),roundtrip_exact=True))
    for effect in manifest['effects']:
        body=(ROOT/'out/audio-sfx-measure'/('%02x.brr'%effect['id'])).read_bytes()
        assert len(body)==effect['size'] and sum(body)&255==effect['checksum']
        effect['address']=pool.add(body)
    for record in manifest['songs']:
        music=record.get('music_stream')
        if music:
            data=Path(music['pool_file']).read_bytes();size=music['half_bytes']
            addresses={offset:pool.add(data[offset:offset+size]) for offset in sorted(set(music['offsets']))}
            music['rom_rows']=[addresses[offset] for offset in music['offsets']]
            music['rom_base']=0
            for cached in music.get('resident_rows',[]):cached['rom_address']=addresses[cached['offset']]
    # A two-MiB HiROM reserves its final bank for native pattern/stream pages.
    # The same loader can expand to four MiB as additional music is adapted.
    banks=32 if len(pool.data)<=30*65536 else 64
    assert len(pool.data)<=(banks-2)*65536,'packed harness exceeds HiROM capacity'
    page_base=0xc00000+(banks-1)*65536
    for record in manifest['songs']:
        page=record.get('paging')
        if not page:continue
        page['rom_pages']=[page_base+(p&65535) for p in page['rom_pages']]
        music=page.get('music_stream')
        if music:music['rom_base']=page_base+(music['rom_base']&65535)
    (out/'packed-pool.bin').write_bytes(pool.data)
    includes=[]
    for start in range(0,len(pool.data),65536):
        path=out/('packed-bank-'+str(1+start//65536)+'.bin');path.write_bytes(pool.data[start:start+65536])
        includes+=['.BANK '+str(1+start//65536)+' SLOT 0','.ORG 0','.INCBIN "'+str(path)+'"']
    if (out/'pattern-pages.bin').exists():includes+=['.BANK '+str(banks-1)+' SLOT 0','.ORG 0','.INCBIN "'+str(out/'pattern-pages.bin')+'"']
    (out/'banks.inc').write_text('\n'.join(includes)+'\n')
    table=['PackedSongTable:']
    for r in manifest['songs']:
        address=r['packed_descriptor'];table+=['.DB '+','.join(str((address>>shift)&255) for shift in (0,8,16))]
    (out/'packed_table.inc').write_text('\n'.join(table)+'\n')
    config=(out/'config.inc').read_text();config=re.sub(r'(?m)^\.DEFINE PACKED_IMAGES 1\n?','',config)
    (out/'config.inc').write_text(config+'.DEFINE PACKED_IMAGES 1\n')
    report=dict(mode='shared literals and IPL constant fills',pool_bytes=len(pool.data),rom_banks=banks,rom_bytes=banks*65536,
                all_images_roundtrip_exact=True,songs=reports,pool_sha256=hashlib.sha256(pool.data).hexdigest(),
                note='Includes shared driver/state, music and 85 SFX; CPU code/tables/font and pattern pages are linked separately. Playback validation is required after linking.')
    manifest['storage']=report;(out/'packed-storage.json').write_text(json.dumps(report,indent=2)+'\n')
    return banks
