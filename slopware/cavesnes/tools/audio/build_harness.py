"""Build the standalone sound-engine harness; all outputs stay on G:."""
from pathlib import Path
import argparse,json,re,subprocess,hashlib,struct,sys,os
from gaussian_policy import POLICY
ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'out/audio-harness'
WLA=ROOT.parent/'reference/wla-build/binaries'

def run(args,**kwargs):subprocess.run(list(map(str,args)),check=True,**kwargs)
def sha(data):return hashlib.sha256(data).hexdigest()

def music_of(record):return record.get('music_stream') or record.get('paging',{}).get('music_stream')

def configure_music(image,record,apu):
    music=music_of(record)
    if not music:return
    s=apu['symbols'];mode=music.get('mode',1)
    image[s['HarnessMusicEnabled']]=mode
    image[s['HarnessMusicBurstBlocks']]=music.get('burst_blocks',30)
    struct.pack_into('<H',image,s['HarnessCopyBlocks'],music.get('burst_blocks',30))
    struct.pack_into('<8H',image,s['HarnessMusicRing'],*(music['ring']+[0]*(8-len(music['ring']))))
    struct.pack_into('<H',image,s['HarnessMusicFirstLoop'],music.get('attack_tail',music['ring'][1]))
    if mode==128:
        overlay=music['overlay_address'];at=s['HarnessBusEntry']
        image[at:at+3]=bytes([0x5f,overlay&255,overlay>>8])

