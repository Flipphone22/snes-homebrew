"""Verify the dual cartridge, its untouched game code and current receipts."""
from pathlib import Path
import argparse,hashlib,json,re,struct,sys
from elf32 import read
from huffman import decode
from lzss import decompress
r=Path(__file__).resolve().parents[1];out=r/'build/multicart'
ap=argparse.ArgumentParser();ap.add_argument('--publish',action='store_true');args=ap.parse_args()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def load(p):return json.loads((r/p).read_text())
def current_sources(report):
 for name,digest in report.get('sources',{}).items():assert sha(r/name)==digest,'Stale source receipt: '+name
report=load('build/multicart/build-report.json');current_sources(report)
standalone=load('build/optimized/build-report.json');current_sources(standalone)
dig=load('build/dig-overlay/build-report.json');current_sources(dig)
rom=(out/'SNESCollection.sfc').read_bytes();digest=hashlib.sha256(rom).hexdigest();assert digest==report['rom_sha256']
assert len(rom)==524288 and rom[0x7fd5]==0x30 and rom[0x7fd7]==9
assert rom[0x7fd6]==0 and rom[0x7fd8]==0,'Jam cartridge must not declare SRAM or battery hardware'
inverse,checksum=struct.unpack_from('<HH',rom,0x7fdc);assert inverse^checksum==65535 and sum(rom)&65535==checksum
base=(r/'build/optimized/SNESZombies.sfc').read_bytes();assert sha(r/'build/optimized/SNESZombies.sfc')==report['standalone_sha256']==standalone['sha256']
mask=bytearray(len(rom));mask[0x7fc0:0x8000]=bytes([1])*64
for region in report['regions']:
 a,n=region['rom_offset'],region['bytes'];assert not any(mask[a:a+n]),'Overlapping region: '+region['name'];mask[a:a+n]=bytes([1])*n
for i,(a,b)in enumerate(zip(base,rom)):assert a==b or mask[i],'Existing Zombies code/data altered at '+hex(i)
layout=load('build/dig-overlay/layout.json');metadata=report['metadata']
packed=rom[layout['dig_code']:layout['dig_code']+min(report['dig_compressed_bytes'],layout['dig_code_capacity'])]
tail=report['dig_code_tail_bytes']
if tail:packed+=rom[layout['dig_code_tail']:layout['dig_code_tail']+tail]
tree=rom[layout['huffman_tree']:layout['huffman_tree']+report['huffman_bytes']]
code=decompress(decode(packed,metadata['DIG_LZ_BYTES'],tree),report['dig_code_bytes'])
sections,_,_=read(r/'build/dig-overlay/dig.elf');assert code==sections['.text']['data']==(out/'dig-code.bin').read_bytes()
audio=bytearray(layout['audio_logical_bytes'])
for part in layout['audio']:
 raw=decompress(rom[part['rom_offset']:part['rom_offset']+part['bytes']],part['raw_bytes']);audio[part['logical']:part['logical']+len(raw)]=raw
assert bytes(audio)==(r/'vendor/diggame/audio/build/payload.bin').read_bytes()
assert report['audio_rom_bytes']==sum(p['bytes']for p in layout['audio'])
assert b'SURVIVE TOGETHER'not in rom and b'58 MILESTONES - MAX X125'not in rom and b'FIGHT THE ARMY OF THE DEAD'in rom
receipts={}
for path in ['build/multicart/boot-report.json','build/multicart/laundry-native-report.json','build/multicart/performance/comparison.json','build/multicart/branch-audit-report.json','build/optimized/branch-audit-report.json','build/native-report.json','build/laundry-rules-report.json','build/feature-rules-report.json','build/emulator-report.json','build/enemy-reference-report.json','build/bullet-reference-report.json','build/shot-reference-report.json','build/enemy-rules-report.json','build/feature-native-report.json','build/weapon-identity-report.json','build/matched-reference-report.json','build/horde-rules-report.json','build/pack-native/report.json','build/pack-native-collection/report.json','build/horde-present/standalone/report.json','build/horde-present/collection/report.json','build/horde-growth/standalone/report.json','build/horde-growth/collection/report.json','build/collection-storage/report.json']:
 data=load(path);assert data.get('status')=='passed',path;current_sources(data)
 if 'rom_sha256'in data:
  collection=('/multicart/'in path or '/pack-native-collection/'in path or '/collection/'in path or '/collection-storage/'in path)
  assert data['rom_sha256']==(digest if collection else standalone['sha256']),'Stale ROM receipt: '+path
 receipts[path]=sha(r/path)
