from pathlib import Path
import hashlib,json,os,struct
from _optional_storage import supplied_storage
from run_multicart_perf import ROOT,mapping,lua_symbols,run

out=ROOT/'build/collection-storage';out.mkdir(exist_ok=True)
source=ROOT/'build/multicart/SNESCollection.sfc';rom=source.read_bytes()
assert rom[0x7fd5:0x7fd9]==bytes([0x30,0,9,0])
symbols=mapping(ROOT/'build/optimized/SNESZombies.map')
adapt=json.loads((ROOT/'build/optimized/optional-sram/adaptation.json').read_text())
symbols.update({k:v for k,v in adapt['gate_symbols'].items()if k.isidentifier()})
lua_symbols(out/'symbols.lua',symbols)
save=bytearray(32);save[:5]=bytes([66,90,3,0,7]);save[5:20]=bytes([0,1,1,1,1,1,2,0,1,0,1,2,0,1,2])
struct.pack_into('<I',save,20,12345);struct.pack_into('<H',save,24,123);save[26]=9
a=b=0
for v in save[:28]:a=(a+v)&255;b=(b+a)&255
save[28:]=bytes([a,b,0x5a,0xa5]);(out/'seed.lua').write_text('return {'+','.join(map(str,save))+'}\n')
script=(ROOT/'tests/no_sram.lua').read_text().replace("local out=root..'/build/no-sram/'","local out=os.getenv('SNES_STORAGE_OUT')..'/'")
(out/'fixture.lua').write_text(script)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=ROOT.as_posix();env['SNES_STORAGE_OUT']=out.as_posix()
results={}
for provided in [False,True]:
 env['OPTIONAL_SRAM']='1'if provided else'0';path=out/('provided.sfc'if provided else'absent.sfc')
 path.write_bytes(supplied_storage(rom)if provided else rom)
 result=out/('provided-result.txt'if provided else'absent-result.txt');result.unlink(missing_ok=True)
 run(out/'fixture.lua',path,env);message=result.read_text();assert message.startswith('PASS');print(message)
 results['provided'if provided else'absent']=message
files=['tests/run_collection_storage.py','tests/no_sram.lua','tests/_optional_storage.py','src/optional_sram.c','tools/no_sram.py']
(out/'report.json').write_text(json.dumps({'status':'passed','rom_sha256':hashlib.sha256(rom).hexdigest(),'result':results,'sources':{f:hashlib.sha256((ROOT/f).read_bytes()).hexdigest()for f in files}},indent=2)+'\n')
