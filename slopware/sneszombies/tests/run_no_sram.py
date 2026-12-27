"""Validate the no-SRAM cartridge and optional storage without publishing yet."""
from pathlib import Path
import hashlib,json,os,re,shutil,struct,subprocess,sys
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/no-sram'
if not (OUT/'SNESCollection.sfc').exists():
 sys.path.insert(0,str(ROOT/'tools'));from no_sram import adapt
 base=subprocess.check_output(['git','show','ce95404:build/SNESCollection.sfc'],cwd=ROOT)
 accepted=Path(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')).read_text()
 fields={k.strip():v.strip().split('  ')[0]for line in accepted.splitlines()if '='in line for k,v in [line.split('=',1)]}
 raw,_=adapt(base,ROOT/'tests/fixtures/c-native/baseline.map',OUT,fields)
 (OUT/'SNESCollection.sfc').write_bytes(raw)
candidate=OUT/'SNESCollection.sfc';rom=candidate.read_bytes()
report=json.loads((OUT/'adaptation.json').read_text())
assert len(rom)==524288 and rom[0x7fd5:0x7fd9]==bytes([0x30,0,9,0])
assert hashlib.sha256(rom).hexdigest()==report['rom_sha256']
assert report['base_sha256']=='b1a2560bc1ae0cfc5b0fd8f30c54d3bb1dc0ef56853ff92c610dd2ad206198e7'
inverse,checksum=struct.unpack_from('<HH',rom,0x7fdc);assert inverse^checksum==65535 and sum(rom)&65535==checksum
symbols={}
for line in (ROOT/'tests/fixtures/c-native/baseline.map').read_text().splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
 if m:symbols[m[2]]=int(m[1],16)
symbols.update({k:v for k,v in report['gate_symbols'].items()if k.isidentifier()})
(OUT/'symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
save=bytearray(32);save[:5]=bytes([66,90,3,0,7]);save[5:20]=bytes([0,1,1,1,1,1,2,0,1,0,1,2,0,1,2]);struct.pack_into('<I',save,20,12345);struct.pack_into('<H',save,24,123);save[26]=9
a=b=0
for v in save[:28]:a=(a+v)&255;b=(b+a)&255
save[28:]=bytes([a,b,0x5a,0xa5])
(OUT/'seed.lua').write_text('return {'+','.join(map(str,save))+'}\n')
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=ROOT.as_posix()
def run(script,path,env):
 subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=120','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(script),str(path)],env=env,timeout=150,check=True,creationflags=subprocess.CREATE_NO_WINDOW)
results={}
for present in [False,True]:
 env['OPTIONAL_SRAM']='1'if present else'0'
 path=candidate
 if present:
  # Private test fixture emulates a cart/emulator providing extra storage.
  # This header is never copied to either canonical build.
  supplied=bytearray(rom);supplied[0x7fd6]=2;supplied[0x7fd8]=1
  supplied[0x7fdc:0x7fe0]=bytes(4);cs=(sum(supplied)+510)&65535
  struct.pack_into('<HH',supplied,0x7fdc,cs^65535,cs)
  path=OUT/'optional-storage-fixture.sfc';path.write_bytes(supplied)
 result=OUT/('provided-result.txt'if present else'absent-result.txt');result.unlink(missing_ok=True)
 run(ROOT/'tests/no_sram.lua',path,env)
 message=result.read_text();assert message.startswith('PASS'),message;print(message)
 results['provided'if present else'absent']=message
# Reuse the full dual boot/decompression/audio/gameplay test, updating only
# paths and the expected resident code's two transport redirects.
script=(ROOT/'tests/multicart_boot.lua').read_text()
script=script.replace("root..'/build/multicart/zombies-code.bin'",repr((OUT/'zombies-code.bin').as_posix()))
script=script.replace("root..'/build/multicart/'..file", "(file=='zombies-code.bin'and "+repr((OUT/'zombies-code.bin').as_posix())+"or root..'/build/multicart/'..file)")
script=script.replace("root..'/build/multicart/boot-result.txt'",repr((OUT/'boot-result.txt').as_posix()))
script=script.replace("root..'/build/multicart/'..n..'.png'",repr(OUT.as_posix()+'/')+"..n..'.png'")
resident=(ROOT/'build/multicart/zombies-code.bin').read_bytes();(OUT/'zombies-code.bin').write_bytes(rom[:len(resident)])
(OUT/'boot.lua').write_text(script);(OUT/'boot-result.txt').unlink(missing_ok=True)
run(OUT/'boot.lua',candidate,env)
message=(OUT/'boot-result.txt').read_text();assert 'PASS both games boot'in message,message
print(message)
results['dual_boot']=message
receipt={'status':'passed','rom_sha256':report['rom_sha256'],'base_sha256':report['base_sha256'],
 'bytes':len(rom),'format':'512 KiB NTSC FastROM LoROM, ROM only, no declared SRAM/battery',
 'optional_storage_cases':results,'adaptation':report,
 'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest()for p in ['src/optional_sram.c','tools/no_sram.py','tests/no_sram.lua','tests/run_no_sram.py','tests/multicart_boot.lua']}}
(OUT/'verification.json').write_text(json.dumps(receipt,indent=2)+'\n')
