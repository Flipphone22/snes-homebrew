"""Relocate the qualified sound package for a separate native ExHiROM build.

CPU code: $C0:8000, with a near-data mirror at $41:8000 via DBR=1.
Entry tables: $41:0000; shared payload pool: $42:0000..$7C:FFFF.
Pattern/piano pages: $7D:0000. Bank $40 mirrors the game's reset bank.
No compiler-worker files or the standalone qualified ROM are overwritten.
"""
from pathlib import Path
import argparse,copy,hashlib,json,re,struct,subprocess
import shutil
from pack_harness import Pool,image_segments
from build_harness import configure_music
from build_game_spc import build as build_spc
from gaussian_policy import POLICY
ROOT=Path(__file__).resolve().parents[2];SOURCE=ROOT/'out/audio-harness';OUT=ROOT/'out/audio-game'
# Owner decision 2026-11-20: in songs whose sound-effect cache was under 5 KB,
# the large effects evicted each other and were uploaded again on nearly every
# play (a freeze of about three frames and a late effect). Their echo delay
# (EDL, 2 KB of SPC RAM per step, the top of RAM below $FF00) is shortened
# just enough to give the cache at least 8 KB; feedback, volume and FIR stay.
# The freed bytes were echo, which every image starts zeroed.
# OntoGrasstown arrives paged from the source assets with the same layout (cache
# directly below the echo), so it is shortened too; the songs repaged below
# recompute their cache bounds and are never listed here.
SHORTER_ECHO={'Gestation':3,'BalrogTheme':4,'Pulse':4,'ScorchingBack':4,'OntoGrasstown':12,'Gravity':12}
REPAGED=('Oppression','LastBattle','RunningHell')
# Owner decision 2026-12-31: 96 instead of 128 ms of echo. Running Hell had no
# memory left for effects; they took the piano's buffer and were cut short.
REPAGED_ECHO={'RunningHell':6}
def shorten_echo(image,record,apu):
    edl=SHORTER_ECHO.get(record['name'])
    if edl is None or record.get('music_stream'):return
    assert record['name'] not in REPAGED
    paging=record.get('paging')
    if paging:assert not paging.get('music_stream') and paging['spc_bytes']['echo']==image[apu['module_base']+21]*2048,record['name']
    at=apu['module_base']+21;old=image[at]
    assert 0<edl<old<=15,(record['name'],old,edl)
    old_top=0xff00-old*2048;new_top=0xff00-edl*2048
    assert record['cache_end']==old_top-16,(record['name'],record['cache_end'],old_top)
    assert not any(image[old_top:0xff00]),('echo region must start zeroed',record['name'])
    image[at]=edl;record['cache_end']=new_top-16
    if paging:paging['spc_bytes']['echo']=edl*2048
    record['echo_shortened']=dict(edl_before=old,edl_after=edl,cache_bytes=record['cache_end']-record['cache_start'])
VIRTUAL_SOURCES=False
COMPACT_LAYOUT=None
WLA=ROOT.parent/'reference/wla-build/binaries'
def sha(body):return hashlib.sha256(body).hexdigest()
def run(args):subprocess.run(list(map(str,args)),check=True)