def fast_transfer_source():
    lines=['HarnessBRRTransfer:',
           ' mov a, SPC_PORT2','HarnessBRRTransferCount:',' bne HarnessBurstNonzero',' jmp !HarnessBadBurst',
           'HarnessBurstNonzero:',
           ' mov stream_a, a',' mov a, xfer_address',' mov y, xfer_address+1']
    for i in range(9):
        lines+=[' mov !HarnessStore'+str(i)+'+1, a',' mov !HarnessStore'+str(i)+'+2, y']
        if i!=8:lines+=[' inc a',' bne HarnessAddress'+str(i),' inc y','HarnessAddress'+str(i)+':']
    lines+=[' mov x, comms_v',' mov SPC_PORT1, x',' mov y, #0',' mov m6+1, #0',' mov m2, #8',
            'HarnessBRRPacket:']
    for group in range(3):
        lines+=['HarnessWaitTriple'+str(group)+':',' cmp x, SPC_PORT1',
                ' bne HarnessTripleReady'+str(group),' inc m6+1',
                ' bne HarnessWaitTriple'+str(group),' call !HarnessTransferMusic',' call !SFX_Update',
                ' bra HarnessWaitTriple'+str(group),'HarnessTripleReady'+str(group)+':',' mov x, SPC_PORT1']
        for j,port in enumerate([0,2,3]):
            i=group*3+j
            lines+=[' mov a, SPC_PORT'+str(port),'HarnessStore'+str(i)+':',' mov !$8000+y, a']
        lines+=[' mov SPC_PORT1, x']
    lines+=[' mov a, y',' clrc',' adc a, #9',' mov y, a',' bcc HarnessNoAddressWrap',
            ' inc xfer_address+1']
    for i in range(9):lines+=[' inc !HarnessStore'+str(i)+'+2']
    # Service boundaries after eight complete BRR blocks, plus a bounded wait
    # watchdog. Polling the full SFX routine for every three-byte handshake
    # consumed the music player's remaining cycles at high sample pitches.
    lines+=['HarnessNoAddressWrap:',' dbnz m2, HarnessSkipBlockPoll',
            ' call !HarnessTransferMusic',' call !SFX_Update',' mov m2, #8',
            'HarnessSkipBlockPoll:',' dec stream_a',' beq HarnessBRRComplete',
            ' jmp !HarnessBRRPacket','HarnessBRRComplete:',' mov m0, y',' clrc',
            ' adc xfer_address, m0',' adc xfer_address+1, #0',
            ' mov comms_v, x',' jmp !CommandRet','HarnessBadBurst:',
            ' or STATUS, #$10',' jmp !CommandRet']
    lines+=['HarnessPublishPattern:',
            ' mov y, #0',' mov a, SPC_PORT2',' mov [xfer_address]+y, a',
            ' mov y, #64',' mov a, SPC_PORT3',' mov [xfer_address]+y, a',' jmp !CommandRet']
    # The CPU waits for the next acknowledgement while complete music ticks
    # run. Preserve transfer counters and addressing registers, and never
    # dispatch another CPU command from this nested service point.
    lines+=['HarnessTransferMusic:',' mov a, mod_active',' beq HarnessTransferMusicDone',
            ' mov a, SPC_COUNTER0',' beq HarnessTransferMusicDone',
            ' mov !HarnessTransferPendingTicks, a',' push x',' push y',
            ' mov a, m2',' push a',' mov a, m6',' push a',' mov a, m6+1',' push a',
            'HarnessTransferTick:',' call !ForkNextTimer',' call !Module_OnTick',
            ' dec !HarnessTransferPendingTicks',' bne HarnessTransferTick',
            ' pop a',' mov m6+1, a',' pop a',' mov m6, a',' pop a',' mov m2, a',
            ' pop y',' pop x','HarnessTransferMusicDone:',' ret',
            'HarnessTransferPendingTicks:',' .DB 0']
    lines+=['HarnessMusicTransfer:',' mov a, SPC_PORT2',' mov xfer_address, a',
            ' mov a, SPC_PORT3',' mov xfer_address+1, a',
            ' mov a, !HarnessMusicBurstBlocks',' jmp !HarnessBRRTransferCount',
            'HarnessMusicBurstBlocks:',' .DB 30',
            'HarnessBusEntry:',' nop',' nop',' ret',
            'HarnessFXFinish:',' mov y, #64','HarnessFXKonLatch:',
            ' dbnz y, HarnessFXKonLatch',' jmp !CommandRet']
    lines+=['HarnessMusicKeyOn:',' push a',' mov a, !HarnessMusicEnabled',' cmp a, #1',' bne HarnessMusicKeyOnDone',
            ' cmp x, #0',' bne HarnessMusicKeyOnDone',' mov a, #0',' mov !HarnessStreamMask, a',
            ' mov a, !HarnessMusicFirstLoop',' mov !$0202, a',
            ' mov a, !HarnessMusicFirstLoop+1',' mov !$0203, a',
            'HarnessMusicKeyOnDone:',' pop a',' ret',
            'HarnessMusicAfterKeyOn:',' push a',' mov a, !HarnessMusicEnabled',' cmp a, #1',' bne HarnessMusicAfterDone',
            ' cmp x, #0',' bne HarnessMusicAfterDone',' push y',' mov y, #64',
            'HarnessMusicKonLatch:',' dbnz y, HarnessMusicKonLatch',' pop y',
            ' mov a, #0',' mov !HarnessStreamGeneration, a',' mov !HarnessMusicPhase, a',
            ' mov a, #1',' mov !HarnessStreamMask, a',
            ' mov a, SPC_DSPA',' push a',' mov SPC_DSPA, #DSP_ENDX',
            ' mov SPC_DSPD, #0',' pop a',' mov SPC_DSPA, a',
            ' inc !HarnessMusicTrigger',' call !HarnessMusicPublish',
            'HarnessMusicAfterDone:',' pop a',' ret',
            'HarnessMusicPublish:',' mov a, !HarnessResponsePending',' bne HarnessMusicPublishDone',
            ' mov a, !HarnessMusicEnabled',' beq HarnessMusicPublishDone',
            ' mov a, !HarnessMusicTrigger',' and a, #7',' xcn a',' asl a',' mov m0, a',
            ' mov a, !HarnessStreamGeneration',' and a, #31',' or a, m0',' mov SPC_PORT0, a',
            'HarnessMusicPublishDone:',' ret',
            'HarnessResponsePending:',' .DB 0',
            'HarnessFlushResponse:',' call !HarnessMusicPublish',' jmp !CommandRet',
            'HarnessMusicEnabled:',' .DB 0','HarnessMusicTrigger:',' .DB 0','HarnessMusicRing:',' .DW 0,0,0,0,0,0,0,0',
            'HarnessMusicFirstLoop:',' .DW 0','HarnessMusicPhase:',' .DB 0']
    return '\n'.join(lines)+'\n'

