from pathlib import Path
import hashlib,json,os,re,subprocess,shutil
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build';cc='C:/msys64/mingw64/bin/gcc.exe'
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH'];env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/shot_reference.c','src/game_ui.c','src/cold.c','src/save.c','-o',str(out/'shot_reference.exe')],cwd=ROOT,env=env,check=True)
subprocess.run([str(out/'shot_reference.exe'),str(out/'shot-reference.bin')],env=env,check=True)
symbols={}
for line in (out/'optimized/SNESZombies.map').read_text().splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
 if m:symbols[m[2]]=int(m[1],16)
(out/'shot-reference-symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest();isolated=out/'mesen-session/SNESZombies-shot-reference.sfc';shutil.copyfile(rom,isolated)
result=out/'shot-reference-result.txt';result.unlink(missing_ok=True)
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=90','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/shot_reference.lua'),str(isolated)],env=env,check=True,timeout=110,creationflags=subprocess.CREATE_NO_WINDOW)
text=result.read_text();print(text);assert text.startswith('PASS'),text
(out/'shot-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':text,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/shot_reference.c','tests/shot_reference.lua','tests/run_shot_reference.py','platform/shots.s','src/game.c']}},indent=2)+'\n')