# The broad smoke suite exercises optional save persistence in a private
# header-only storage fixture. The actual no-storage cartridge is tested too.
smoke=load('build/emulator-report.json')
fixture=r/'build/mesen-session/SNESZombies-validation.sfc'
assert sha(fixture)==smoke['optional_storage_fixture_sha256']
provided=fixture.read_bytes();assert len(provided)==len(base)
assert all(a==b or i in [0x7fd6,0x7fd8,0x7fdc,0x7fdd,0x7fde,0x7fdf]for i,(a,b)in enumerate(zip(base,provided)))
for label in ['standalone','collection']:
 growth=load('build/horde-growth/'+label+'/report.json')
 assert growth['peak_bodies']>96 and growth['updates']==1800
 assert growth['updates_per_second']>=29,'Natural horde simulation fell behind'
 assert 'population=384'in load('build/horde-present/'+label+'/report.json')['result']
assert load('build/horde-growth/standalone/report.json')['fixture_sha256']==load('build/horde-growth/collection/report.json')['fixture_sha256']
comparison=load('build/multicart/performance/comparison.json')
for name in ['zombies-collection','diggy-collection']:assert comparison['reports'][name]['rom_sha256']==digest
assert comparison['reports']['zombies-standalone']['rom_sha256']==standalone['sha256']
# Near globals cannot reach the selector flags at $1D00. Both games keep
# their own buffers and code because they run exclusively after a reset.
budgets={}
for label,path in [('zombies','build/optimized/SNESZombies.map'),('diggy','build/dig-overlay/dig.map')]:
 end=0
 for line in (r/path).read_text().splitlines():
  m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+\d+\s+\.(?:bss|noinit)\s*$',line)
  if m:end=max(end,int(m[1],16)+int(m[2],16))
 assert 0<end<=0x1d00,(label,end);budgets[label+'_near_end']=hex(end)
# Short calls between the relocated enemy loop and steering require one bank.
zmap=(r/'build/optimized/SNESZombies.map').read_text()
for name in ['native_route_worker','native_steer_worker']:
 match=re.search(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+'+name+r'\s*$',zmap,re.M)
 assert match and int(match[1],16)>>16==12,'Steering worker left its call bank: '+name
sim=re.search(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+\d+\s+\.sim_native\s*$',zmap,re.M)
assert sim and int(sim[1],16)>>16==12 and int(sim[1],16)+int(sim[2],16)<=0xd0000,'Enemy loop crossed its short-call bank'
assert sections['.text']['address']+sections['.text']['size']<=0xa000
assert sections['.rodata']['size']+sections['.data']['size']<=layout['dig_constants_budget']
result={'status':'passed','rom_sha256':digest,'standalone_sha256':standalone['sha256'],'bytes':len(rom),'format':'512 KiB NTSC FastROM LoROM','checksum':hex(checksum),'existing_zombies_code_unchanged':True,'dig_code_roundtrip':True,'spc_payload_sha256':hashlib.sha256(audio).hexdigest(),'spc_bytes_saved':report['spc_bytes_saved'],'free_after_reservations':report['free_after_reservations'],'memory':budgets,'receipts':receipts,'accepted':report['accepted'],'validation_scope':'Emulator and portable-rule fixtures; physical hardware not tested.'}
(out/'verification.json').write_text(json.dumps(result,indent=2)+'\n')
if args.publish:
 for name in ['SNESCollection.sfc','SNESZombies.sfc']:(r/'build'/name).write_bytes(rom)
 (r/'build/verification.json').write_bytes((out/'verification.json').read_bytes())
 (r/'build/build-report.json').write_bytes((out/'build-report.json').read_bytes())
 assert sha(r/'build/SNESCollection.sfc')==sha(r/'build/SNESZombies.sfc')==digest
print('PASS dual cartridge, code/audio round trips, current source/ROM receipts, memory and checksum'+('; published canonical local ROMs'if args.publish else''))