def build_apu():
    OUT.mkdir(parents=True,exist_ok=True)
    source=(ROOT/'audio/driver/sm_spc.asm').read_text()
    from compact_pitch_table import compact
    source,pitch_decoder,pitch_values=compact(source)
    assert source.count('\n.END\n')==1
    api=(ROOT/'audio/testrom/apu_api.inc').read_text().replace('HarnessHighEnd:','HarnessApiEnd:')
    from spc_cached_copy import assembly as cached_copy_assembly
    from spc_held_audio import assembly as held_audio_assembly
    source=source.replace('\n.END\n','\n'+fast_transfer_source()+pitch_decoder+cached_copy_assembly()+held_audio_assembly()+api+'\nHarnessLowEnd:\n.END\n')
    exports=re.findall(r'^\s*(\w+)\s+dsb\s+',source,re.M)
    source='.DEFINE CAVESNES_HARNESS 1\n'+source
    source+='\n.EXPORT '+', '.join(exports)+'\n'
    (OUT/'harness.asm').write_text(source)
    run([WLA/'wla-spc700','-o',OUT/'harness.o',OUT/'harness.asm'])
    (OUT/'harness.link').write_text('[objects]\n'+str(OUT/'harness.o')+'\n')
    run([WLA/'wlalink','-b','-S',OUT/'harness.link',OUT/'harness.bin'])
    sym=(OUT/'harness.sym').read_text()
    symbols={name:int(addr,16) for addr,name in re.findall(r'00:([0-9a-fA-F]+) (\S+)',sym)}
    symbols.update({name:int(addr,16) for addr,name in re.findall(r'^([0-9a-fA-F]{8}) (\S+)$',sym,re.M) if name in exports})
    module=int(re.search(r'^\.EQU MODULE \$([0-9a-fA-F]+)',source,re.M)[1],16)
    low_end=symbols['HarnessLowEnd'];high_end=0xff00
    assert low_end<=module,('harness overlaps module',hex(low_end),hex(module))
    assert high_end<=0xffde,('harness overlaps BRK vector',hex(high_end))
    blob=(OUT/'harness.bin').read_bytes()
    assert len(blob)>=low_end-0x400
    result=dict(module_base=module,low_end=low_end,high_end=high_end,symbols=symbols,
                binary_sha256=sha(blob),api_source_sha256=sha((ROOT/'audio/testrom/apu_api.inc').read_bytes()),
                builder_source_sha256=sha(Path(__file__).read_bytes()),generated_source_sha256=sha(source.encode()),
                pitch_table_entries=len(pitch_values),pitch_table_storage_bytes=480)
    (OUT/'apu.json').write_text(json.dumps(result,indent=2)+'\n')
    print('Harness SPC regions:',hex(0x400),hex(low_end),';',hex(0xff00),hex(high_end),flush=True)
    return result,blob