def assets(include_bonus=False,*,virtual_sources=False):
    manifest=copy.deepcopy(json.loads((SOURCE/'assets.json').read_text()))
    if COMPACT_LAYOUT is not None:manifest['compact_layout']=dict(COMPACT_LAYOUT)
    assert manifest.get('gaussian_policy')==POLICY, 'regenerate all harness assets with Gaussian compensation'
    assert manifest.get('converter_sha256')==sha((ROOT/'tools/smconv-faithful/smconv').read_bytes()), 'stale music converter provenance'
    assert sha((SOURCE/'cave-story-audio-test.sfc').read_bytes())==manifest['rom_sha256']
    apu,blob=build_spc();manifest['apu']=apu
    from safe_audio_layout import TrackedPool
    pool=TrackedPool();pool.base=0x420000;descriptors=[];resident_plans=[];resident_fills={}
    bonus_pool=TrackedPool();bonus_pool.base=0xf80000
    if include_bonus:
        from bonus_tracks import append
        append(manifest,apu,OUT)
    pages_blob=bytearray((SOURCE/'pattern-pages.bin').read_bytes())
    for record in manifest['songs']:
        assert record['status']!='blocked'
        image=Path(record['bonus_source']).read_bytes() if record.get('bonus_source') else (SOURCE/f'image-{record["bank"]-192}.bin').read_bytes()
        assert sha(image)==record['image_sha256']
        image=bytearray(image)
        shorten_echo(image,record,apu)
        if record['name'] in REPAGED:
            from page_patterns import prepare as prepare_pages
            image,pages,paging=prepare_pages(ROOT/'res'/(record['name']+'.it'),OUT/'paged',
                reserve_sfx=True,stream_piano=record['name']=='RunningHell')
            paging['label']='GamePage_'+record['name'];paging['rom_pages']=[]
            for page in pages:
                paging['rom_pages'].append(0x7d0000+len(pages_blob));pages_blob+=page
            if paging.get('music_stream'):
                music=paging['music_stream'];music['label']='GameMusic_'+record['name']
                music['rom_base']=0x7d0000+len(pages_blob)
                pages_blob+=(OUT/'paged'/(record['name']+'.music-stream')).read_bytes()
            if record['name'] in REPAGED_ECHO:
                at=apu['module_base']+21;edl=REPAGED_ECHO[record['name']];freed=(image[at]-edl)*2048
                assert freed>0
                image[at]=edl;paging['spc_bytes']['echo']-=freed;paging['spc_bytes']['free']+=freed
            record['paging']=paging;record['status']='paged'
            top=0xff00-paging['spc_bytes']['echo']
            record['cache_start']=(top-paging['spc_bytes']['free']+17)&~1
            record['cache_end']=top-16
        if record.get('music_stream',{}).get('mode')==128:
            from percussion_image import prepare
            directory=OUT/record['name'];directory.mkdir(exist_ok=True)
            for name in ['melody.it','encoded.json','plan.json','percussion.brr-rows','percussion-pool.bin']:
                shutil.copyfile(ROOT/'out/audio-percussion'/record['name']/name,directory/name)
            image,record['music_stream']=prepare(record['name'],apu,directory)
        image[0x400:apu['low_end']]=blob[:apu['low_end']-0x400]
        auxiliary=apu['auxiliary_program']
        image[auxiliary['start']:auxiliary['end']]=bytes.fromhex(auxiliary['data_hex'])
        fill=apu['zero_fill_program']
        image[fill['guard_start']:fill['guard_end']]=bytes.fromhex(fill['guard_hex'])
        image[apu['low_end']:0x1e00]=bytes([0xa5])*(0x1e00-apu['low_end'])
        image[0xff00:0xffde]=bytes(0xde)
        image[0xff00:apu['high_end']]=blob[0xff00-0x400:apu['high_end']-0x400]
        configure_music(image,record,apu)
        companions=image[0x1e00+0x26d]
        owners=sum(1<<i for i in range(8) if image[0x1e00+0x26e+i]!=255)
        music=record.get('music_stream') or record.get('paging',{}).get('music_stream')
        if music and music.get('mode')==128:
            assert image[0x1e15]==0,('zero-fill overlay requires disabled echo',record['name'])
            image[fill['start']:fill['end']]=bytes.fromhex(fill['data_hex'])
        protected=(0x80 if music.get('mode')==128 else 1) if music else 0
        allowed=255&~(companions|owners|protected)
        assert allowed,('no safe mono music voice to borrow',record['name'])
        image[apu['symbols']['GameAllowedMask']]=allowed
        loop_dirs=apu['symbols']['GameLoopDirs']
        image[loop_dirs:loop_dirs+8]=bytes(8)
        image[apu['symbols']['GameDesiredEcho']]=image[0x1e00+0x1f]
        assert not record.get('music_stream',{}).get('resident_rows'), 'game command 22 is unsupported'
        directories=set()
        from itfile import ITFile
        module=ITFile(ROOT/'res'/(record['name']+'.it')) if record['name']!='SFX ONLY' else ITFile(SOURCE/'solo.it')
        fast_pitch=module.sample_count<=16
        image[apu['symbols']['GameFastPitch']]=int(fast_pitch)
        if fast_pitch:
            for i,value in enumerate(apu['pitch_mid_anchors']):
                image[0x1ff8+i]=value&255;image[0x2038+i]=value>>8
        record['fast_pitch_anchors']=fast_pitch
        for i in range(module.sample_count):
            meta=image[0x1fe8+i]+256*image[0x2028+i]
            directories.add(image[meta+4])
            if image[meta+8]<64:directories.add(image[meta+8])
            for j in range(image[meta+9]):
                if image[meta+11+j*4]<64:directories.add(image[meta+11+j*4])
        for directory in directories:
            address=int.from_bytes(image[0x200+directory*4:0x202+directory*4],'little')
            while not image[address]&1:address+=9;assert address<0xff00
            if image[address]&2:image[loop_dirs+directory//8]|=1<<(directory%8)
        record['game_sfx_allowed_mask']=allowed
        capacity=record['cache_end']-record['cache_start']
        half=next((n for n in [1008,504,252,126] if 4*n<=capacity),0)
        ring=[record['cache_start']+i*half for i in range(4)]
        record['sfx_half_bytes']=half
        record['sfx_ring_slots']=4
        record['sfx_ring']=ring
        image[apu['symbols']['GameFXPeriod']]=half*2//63
        struct.pack_into('<4H',image,apu['symbols']['GameFXRing'],
                         *(ring[i] for i in [1,2,3,0]))
        echo_start=0xff00-max(256,image[apu['module_base']+21]*2048)
        assert image[apu['symbols']['GameEchoInitialized']]==1
        if music and music.get('mode')==128:
            assert echo_start==0xfe00 and not any(image[echo_start:fill['start']]) and not any(image[fill['end']:0xff00])
            assert image[fill['start']:fill['end']]==bytes.fromhex(fill['data_hex'])
        else:assert not any(image[echo_start:0xff00]),('initial echo must be zero',record['name'])
        record['echo_initialization']=dict(start=echo_start,end=0xff00,
            bytes=0xff00-echo_start,first_start='use full-image zero initialization',
            restart='clear echo normally',marker=apu['symbols']['GameEchoInitialized'])
        if music and music.get('mode')==128:
            record['echo_initialization'].update(end=0xfe04,bytes=4,allocated_bytes=256,
                reserved_code=[fill['start'],fill['end']],restart='clear the four EDL0 echo bytes; retain disabled-page fill code')
        (OUT/f'image-{record["bank"]-192}.bin').write_bytes(image)
        record['image_sha256']=sha(image)
        rebuilt=bytearray([0xa5])*65536;parts=[]
        for kind,target,body in image_segments(image,record,manifest['apu'],skip_unowned_cache=True):
            address=body[0] if kind else pool.add(body)
            recovered=bytes([address])*len(body) if kind else pool.data[address-pool.base:address-pool.base+len(body)]
            rebuilt[target:target+len(body)]=recovered;parts.append((kind,address,len(body),target))
        lo,hi=record['cache_start'],record['cache_end']
        assert rebuilt[0x200:lo]==image[0x200:lo] and rebuilt[hi:0xffde]==image[hi:0xffde]
        assert rebuilt[fill['guard_start']:fill['guard_end']]==image[fill['guard_start']:fill['guard_end']]
        assert rebuilt[lo:hi]==bytes([0xa5])*(hi-lo),'loader touched unowned cache'
        record['initialization_omitted_ranges']=[[lo,hi]]
        record['initialization_omitted_bytes']=hi-lo
        record['initialized_image_bytes']=0xffde-0x200-(hi-lo)+fill['guard_end']-fill['guard_start']
        if apu.get('resident_start'):
            from resident_plan import pack as pack_resident
            resident_plans.append(pack_resident(image,record,apu,parts,pool,resident_fills))
        descriptor=bytearray([len(parts)])
        for kind,address,size,target in parts:
            descriptor+=bytes([kind,address&255,address>>8&255,address>>16])+struct.pack('<HH',size,target)
        descriptors.append(pool.add(descriptor))
    for effect in manifest['effects']:
        body=(ROOT/'out/audio-sfx-measure'/('%02x.brr'%effect['id'])).read_bytes()
        assert body[-9]&3==1 and all(body[i]&3==0 for i in range(0,len(body)-9,9)),'shared SFX directory requires nonlooping samples'
        effect['address']=pool.add(body)
    for record in manifest['songs']:
        music=record.get('music_stream')
        if music:
            data=Path(music['pool_file']).read_bytes();size=music['half_bytes']
            storage=bonus_pool if record.get('bonus_source') else pool
            pointers={o:storage.add(data[o:o+size]) for o in sorted(set(music['offsets']))}
            music['rom_rows']=[pointers[o] for o in music['offsets']]
        page=record.get('paging')
        if page:
            page['rom_pages']=[0x7d0000+(p&65535) for p in page['rom_pages']]
            if page.get('music_stream'):page['music_stream']['rom_base']=0x7d0000+(page['music_stream']['rom_base']&65535)
    assert len(pool.data)<=0x3b0000,'audio pool reaches the reserved pattern bank'
    (OUT/'pool.bin').write_bytes(pool.data)
    assert len(bonus_pool.data)<=0x7ffff,'bonus music exceeds its reserved ROM region'
    (OUT/'bonus-pool.bin').write_bytes(bonus_pool.data)
    assert len(pages_blob)<=65536,'pattern and piano pages exceed their bank'
    (OUT/'pages.bin').write_bytes(pages_blob)
    if apu.get('resident_start'):
        from safe_audio_layout import relocate
        relocate(manifest,pool,pages_blob,descriptors,resident_plans,resident_fills,OUT,
                 virtual_sources=virtual_sources,bonus_pool=bonus_pool)
    tables=['SongTable:'];entries=[]
    for r in manifest['songs']:
        # No title (GAME_SONG_RECORD_16): the nine fields at offsets 23..31, padded to 16.
        tables+=['.DB '+str(r['bank']),
                 '.DW '+str(r['cache_start'])+','+str(r['cache_end']),'.DB '+str(r['free_mask']),
                 '.DW '+r['paging']['label'] if r.get('paging') else '.DW 0', '.DB 1' if r.get('paging') else '.DB 0',
                 '.DB 0,0,0,0,0,0,0']
    tables+=['GameSfxHalfTable:','.DW '+','.join(str(r['sfx_half_bytes']) for r in manifest['songs']),'EffectTable:']
    for r in manifest['effects']:
        tables+=['.DB '+','.join(str(r['address']>>s&255) for s in (0,8,16)),'.DW '+str(r['size']),'.DB '+str(r['id'])+','+str(r['checksum'])+',0']
    tables+=['GameEffectIds:','.DB '+','.join(str(r['id']) for r in manifest['effects']),'PackedSongTable:']
    for p in descriptors:tables+=['.DB '+','.join(str(p>>s&255) for s in (0,8,16))]
    tables+=['MusicTable:']
    music_of=lambda r:r.get('music_stream') or r.get('paging',{}).get('music_stream')
    for r in manifest['songs']:
        m=music_of(r);tables+=['.DW '+m['label'] if m else '.DW 0']
    for r in manifest['songs']:
        m=music_of(r)
        if m:
            tables += [m['label']+':','.DW '+','.join(map(str,m['ring']+[0]*(8-len(m['ring'])))),
                       '.DB '+','.join(map(str,[m.get('mode',1),m.get('burst_blocks',30),m.get('bursts',1)])),
                       '.DW '+','.join(map(str,[m['chunk_count'],m['loop_chunk'],m['half_bytes']])),
                       '.DW '+m['label']+'_entries','.DB $41','.DB 0','.DW 0']
            entries += [m['label']+'_entries:']
            for i in range(m['chunk_count']):
                p=m['rom_rows'][i] if 'rom_rows' in m else m['rom_base']+i*m['half_bytes']
                entries+=['.DB '+','.join(str(p>>s&255) for s in (0,8,16))]
        p=r.get('paging')
        if p:
            tables += [p['label']+':','.DW '+','.join(map(str,p['slots']+[p['capacity']])),'.DB 0,0',
                       '.DB '+','.join(map(str,p['orders'])),'.DB '+','.join(map(str,p['next_orders']))]
            for address,size in zip(p['rom_pages'],p['page_sizes']):
                tables+=['.DB '+','.join(str(address>>s&255) for s in (0,8,16)),'.DW '+str(size)]
    (OUT/'tables.inc').write_text('\n'.join(tables)+'\n');(OUT/'entries.inc').write_text('\n'.join(entries)+'\n')
    sizes=[0]*256
    for effect in manifest['effects']:sizes[effect['id']]=effect['size']
    (OUT/'effect_sizes.h').write_text('#include <stdint.h>\nstatic const uint16_t cs_effect_sizes[256]={'+','.join(map(str,sizes))+'};\n')
    with (OUT/'effect_sizes.h').open('a')as f:f.write('#define CS_RESIDENT_AUDIO '+str(int(bool(apu.get('resident_start'))))+'\n')
    if resident_plans:
        from resident_plan import header as resident_header
        resident_header(apu,manifest['songs'],resident_plans,resident_fills,OUT,
                        source_map=manifest.get('audio_source_map'))
    addresses=[0]*256
    for effect in manifest['effects']:addresses[effect['id']]=effect['address']
    with (OUT/'effect_sizes.h').open('a') as f:
        f.write('#define CS_AUDIO_SONG_COUNT '+str(len(manifest['songs']))+'\n#define CS_AUDIO_SOLO_INDEX '+str(next(i for i,r in enumerate(manifest['songs']) if r['name']=='SFX ONLY'))+'\n')
        f.write('static const uint32_t cs_effect_addresses[256]={'+','.join(map(str,addresses))+'};\n')
        f.write('static const uint8_t cs_music_streaming[CS_AUDIO_SONG_COUNT]={'+','.join(str(int(bool(r.get('music_stream') or r.get('paging',{}).get('music_stream')))) for r in manifest['songs'])+'};\n')
        f.write('static const uint16_t cs_sfx_stream_bytes[CS_AUDIO_SONG_COUNT]={'+','.join(str(4*r['sfx_half_bytes']) for r in manifest['songs'])+'};\n')
        f.write('static const uint16_t cs_sfx_stream_base[CS_AUDIO_SONG_COUNT]={'+','.join(str(r['sfx_ring'][0]) for r in manifest['songs'])+'};\n')
    manifest['game_layout']=dict(root_bank=0xc0,near_bank=1,near_mirror=0x418000,entries_bank=0x41,pool_base=pool.base,pool_bytes=len(pool.data),pages_base=0x7d0000,
                                 context_start=0x200,context_end=0x300,mailbox=0x2c0,diagnostics=0x2a0,music_cache=0x7e0280)
    if include_bonus:
        manifest['game_layout'].update(bonus_pool_base=bonus_pool.base,bonus_pool_bytes=len(bonus_pool.data),bonus_pool_capacity=0x7ffff)
    return manifest

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--runtime-only',action='store_true');parser.add_argument('--bonus-tracks',action='store_true');args=parser.parse_args()
    OUT.mkdir(exist_ok=True)
    if args.runtime_only:
        pending=OUT/'pending-assets.json'
        manifest=json.loads((pending if pending.exists() else OUT/'assets.json').read_text())
        assert 'apu'in manifest,'asset generation is incomplete; run a full audio build first'
        assert manifest['apu']['binary_sha256']==sha((OUT/'spc.bin').read_bytes())
        pending.write_text(json.dumps(manifest,indent=2)+'\n')
    else:
        # Mark the package incomplete before touching any generated file.
        # An exception in assets() must not leave an apparently usable old
        # manifest, even when its older opaque artifacts still match.
        (OUT/'pending-assets.json').write_text(json.dumps(dict(status='building-assets'))+'\n')
        manifest=assets(include_bonus=args.bonus_tracks,virtual_sources=VIRTUAL_SOURCES)
        (OUT/'pending-assets.json').write_text(json.dumps(manifest,indent=2)+'\n')
    if manifest.get('safe_audio_layout'):
        from music_delta_table import build as build_delta
        build_delta(manifest,OUT)
    from build_song_receiver import build as build_receiver
    receiver=build_receiver()
    song_source=(ROOT/'audio/game/cooperative_song.inc').read_text()
    song_source+='\nSongAllowedMasks:\n.DB '+','.join(str(r['game_sfx_allowed_mask'])for r in manifest['songs'])+'\n'
    song_source+='SongReceiverCode:\n.INCBIN "'+str(OUT/'song-receiver.bin')+'"\nSongReceiverCodeEnd:\n'
    original=(ROOT/'audio/testrom/main.asm').read_text()
    declarations=original[original.index('.ENUM $0000'):original.index('.BANK 0 SLOT 0')]
    # sfx_cache.c reads these by fixed address (D=$0200): pin their layout.
    def enum_offsets(text,start):
        block=text[text.index('.ENUM '+start):];block=block[:block.index('.ENDE')]
        offsets,at={},int(start[1:],16)
        for name,kind,count in re.findall(r'(?m)^(\w+) (DS[BW]) (\d+)',block):
            offsets[name]=at;at+=int(count)*(2 if kind=='DSW' else 1)
        return offsets
    pinned=enum_offsets(declarations,'$0000')
    pinned.update(enum_offsets((ROOT/'audio/game/cooperative_stream.inc').read_text(),'$00F8'))
    for name,address in dict(mode=0x24,stream_active=0x2b,stream_generation=0x2d,fx_work=0xff).items():
        assert pinned[name]==address,(name,hex(pinned[name]),'moved: update sfx_cache.c')
    declarations=declarations.replace('$7E3000','$7E0280')
    declarations=declarations.replace('.ENDE','fx_ptr DSB 3\nfx_upload DSB 1\nfx_unused DSB 1\nfx_ring_base DSB 2\nfx_service_budget DSB 1\n.ENDE',1)
    declarations+='\n.DEFINE fx_half_bytes draw_cursor\n'
    core=original[original.index('Send:\n'):original.index('SelfTest:\n')]
    from game_stream_source import adapt
    core=adapt(core)
    old='_runtime_wait:\n  lda $2142\n  and #$20\n  bne _runtime_ready\n'
    assert core.count(old)==1
    core=core.replace(old,'''_runtime_wait:
  ; IPL keeps output PORT1 nonzero until main clears PORT0 then PORT1.
  ; Do not confuse a stale IPL byte with the new boot-ready signature.
  lda $2141
  bne _game_boot_not_ready
  lda $2140
  cmp #$C7
  beq _runtime_ready
_game_boot_not_ready:
''',1)
    begin=core.index('PageService:\n');end=core.index('EffectRecord:\n',begin)
    core=core[:begin]+core[end:]
    core=core.replace('PageInit:\n','PageInit:\n  stz.w page_work\n  stz.w page_turn\n  stz.w page_fault\n',1)
    old='  cmp #2\n  bne _stream_running\n  jsr GetBusy\n'
    assert core.count(old)==1
    core=core.replace(old,'  cmp #2\n  bne _stream_running\n  jmp ControlStreamBusy\n')
    old='_game_stream_prefill_done:\n  stz stream_half\n'
    assert core.count(old)==1
    core=core.replace(old,old+'  lda stream_queue\n  beq +\n  jmp ControlStreamStart\n+:\n')
    for record in manifest['songs']:
        if record.get('paging'):
            assert all(n>0 and n%9==0 for n in record['paging']['page_sizes'])
    music_source=(ROOT/'audio/testrom/music_stream.inc').read_text()
    music_source=music_source.replace('  cmp #256\n  bcc _music_burst_count_ready\n  lda #255','  cmp #65\n  bcc _music_burst_count_ready\n  lda #64',1)
    needle='  cpy temporary\n  bcc _music_upload_triple\n'
    assert music_source.count(needle)==1
    music_source=music_source.replace(needle,needle+'  jsr GameFXUrgent\n  bcc +\n  jmp _music_fill_return\n+:\n')
    # The test ROM stops the song when a piece comes too late. In the game
    # that is a short repeat of old sound: count it at $02B9 and catch up.
    for check,code in (('  cmp music_backlog_limit\n  bcc _music_single_boundary\n',1),('  cmp music_deadline\n  bcc _music_restart\n',4)):
        fatal=check+'  lda #%d\n  sta $1F19\n  jmp MusicFailure\n'%code
        assert music_source.count(fatal)==1
        music_source=music_source.replace(fatal,check+'  inc $1F19\n')
    music_source=music_source.replace('_music_real_failure:\n','_music_real_failure:\n  stz stream_active\n',1)
    from cooperative_music import adapt as adapt_music
    music_source=adapt_music(music_source)
    extra=music_source
    if manifest.get('safe_audio_layout'):
        delta_source=(ROOT/'audio/game/music_delta.inc').read_text()
        delta_base=manifest['music_delta_table']['base'];assert delta_base&65535==0x8000
        delta_source=delta_source.replace('$6F8000','$%06X'%delta_base).replace('#$6F','#$%02X'%(delta_base>>16))
        extra+=delta_source
    else:extra+='MusicDeltaRange:\n  sec\n  rts\n'
    extra+=(ROOT/'audio/testrom/load_packed.inc').read_text()
    # Existing low-WRAM ownership is $0200..$0308. Never use the native
    # hardware stack ($1800..$1FFF) for the standalone harness's diagnostics.
    relocate=lambda text:re.sub(r'\$1[Ff]([0-9a-fA-F]{2})',lambda m:'$%04X'%(0x2a0+int(m[1],16)),text)
    config=(SOURCE/'config.inc').read_text()
    config=re.sub(r'(?m)^(\.DEFINE SONG_COUNT )\d+$',lambda m:m[1]+str(len(manifest['songs'])-1),config)
    config=re.sub(r'(?m)^(\.DEFINE SOLO_INDEX )\d+$',lambda m:m[1]+str(next(i for i,r in enumerate(manifest['songs']) if r['name']=='SFX ONLY')),config)
    for key,symbol in dict(APU_TICKS='ForkTickCounterLow',APU_SFX_MASK='sfx_mask',APU_STREAM_MASK='HarnessStreamMask',APU_STREAM_GENERATION='HarnessStreamGeneration',APU_STREAM_FINAL='HarnessStreamFinalGeneration',APU_MUSIC_TRIGGER='HarnessMusicTrigger').items():
        config=re.sub(r'(?m)^(\.DEFINE '+key+r' )\d+$',lambda m:m[1]+str(manifest['apu']['symbols'][symbol]),config)
    config+='\n.DEFINE GAME_ALLOWED_MASK '+str(manifest['apu']['symbols']['GameAllowedMask'])+'\n'
    # Game song records carry no title (the runtime never reads it): 16 bytes,
    # SongRecord rebased by -23 so the field offsets 23..31 are unchanged.
    config+='\n.DEFINE GAME_SONG_RECORD_16\n'
    config+='\n.DEFINE APU_RESIDENT_FLAG '+str(manifest['apu']['symbols']['stream_size'])+'\n'
    for key,symbol in [('MASK','GameFXMask'),('GENERATION','GameFXGeneration'),('FINAL','GameFXFinal')]:
        config+='\n.DEFINE APU_FX_'+key+' '+str(manifest['apu']['symbols'][symbol])+'\n'
    source='''.MEMORYMAP
 DEFAULTSLOT 0
 SLOTSIZE $10000
 SLOT 0 $0000
.ENDME
.ROMBANKMAP
 BANKSTOTAL 1
 BANKSIZE $10000
 BANKS 1
.ENDRO
.EMPTYFILL $FF
'''+config+relocate(declarations)+'''.BANK 0 SLOT 0
.ORG $0000
.SECTION "GAME_ENTRIES" FORCE
'''+(OUT/'entries.inc').read_text()+'''.ENDS
.ORG $8000
.SECTION "GAME_AUDIO" FORCE
'''+(ROOT/'audio/game/bridge.asm').read_text()+(ROOT/'audio/game/async_io.inc').read_text()+(ROOT/'audio/game/scanline_stream.inc').read_text()+(ROOT/'audio/game/cooperative_stream.inc').read_text()+(ROOT/'audio/game/cooperative_jobs.inc').read_text()+(ROOT/'audio/game/cooperative_pages.inc').read_text()+(ROOT/'audio/game/cooperative_control.inc').read_text()+(ROOT/'audio/game/cooperative_start.inc').read_text()+(ROOT/'audio/game/audio_irq.inc').read_text()+song_source+relocate(core+extra)+(OUT/'tables.inc').read_text()+'.ENDS\n'
    at=source.rfind('.ENDS\n')
    assert at>=0
    source=source[:at]+(ROOT/'audio/game/zero_music.inc').read_text()+'\n'+source[at:]
    if manifest.get('audio_source_map'):
        from virtual_audio_runtime import adapt as adapt_virtual
        source=adapt_virtual(source,ROOT,OUT)
    path=OUT/'runtime.asm';path.write_text(source)
    run([WLA/'wla-65816','-o',OUT/'runtime.o',path]);(OUT/'runtime.link').write_text('[objects]\n'+str(OUT/'runtime.o')+'\n')
    run([WLA/'wlalink','-r','-S',OUT/'runtime.link',OUT/'runtime.bin'])
    if manifest.get('audio_source_map'):
        manifest['audio_source_map']['runtime_status']='sender-assembled; not-execution-qualified'
    data=(OUT/'runtime.bin').read_bytes();assert len(data)==65536
    symbols={name:int(at,16) for at,name in re.findall(r'00:([0-9a-fA-F]+) (\S+)',(OUT/'runtime.sym').read_text())}
    safe=manifest.get('safe_audio_layout')
    code_limit=safe['code_capacity'] if safe else 0x8000
    entries_limit=safe['entries_capacity'] if safe else 0x8000
    assert data[entries_limit:0x8000]==bytes([255])*(0x8000-entries_limit),'audio entries exceed safe reservation'
    assert data[0x8000+code_limit:]==bytes([255])*(0x8000-code_limit),'audio code exceeds safe reservation'
    if manifest.get('compact_layout'):
        section_text=(OUT/'runtime.sym').read_text().split('[sections]')[1]
        used={name:int(size,16)for size,name in re.findall(r'^\S+ \S+ \S+ ([0-9a-fA-F]+) (GAME_ENTRIES|GAME_AUDIO)$',section_text,re.M)}
        assert set(used)=={'GAME_ENTRIES','GAME_AUDIO'}
        assert used['GAME_ENTRIES']<=entries_limit and used['GAME_AUDIO']<=code_limit
        assert set(data[used['GAME_ENTRIES']:entries_limit])<={255}
        assert set(data[0x8000+used['GAME_AUDIO']:0x8000+code_limit])<={255}
        entries_limit=used['GAME_ENTRIES'];code_limit=used['GAME_AUDIO']
        manifest['compact_layout']['linked_audio_section_bytes']=used
    (OUT/'entries.bin').write_bytes(data[:entries_limit]);(OUT/'code.bin').write_bytes(data[0x8000:0x8000+code_limit])
    lines=[]
    sections=[('entries','entries.bin'),('code','code.bin'),('near','code.bin')]
    sections += [(r['name'],r['file']) for r in safe['regions']] if safe else [('pool','pool.bin'),('pages','pages.bin')]
    for name,file in sections:
        lines += [f'.section .gameaudio.{name},"a",@progbits',f'.incbin "{OUT/file}"']
    if manifest.get('bonus_tracks') and not manifest.get('audio_source_map'):
        lines += ['.section .gameaudio.bonus,"a",@progbits',f'.incbin "{OUT/"bonus-pool.bin"}"']
    for name,at in symbols.items():
        if name.startswith('cs_audio_'):lines += ['.globl '+name,'.type '+name+',@function','.set '+name+', '+str(0xc00000|at)]
    (OUT/'audio.S').write_text('\n'.join(lines)+'\n')
    manifest['game_layout']['context_end']=0x309
    manifest['song_loading']=dict(receiver=receiver,phase=0x298,target=0x299,epoch=0x29a,requested=0x29e,notice=0x29f,
        policy='Packet-gap cancellation, acknowledged IPL bootstrap, transient stack-free scatter receiver; exact owned fill spans and literal triples; unowned cache is initialized only by complete SFX uploads; publish budget only after runtime/volume ACK. Incoming SFX remain queued during loading.')
    manifest['runtime_scheduling']=dict(poll_ack_budget=32,idle_poll_ack_budget=8,page_packet_bytes=126,page_state_start=0x300,page_state_end=0x307,service_defer=0x307,compiler_frames_start=0x309,irq=dict(scanlines=[32,64,96,128,160,192],borrowed_sfx_interval=24,borrowed_sfx_last_scanline=192,ack_budget=24,last_visible_ack_budget=8,song_ack_budget=12,lock=0x308,completion=0x27e,scanline_shadow=0x27f),queued_control_owners=dict(play=7,busy=8,stream_busy=9,stream_final=10,stream_start=11,stop_voice=12),policy='Acknowledged data and control steps share one port lease. Timer IRQ saves all registers and only services assembly audio, with no C/SDK/DMA/PPU work. Foreground audio entry/cache updates retain the lock. IRQ completion latches release the bus before C bookkeeping. Pattern pages publish atomically; faults stay visible until explicit song initialization.')
    manifest['runtime_scheduling']['queued_control_owners'].update(volume=13,stop_music=14,word=15)
    manifest['runtime_scheduling'].update(idle_poll_ack_budget=64,idle_poll_deadline_scanline=208,
        idle_poll_beam_bits=9,idle_vblank_ack_budget=8,idle_poll_policy='Visible ready-ACK batch yields on an unready response or scanline208. Foreground VBlank checkpoints retain the original8-step cap; timer IRQ stays visible-only.')
    manifest['runtime_scheduling']['zero_fill']=dict(command=28,header=192,max_blocks=84,
        foreground_blocks=27,channel_checkpoint_blocks=2,aio_flag=64,spc_state=3,
        conditional_code=manifest['apu']['zero_fill_program'],extra_sample_ram_bytes=0,
        policy='Exact C0 plus eight zero bytes per BRR block. ACK after completion; tracker continues between bounded fills. Code uses only the disabled EDL0 bus echo page.')
    manifest['runtime_scheduling']['irq']['song_literal_ack_budget']=20
    manifest['runtime_scheduling']['irq'].update(ack_budget=48,late_ack_budgets=[],
        beam_aware=True,visible_cutoff=193,locked_interval=64,deadline_byte=0x2bb,deadline_guard_scanlines=6,irq_ack_probe_polls=16,deadline_check_ack_interval=2,chain_internal_packet_steps=True,wire_packet_bytes=756,
        policy='Counter latch serialized with foreground; schedule from actual beam and stop on its deadline. Six-line return/probe reserve; two-ACK groups with bounded 16-poll IRQ probes; no VBlank pumping.')
    manifest['runtime_scheduling']['irq'].update(scanlines=list(range(16,209,16)),
        visible_cutoff=209,locked_interval=16,borrowed_sfx_last_scanline=208,
        dictionary_compare_guard_scanlines=9,foreground_deadline_preserved=True)
    manifest['song_loading']['literal_pump']='Ready ACKs retire directly in a bounded loop; exact tails use the checked path; segment transitions yield before scatter work.'
    manifest['runtime_scheduling']['word_job']=dict(owner=15,completion=15,bytes=2,
        value_field='effect_size',target_field='target',ram_range=[0x200,0xffde],
        admitted_low_addresses=[manifest['apu']['symbols']['stream_size'],0xf1,0xf2],
        resident_start_flag_supported=bool(manifest['apu'].get('resident_start')))
    cpu_sources=['audio/testrom/main.asm','audio/testrom/music_stream.inc',
        'audio/testrom/load_packed.inc','audio/game/bridge.asm','audio/game/song_receiver.asm']
    cpu_sources += [p.relative_to(ROOT).as_posix() for p in sorted((ROOT/'audio/game').glob('*.inc'))]
    cpu_sources += ['tools/audio/'+name+'.py' for name in ['build_game_audio',
        'build_resident_audio','game_stream_source','cooperative_music','build_song_receiver','safe_audio_layout','music_delta_table','audio_source_map','virtual_audio_runtime','raw_source_overlap','resident_plan','pack_harness']]
    manifest['cpu_source_inputs']={name:sha((ROOT/name).read_bytes()) for name in cpu_sources}
    manifest.update(status='relocated-not-execution-validated',cpu_symbols=symbols,
                    artifacts={name:sha((OUT/name).read_bytes()) for name in ['entries.bin','code.bin','pool.bin','pages.bin']})
    if safe:
        for r in safe['regions']:manifest['artifacts'][r['file']]=sha((OUT/r['file']).read_bytes())
    if manifest.get('bonus_tracks'):manifest['artifacts']['bonus-pool.bin']=sha((OUT/'bonus-pool.bin').read_bytes())
    (OUT/'assets.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (OUT/'pending-assets.json').unlink(missing_ok=True)
    print('Relocated audio:',len((OUT/'pool.bin').read_bytes()),'pool bytes; ABI entries',sum(n.startswith('cs_audio_') for n in symbols),flush=True)
if __name__=='__main__':main()
