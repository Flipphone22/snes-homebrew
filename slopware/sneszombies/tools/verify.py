"""Check the delivered cartridge against source and matching test receipts."""
from pathlib import Path
import hashlib,json,re,struct,zipfile
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build'
rom=(out/'SNESZombies.sfc').read_bytes()
sha=hashlib.sha256(rom).hexdigest()
assert len(rom)==524288
assert rom[0x7fc0:0x7fcc]==b'SNES ZOMBIES'
assert b'BOXHEAD' not in rom and b'10 WEAPONS' not in rom,'obsolete branding/banner in cartridge'
assert rom[0x7fd5:0x7fd9]==bytes([0x30,2,9,1]),'FastROM LoROM/battery/ROM/SRAM header'
complement,checksum=struct.unpack_from('<HH',rom,0x7fdc)
assert complement^checksum==65535 and sum(rom)&65535==checksum
for file,at in [('assets/graphics.bin',0x8000),('build/audio.bin',0x10000),('assets/zombie-shifts.bin',0x18000),('assets/maps.bin',0x1a400)]:
    data=(ROOT/file).read_bytes();assert rom[at:at+len(data)]==data,file
sections={}
for line in (out/'SNESZombies.map').read_text().splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\d+\s+(\.[\w.]+)\s*$',line)
    if m:sections[m[4]]={'vma':int(m[1],16),'lma':int(m[2],16),'size':int(m[3],16)}
near_end=max(sections[k]['vma']+sections[k]['size'] for k in ['.data','.bss','.noinit'] if k in sections)
assert near_end<=0x1d00,hex(near_end)
overlay=sections['.overlay'];assert overlay['vma']==0x2000 and overlay['lma']==0x48000 and overlay['size']<=0x6000
assert rom[0x20000]==0x20,'WRAM entry begins with JSR overlay_main'
assert sections['.text']['vma']==0x8000 and sections['.text']['size']<=0x7fc0
receipts={}
for name in ['build-report','native-report','emulator-report','performance-report','enemy-reference-report','bullet-reference-report','stamp-reference-report','collision-reference-report','misc-reference-report','performance-baseline','performance-previous','performance-last-release','flow-reference-report','presentation-report','world-reference-report','pacing-report','pacing-previous-report','shot-reference-report','hud-reference-report','combat-report','combat-previous-report','survival-report','survival-previous-report','idle-report','idle-previous-report','grid-reference-report','grid-reference-previous-report','movement-reference-report','weapon-identity-report','feel-reference-report','matched-report','matched-reference-report','matched-previous-report','async-present-report','clock-reference-report']:
    report=json.loads((out/(name+'.json')).read_text())
    if 'parser_replay' in report:
        replay=report['parser_replay']
        for file,key in [('measurement_receipt','measurement_receipt_sha256'),('raw_result','raw_result_sha256')]:
            assert hashlib.sha256((ROOT/replay[file]).read_bytes()).hexdigest()==replay[key]
        measured=json.loads((ROOT/replay['measurement_receipt']).read_text())
        assert measured['rom_sha256']==report['rom_sha256']
        lines=(ROOT/replay['raw_result']).read_text().splitlines()
        assert len(lines)==len(report['cases'])==len(measured['cases'])
        for current,original,line in zip(report['cases'],measured['cases'],lines):
            assert {k:v for k,v in current.items()if k!='weapon'}=={k:v for k,v in original.items()if k!='weapon'}
            assert current['weapon']==int(re.search(r'\bweapon=(\d+)',line)[1])
    for file,digest in report['sources'].items():
        assert hashlib.sha256((ROOT/file).read_bytes()).hexdigest()==digest,(name,file,'changed since validation')
    if name=='build-report':assert report['sha256']==sha
    elif name!='performance-report':assert report['status']=='passed'
    if name in ('emulator-report','performance-report','enemy-reference-report','bullet-reference-report','stamp-reference-report','collision-reference-report','misc-reference-report','flow-reference-report','presentation-report','world-reference-report','pacing-report','shot-reference-report','hud-reference-report','combat-report','survival-report','idle-report','grid-reference-report','movement-reference-report','weapon-identity-report','matched-report','matched-reference-report','async-present-report','clock-reference-report'):assert report['rom_sha256']==sha
    if name=='performance-report':assert len(report['cases'])==7 and all(c['ticks']>0 and c['video_frames']==600 for c in report['cases'])
    receipts[name]=hashlib.sha256((out/(name+'.json')).read_bytes()).hexdigest()
zp_end=sections['.zp.bss']['vma']+sections['.zp.bss']['size'];assert zp_end<=0x100
for bank in range(5,11):
    section=sections['.stamp'+str(bank)];assert section['vma']==bank*65536+0x8000 and section['size']<=32768
assert sections['.collision_lut']['vma']==0xb8000 and sections['.collision_lut']['size']==1258
assert sections['.flow_reset']['vma']==0xb84ea and sections['.flow_reset']['size']==48
assert sections['.actor_lut']['vma']==0xb851a and sections['.actor_lut']['size']==192
helpers=sections['.render_helpers'];assert helpers['vma']==0xb85da and helpers['vma']+helpers['size']<=0xc0000
bullets=sections['.bullet_native'];assert bullets['vma']>=0xb8000 and bullets['size']>0 and bullets['vma']+bullets['size']<=0xc0000
symbols={}
for line in (out/'SNESZombies.map').read_text().splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
    if m:symbols[m[2]]=int(m[1],16)