def prepare_assets(apu,blob):
    from test_fork import write_it
    from qualify_report import qualify
    qualify()
    reference=ROOT.parent/'reference/celeste-sound'
    revision='bcaeb12e4aab9336a5b1df9afa8542f875d4fc9b'
    if not reference.exists():
        run(['git','clone','--filter=blob:none','--sparse','https://github.com/Flipphone22/snes-homebrew.git',reference])
        run(['git','-C',reference,'checkout','--detach',revision])
        run(['git','-C',reference,'sparse-checkout','set','snes-Celeste'])
    provenance=subprocess.check_output(['git','-C',str(reference),'rev-parse','HEAD'],text=True).strip()
    assert provenance==revision,'Celeste reference revision changed'
    (OUT/'CELESTE-LICENSE.txt').write_bytes((reference/'LICENSE').read_bytes())
    font=(reference/'snes-Celeste/src/snes_font.h').read_text()
    font_data=bytes(int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]{2})',font))
    assert len(font_data)==1016
    (OUT/'font.bin').write_bytes(font_data)
    survey=json.loads((ROOT/'out/audio-faithful/survey.json').read_text())
    write_it(OUT/'solo.it',[0]*1024,effects=[(None,0,0,None)])
    run([ROOT/'tools/smconv-faithful/smconv','-o',OUT/'solo.spc',OUT/'solo.it'],stdout=subprocess.DEVNULL)
    solo=dict(song='SFX ONLY',status='converted',source=str(OUT/'solo.it'),safe_stock_sfx_count=2)
    # Extract the exact solo budget instead of assigning a guessed cache size.
    solo_log=subprocess.check_output([str(ROOT/'tools/smconv-faithful/smconv'),'-V','-o',str(OUT/'solo.spc'),str(OUT/'solo.it')],text=True)
    match=re.search(r'SPC budget: module=(\d+) sources=(\d+) echo=(\d+) stream=0 free=(-?\d+)',solo_log)
    assert match
    solo['spc_bytes']=dict(zip(['module','sources','echo','free'],map(int,match.groups())))
    records=[];banks=[];index=1;paging_data=bytearray();paging_records=[]
    for row in survey['songs']+[solo]:
        name=row['song'];record=dict(name=name,status=row['status'])
        paged=name in ['OntoGrasstown','RunningHell']
        shared=name=='BalrogTheme'
        folded=name=='LivingWaterway'
        bus=name in ['Toroko','White','LabyrinthFight']
        if row['status']=='converted' or paged or shared or folded or bus:
            if paged:
                from page_patterns import prepare
                image,pages,paging=prepare(ROOT/'res'/(name+'.it'),ROOT/'out/audio-paging',stream_piano=name=='RunningHell')
                row=dict(row,spc_bytes=paging['spc_bytes'])
                record['status']='paged'
                addresses=[]
                for data in pages:
                    addresses.append(0xff0000+len(paging_data));paging_data+=data
                assert len(paging_data)<=65536
                paging['rom_pages']=addresses;paging['label']='PageSong_'+str(len(records))
                record['paging']=paging;paging_records.append(paging)
                if paging.get('music_stream'):
                    music=paging['music_stream']
                    data=(ROOT/'out/audio-paging'/(name+'.music-stream')).read_bytes()
                    music['rom_base']=0xff0000+len(paging_data)
                    paging_data+=data
                    assert len(paging_data)<=65536
                    music['label']='MusicSong_'+str(len(records))
            elif shared:
                from share_offset_views import prepare
                from qualify_offset_views import main as qualify_views
                image,adaptation=prepare(ROOT/'res'/(name+'.it'),ROOT/'out/audio-views')
                qualify_views()
                row=dict(row,spc_bytes=adaptation['spc_bytes'])
                record['status']='adapted';record['adaptation']=adaptation
            elif bus:
                from percussion_image import prepare
                image,music=prepare(name,apu)
                row=dict(row,spc_bytes=music['spc_bytes'])
                record['status']='experimental';record['music_stream']=music
            elif folded:
                from fold_stereo_tails import prepare
                image,adaptation=prepare(ROOT/'out/audio-folded')
                qualification=json.loads((ROOT/'out/audio-folded/qualification.json').read_text())
                assert qualification['source_sha256']==adaptation['source_sha256'] and qualification['status']=='tail-trim-reference-qualified'
                row=dict(row,spc_bytes=adaptation['spc_bytes'])
                record['status']='adapted';record['adaptation']=adaptation
            else:
                source=OUT/'solo.spc' if row is solo else ROOT/'out/audio-faithful/smoke'/(name+'.spc')
                image=bytearray(source.read_bytes()[256:65792])
            image[0x400:apu['low_end']]=blob[:apu['low_end']-0x400]
            image[apu['low_end']:apu['module_base']]=bytes([0xa5])*(apu['module_base']-apu['low_end'])
            image[0xff00:apu['high_end']]=blob[0xff00-0x400:apu['high_end']-0x400]
            configure_music(image,record,apu)
            path=OUT/('image-'+str(index)+'.bin');path.write_bytes(image)
            echo_top=0xff00-row['spc_bytes']['echo']
            cache_start=(echo_top-row['spc_bytes']['free']+17)&~1
            cache_end=echo_top-16
            free_mask=image[apu['module_base']+0x26c]
            record.update(bank=0xc0+index,cache_start=cache_start,cache_end=cache_end,
                          free_mask=free_mask,image_sha256=sha(image))
            banks+=['.BANK '+str(index)+' SLOT 0','.ORG 0','.INCBIN "'+str(path)+'"']
            index+=1
        else:record.update(bank=255,cache_start=0,cache_end=0,free_mask=0)
        records.append(record)
    sfx=json.loads((ROOT/'out/audio-sfx-measure/sizes.json').read_text())['effects']
    packed=bytearray();sfx_records=[]
    for effect in sfx:
        data=(ROOT/'out/audio-sfx-measure'/(effect['id_hex']+'.brr')).read_bytes()
        assert sha(data)==effect['brr_sha256']
        address=0xc00000+index*65536+len(packed)
        sfx_records.append(dict(address=address,size=len(data),id=effect['id'],checksum=sum(data)&255))
        packed+=data
        if len(packed)&1:packed.append(0)
    (OUT/'effects.bin').write_bytes(packed)
    for start in range(0,len(packed),65536):
        path=OUT/('effects-'+str(start//65536)+'.bin');path.write_bytes(packed[start:start+65536])
        banks+=['.BANK '+str(index+start//65536)+' SLOT 0','.ORG 0','.INCBIN "'+str(path)+'"']
    assert index+(len(packed)+65535)//65536<=64,'test ROM exceeds four-MiB HiROM'
    if paging_data:
        assert index+(len(packed)+65535)//65536<64,'last bank reserved for pattern pages'
        path=OUT/'pattern-pages.bin';path.write_bytes(paging_data)
        banks+=['.BANK 63 SLOT 0','.ORG 0','.INCBIN "'+str(path)+'"']
    (OUT/'banks.inc').write_text('\n'.join(banks)+'\n')
    write_tables(records,sfx_records)
    defines=dict(SONG_COUNT=len(records)-1,SOLO_INDEX=len(records)-1,EFFECT_COUNT=len(sfx_records),
                 JUMP_INDEX=next(i for i,r in enumerate(sfx_records) if r['id']==15),
                 HURT_INDEX=next(i for i,r in enumerate(sfx_records) if r['id']==16),
                 LARGE_INDEX=next(i for i,r in enumerate(sfx_records) if r['id']==101),
                 APU_SFX_MASK=apu['symbols']['sfx_mask'],APU_TICKS=apu['symbols']['ForkTickCounterLow'])
    defines.update(APU_STREAM_MASK=apu['symbols']['HarnessStreamMask'],APU_STREAM_GENERATION=apu['symbols']['HarnessStreamGeneration'],APU_STREAM_FINAL=apu['symbols']['HarnessStreamFinalGeneration'])
    defines['APU_MUSIC_TRIGGER']=apu['symbols']['HarnessMusicTrigger']
    (OUT/'config.inc').write_text('\n'.join('.DEFINE '+k+' '+str(v) for k,v in defines.items())+'\n')
    manifest=dict(gaussian_policy=POLICY,converter_sha256=sha((ROOT/'tools/smconv-faithful/smconv').read_bytes()),celeste_reference_revision=provenance,apu=apu,songs=records,effects=sfx_records,
                  source_driver_sha256=sha((ROOT/'audio/driver/sm_spc.asm').read_bytes()),
                  qualification='ROM build and execution checks are recorded separately; blocked songs are visible and refused.')
    (OUT/'assets.json').write_text(json.dumps(manifest,indent=2)+'\n')
    return manifest

def write_tables(records,sfx_records):
    paging_records=[r['paging'] for r in records if 'paging' in r]
    tables=['SongTable:'];entries=['.BANK 0 SLOT 0','.ORG 0','.SECTION "MUSIC_ENTRIES" FORCE']
    for r in records:
        title=r['name'][:23].ljust(23)
        tables+=['.DB '+','.join(map(str,title.encode('ascii'))),'.DB '+str(r['bank']),
                 '.DW '+str(r['cache_start'])+','+str(r['cache_end']),
                 '.DB '+str(r['free_mask'])]
        tables+=['.DW '+r['paging']['label'],'.DB 0'] if 'paging' in r else ['.DB 0,0,0']
    tables+=['EffectTable:']
    for r in sfx_records:
        tables+=['.DB '+','.join(str((r['address']>>shift)&255) for shift in (0,8,16)),
                 '.DW '+str(r['size']),'.DB '+str(r['id'])+','+str(r['checksum'])+',0']
    tables+=['MusicTable:']
    for r in records:
        music=music_of(r)
        tables+=['.DW '+music['label']] if music else ['.DW 0']
    for r in records:
        music=music_of(r)
        if not music:continue
        tables += [music['label']+':','.DW '+','.join(map(str,music['ring']+[0]*(8-len(music['ring'])))),
                   '.DB '+','.join(map(str,[music.get('mode',1),music.get('burst_blocks',30),music.get('bursts',1)])),
                   '.DW '+str(music['chunk_count'])+','+str(music['loop_chunk'])+','+str(music['half_bytes']),
                   '.DW '+music['label']+'_entries','.DB $C0',
                   '.DB '+str(len(music.get('resident_rows',[]))),'.DW '+music['label']+'_resident']
        entries += [music['label']+'_entries:']
        for index in range(music['chunk_count']):
            address=music['rom_rows'][index] if 'rom_rows' in music else music['rom_base']+(music['offsets'][index] if 'offsets' in music else index*music['half_bytes'])
            entries+=['.DB '+','.join(str((address>>shift)&255) for shift in (0,8,16))]
        tables += [music['label']+'_resident:']
        for cached in music.get('resident_rows',[]):
            address=cached.get('rom_address',music['rom_base']+cached['offset'])
            tables += ['.DB '+','.join(str((address>>shift)&255) for shift in (0,8,16)),'.DW '+str(cached['address'])]
    for p in paging_records:
        tables+=[p['label']+':','.DW '+','.join(map(str,p['slots']+[p['capacity']])),'.DB 0,0',
                 '.DB '+','.join(map(str,p['orders'])),'.DB '+','.join(map(str,p['next_orders']))]
        for address,size in zip(p['rom_pages'],p['page_sizes']):
            tables+=['.DB '+','.join(str((address>>shift)&255) for shift in (0,8,16)),'.DW '+str(size)]
    tables+=['Font:','.INCBIN "'+str(OUT/'font.bin')+'"','FontEnd:']
    (OUT/'tables.inc').write_text('\n'.join(tables)+'\n')
    entries+=['.ENDS'];(OUT/'music_entries.inc').write_text('\n'.join(entries)+'\n')

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--packed',action='store_true',help='Store exact images as shared ROM payloads and IPL fills')
    parser.add_argument('--link-only',action='store_true',help='Relink CPU changes using already prepared images/tables')
    parser.add_argument('--refresh-apu',action='store_true',help='Rebuild APU code while retaining fingerprinted music images/tables')
    args=parser.parse_args()
    cached_manifest=OUT/('pending-assets.json' if (OUT/'pending-assets.json').exists() else 'assets.json')
    if args.refresh_apu:
        manifest=json.loads(cached_manifest.read_text())
        apu,blob=build_apu()
        for record in manifest['songs']:
            if record['status']=='blocked':continue
            path=OUT/('image-'+str(record['bank']-192)+'.bin');image=bytearray(path.read_bytes())
            assert sha(image)==record['image_sha256'],'cached image changed'
            if record.get('music_stream',{}).get('mode')==128:
                from percussion_image import prepare
                image,record['music_stream']=prepare(record['name'],apu)
                budget=record['music_stream']['spc_bytes'];echo_top=0xff00-budget['echo']
                record.update(cache_start=(echo_top-budget['free']+17)&~1,cache_end=echo_top-16,
                              free_mask=image[apu['module_base']+0x26c])
            image[0x400:apu['low_end']]=blob[:apu['low_end']-0x400]
            image[apu['low_end']:apu['module_base']]=bytes([0xa5])*(apu['module_base']-apu['low_end'])
            image[0xff00:apu['high_end']]=blob[0xff00-0x400:apu['high_end']-0x400]
            image[0xff00:0xffde]=bytes(0xde)
            configure_music(image,record,apu)
            image[0xff00:0xffde]=bytes(0xde)
            path.write_bytes(image);record['image_sha256']=sha(image)
        config=(OUT/'config.inc').read_text()
        for key,symbol in dict(APU_TICKS='ForkTickCounterLow',APU_SFX_MASK='sfx_mask',APU_STREAM_MASK='HarnessStreamMask',APU_STREAM_GENERATION='HarnessStreamGeneration',APU_STREAM_FINAL='HarnessStreamFinalGeneration',APU_MUSIC_TRIGGER='HarnessMusicTrigger').items():
            config=re.sub(r'(?m)^(\.DEFINE '+key+r' )\d+$',lambda m:m[1]+str(apu['symbols'][symbol]),config)
        (OUT/'config.inc').write_text(config)
        manifest['apu']=apu;manifest['source_driver_sha256']=sha((ROOT/'audio/driver/sm_spc.asm').read_bytes())
    elif args.link_only:
        manifest=json.loads(cached_manifest.read_text())
        assert manifest['source_driver_sha256']==sha((ROOT/'audio/driver/sm_spc.asm').read_bytes()),'APU source changed; rebuild assets'
    else:
        apu,blob=build_apu();manifest=prepare_assets(apu,blob)
    if args.packed:
        from pack_harness import pack
        pack(OUT,manifest)
        write_tables(manifest['songs'],manifest['effects'])
    manifest['status']='assets-prepared-not-linked'
    (OUT/'pending-assets.json').write_text(json.dumps(manifest,indent=2)+'\n')
    banks=manifest.get('storage',{}).get('rom_banks',64)
    source=(ROOT/'audio/testrom/main.asm').read_text()
    variables=re.search(r'(?s)\.ENUM \$0000\s+(.*?)\.ENDE',source)[1]
    assert sum(map(int,re.findall(r'(?m)^\w+ DSB (\d+)',variables)))<=128,'CPU variables exceed the initialized direct page'
    source=source.replace('"config.inc"','"'+str(OUT/'config.inc')+'"').replace('"tables.inc"','"'+str(OUT/'tables.inc')+'"').replace('"banks.inc"','"'+str(OUT/'banks.inc')+'"')
    source=source.replace('"music_stream.inc"','"'+str(ROOT/'audio/testrom/music_stream.inc')+'"')
    source=source.replace('"music_entries.inc"','"'+str(OUT/'music_entries.inc')+'"')
    source=source.replace('\"load_packed.inc\"','\"'+str(ROOT/'audio/testrom/load_packed.inc')+'\"').replace('\"packed_table.inc\"','\"'+str(OUT/'packed_table.inc')+'\"')
    if banks==32:source=source.replace('BANKSTOTAL 64','BANKSTOTAL 32').replace('BANKS 64','BANKS 32').replace('$31,$00,$0C,','$31,$00,$0B,')
    (OUT/'main.asm').write_text(source)
    run([WLA/'wla-65816','-o',OUT/'main.o',OUT/'main.asm'])
    (OUT/'rom.link').write_text('[objects]\n'+str(OUT/'main.o')+'\n')
    rom=OUT/'cave-story-audio-test.sfc';linked=OUT/'linked.sfc'
    run([WLA/'wlalink','-r','-S',OUT/'rom.link',linked])
    data=bytearray(linked.read_bytes());assert len(data)<=banks*65536;data.extend(bytes([255])*(banks*65536-len(data)));data[0xffdc:0xffe0]=b'\xff\xff\0\0'
    checksum=sum(data)&65535;struct.pack_into('<HH',data,0xffdc,checksum^65535,checksum);linked.write_bytes(data)
    linked.replace(rom)
    (OUT/'cave-story-audio-test.sym').write_bytes((OUT/'linked.sym').read_bytes())
    manifest.update(rom=str(rom),rom_sha256=sha(data),status='built-not-execution-tested')
    cpu_symbols={name:int(address,16) for address,name in re.findall(r'00:([0-9a-fA-F]+) (\S+)',(OUT/'cave-story-audio-test.sym').read_text())}
    for row in manifest['songs']:
        if 'paging' in row:row['paging']['descriptor']=cpu_symbols[row['paging']['label']]
    (OUT/'assets.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (OUT/'build.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (OUT/'pending-assets.json').unlink()
    print('Built',rom,flush=True)

if __name__=='__main__':main()
