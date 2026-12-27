from pathlib import Path
import hashlib,json,os,re,subprocess,shutil
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build';cc='C:/msys64/mingw64/bin/gcc.exe'
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH'];env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/flow_reference.c','src/game_ui.c','src/cold.c','src/save.c','-o',str(out/'flow_reference.exe')],cwd=ROOT,env=env,check=True)
subprocess.run([str(out/'flow_reference.exe'),str(out/'flow-reference.bin')],env=env,check=True)
symbols={}
for line in (out/'optimized/SNESZombies.map').read_text().splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
 if m:symbols[m[2]]=int(m[1],16)
mapping=(out/'optimized/SNESZombies.map').read_text()
section=re.search(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+\.flow_reset\s*$',mapping,re.M)
reset_vma=int(section[1],16);reset_at=(reset_vma>>16)*32768+(reset_vma&32767)
raw=(out/'optimized/SNESZombies.sfc').read_bytes();reset_end=raw.index(b'\xe2\x30\x6b',reset_at,reset_at+128)
symbols.update(reset_entry=0x800000+reset_vma,reset_done=0x800000+reset_vma+reset_end-reset_at)
(out/'flow-reference-symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest();isolated=out/'mesen-session/SNESZombies-flow-reference.sfc';shutil.copyfile(rom,isolated)
result=out/'flow-reference-result.txt';result.unlink(missing_ok=True)
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=60','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/flow_reference.lua'),str(isolated)],env=env,check=True,timeout=80,creationflags=subprocess.CREATE_NO_WINDOW)
text=result.read_text();print(text);assert text.startswith('PASS'),text
(out/'flow-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':text,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/flow_reference.c','tests/flow_reference.lua','tests/run_flow_reference.py','platform/flow.s','src/game.c']}},indent=2)+'\n')