assert rom[symbols['native_idle_wait']-0x8000]==0xcb
batch=sections['.enemy_batch'];assert batch['vma']==0xc8000 and 0<batch['size']<=32768
for name,values in [('x_min',[max(0,x-6)//32 for x in range(512)]),('x_max',[min(15,(x+6)//32)for x in range(512)]),('y_min',[max(0,y-7)//32 for y in range(384)]),('y_max',[min(11,(y+7)//32)for y in range(384)])]:
    address=symbols['bullet_'+name];offset=(address>>16)*32768+(address&32767)
    assert rom[offset:offset+len(values)]==bytes(values),'compiled projectile bounds differ'
grid=json.loads((out/'grid-reference-report.json').read_text())['proof']
assert grid['checks']>500 and grid['incremental_drains']>50 and grid['moved']>100
old_grid=json.loads((out/'grid-reference-previous-report.json').read_text())['proof']
assert grid['bulk_rebuilds']<=8 and old_grid['bulk_rebuilds']>100
assert grid['head_writes']<old_grid['head_writes']/3,'collision index churn did not improve'
pacing=json.loads((out/'pacing-report.json').read_text())['proof']
old_pacing=json.loads((out/'pacing-previous-report.json').read_text())['proof']
assert pacing['worst_interval_frames']==2 and pacing['intervals'].get('2',0)>=260
assert old_pacing['worst_interval_frames']>pacing['worst_interval_frames']
assert 0<pacing['max_heads_per_update']<=2 and 0<pacing['max_bins_per_update']<=48
assert pacing['max_new_groups_per_update']==pacing['max_texture_refreshes_per_update']==1
assert pacing['fallback_actor_draws']>0 and pacing['deferred_refreshes']>0
assert pacing['forced_deadline_guard']
presentation=json.loads((out/'presentation-report.json').read_text())
proof=json.loads((out/'presentation-proof.json').read_text())
for observed,measured in zip(presentation['cases'],json.loads((out/'performance-report.json').read_text())['cases']):
    assert all(observed[k]==measured[k] for k in ('enemies','movement','ticks','video_frames'))
assert proof['status']=='passed' and proof['reused_vblanks']==presentation['reused_vblanks'] and (proof['reused_vblanks']>0 or proof.get('asynchronous'))
assert 0<=proof['max_same_phase_groups']<=2
frozen=json.loads((out/'composites.json').read_text())['clusters']
assert len(frozen)==8 and all(len(group['members'])==8 for group in frozen)
assert len({member['id'] for group in frozen for member in group['members']})==64
assert all(all(member['id']%4==group['slot']%4 for member in group['members']) for group in frozen)
receipts['frozen-composites']=hashlib.sha256((out/'composites.json').read_bytes()).hexdigest()
receipts['presentation-proof']=hashlib.sha256((out/'presentation-proof.json').read_bytes()).hexdigest()
performance=json.loads((out/'performance-report.json').read_text())['cases']
baseline=json.loads((out/'performance-baseline.json').read_text())['cases']
for i,(current,before) in enumerate(zip(performance,baseline)):
    assert (current['enemies'],current['movement'])==(before['enemies'],before['movement'])
    frames=599 if i==0 else 600
    assert abs(sum(current['stage_master_clocks'].values())-frames*357366)<=4,'nonstandard console timing'
    assert current['ticks']+1>=before['ticks'],'performance regression against pre-change cartridge'
last_release=json.loads((out/'performance-last-release.json').read_text())['cases']
for current,before in zip(performance,last_release):
    assert (current['enemies'],current['movement'])==(before['enemies'],before['movement'])
    assert current['ticks']+1>=before['ticks'],'regression against the last delivered cartridge'
previous=json.loads((out/'performance-previous.json').read_text())['cases']
for current,before in zip(performance,previous):
    assert (current['enemies'],current['movement'])==(before['enemies'],before['movement'])
    assert current['ticks']+1>=before['ticks'],'regression against the cartridge at the start of this pass'
assert performance[4]['ticks']>=previous[4]['ticks']*1.1,'96-enemy stationary regression against previous release'
assert performance[6]['ticks']>=previous[6]['ticks']*1.4,'96-enemy scrolling regression against previous release'
assert performance[4]['ticks']>=baseline[4]['ticks']*1.5,'96-enemy stationary speed regression'
assert performance[6]['ticks']>=baseline[6]['ticks']*1.4,'96-enemy moving speed regression'
combat_results={}
for name,count in [('combat',4),('survival',2)]:
    current=json.loads((out/(name+'-report.json')).read_text())['cases']
    before=json.loads((out/(name+'-previous-report.json')).read_text())['cases']
    assert len(current)==len(before)==count
    for i,(a,b) in enumerate(zip(current,before)):
        assert a['weapon']==b['weapon'] and a['video_frames']==b['video_frames']==1200
        assert a['p2_motion']>4 and b['p2_motion']>4
        assert a['p2_weapon']==0 or a['p2_ammo']<600
        assert b['p2_weapon']==0 or b['p2_ammo']<600
        assert abs(a['elapsed_master_clocks']-(1199 if i==0 else 1200)*357366)<=4
        assert abs(b['elapsed_master_clocks']-(1199 if i==0 else 1200)*357366)<=4
        assert a['ticks']>=596 and a['clock_resyncs']==0,'normal-speed simulation lost time'
        assert a['presentations']+1>=b['presentations'],'display throughput regression'
    combat_results[name]={'before':before,'current':current}
# Physics/audio changed deliberately. Preserve the optimization-only comparison
# separately: identical 480-update final states, measured before feel tuning.
previous_delivery={}
optimization_archive=out/'before-feel-tuning.zip'
with zipfile.ZipFile(optimization_archive)as saved:
    candidate=json.loads(saved.read('build/matched-report.json'))
    before=json.loads(saved.read('build/matched-previous-report.json'))
    candidate_sha=hashlib.sha256(saved.read('build/SNESZombies.sfc')).hexdigest()
    assert candidate_sha==candidate['rom_sha256']=='e698c6b8d28248d7bb85094a01b8ea642fd327a5177b7263fce2b9b0fc0f9775'
    assert before['rom_sha256']=='76430b764fe1b60b6eecf27ba24ceef506a7e6d1dc0153d2e54912dc6ec2f0c5'
    for receipt in (candidate,before):
        for file,digest in receipt['sources'].items():
            raw=saved.read(file)if file in saved.namelist()else(ROOT/file).read_bytes()
            assert hashlib.sha256(raw).hexdigest()==digest,('archived fixed-work proof',file)
    for a,b in zip(candidate['cases'],before['cases']):
        assert a['ticks']==b['ticks']==480 and a['state_sha256']==b['state_sha256']
        assert a['master_clocks']<b['master_clocks']
    previous_delivery={'comparison':'optimization only, before intentional pursuit/recoil/audio changes','before':before['cases'],'optimized':candidate['cases'],'current_tuned':json.loads((out/'matched-report.json').read_text())['cases']}
receipts['optimization-only-archive']=hashlib.sha256(optimization_archive.read_bytes()).hexdigest()
for bank in (13,14,15):
    section=sections['.move'+str(bank)];assert section['vma']==bank*65536+0x8000 and section['size']<=32768
matched=json.loads((out/'matched-report.json').read_text())['cases']
matched_before=json.loads((out/'matched-previous-report.json').read_text())
assert matched_before['rom_sha256']=='ced5a14eac2a58f3c8b3d20f318cdf9d049650484fda83f0fa932fc98981c418'
with zipfile.ZipFile(out/'before-performance-eighth-pass.zip')as saved:
    for file in ('src/game.h','assets/graphics.bin','assets/maps.bin','src/spc.c'):
        assert saved.read(file)==(ROOT/file).read_bytes(),('content/limits changed during performance work',file)
    previous_rom=saved.read('build/SNESZombies.sfc');payload=(out/'audio.bin').read_bytes()
    assert previous_rom[0x10000:0x10000+len(payload)]==payload,'audio payload changed'
for current,before in zip(matched,matched_before['cases']):
    assert current['ticks']==before['ticks']==480 and current['state_sha256']==before['state_sha256']
    assert current['clock_resyncs']==0 and current['ticks_per_second']>=29.5
    assert current['presentations_per_second']>before['presentations_per_second']*1.05,'display throughput did not materially improve'
async_proof=json.loads((out/'async-present-report.json').read_text())['proof']
assert async_proof['uploads_during_simulation']>100 and async_proof['presentations']>100
previous_delivery={'comparison':'same 480 complete updates and byte-identical final Game state; actual NMI presentations counted separately','before':matched_before['cases'],'current':matched}
idle=json.loads((out/'idle-report.json').read_text())['proof']
old_idle=json.loads((out/'idle-previous-report.json').read_text())['proof']
assert idle['interrupt_waits']>0 and old_idle['interrupt_waits']==0
assert idle['counter_reads']<old_idle['counter_reads']/10,'busy polling reduction missing'
report={'status':'passed','rom_sha256':sha,'bytes':len(rom),'zero_page_end':hex(zp_end),'compiled_sprite_variants':256,'checksum':hex(checksum),'near_ram_end':hex(near_end),'near_ram_ceiling':'0x1d00','near_ram_spare_bytes':0x1d00-near_end,'overlay_bytes':overlay['size'],'overlay_capacity':0x6000,'verified_assets':['graphics','SPC700 payload','shifted zombie planes','18 map layouts'],'matching_receipts':receipts,'coop_combat':combat_results,'previous_delivery':previous_delivery,'grid':grid,'compiled_enemy_submission_bytes':batch['size'],'idle':{'before':old_idle,'current':idle},'performance':json.loads((out/'performance-report.json').read_text())['cases']}
report['verifier_sha256']=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
(out/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
