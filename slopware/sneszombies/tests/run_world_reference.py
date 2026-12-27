from pathlib import Path
import hashlib,json,os,re,subprocess,shutil
ROOT=Path(__file__).resolve().parents[1];out=ROOT/"build"
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env["SNES_ZOMBIES_ROOT"]=str(ROOT).replace("\\","/")
symbols={}
for line in (out/'optimized/SNESZombies.map').read_text().splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
 if m:symbols[m[2]]=int(m[1],16)
(out/'world-reference-symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest();isolated=out/'mesen-session/SNESZombies-world-reference.sfc';shutil.copyfile(rom,isolated)
result=out/'world-reference-result.txt';result.unlink(missing_ok=True)
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=60','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/world_reference.lua'),str(isolated)],env=env,check=True,timeout=80,creationflags=subprocess.CREATE_NO_WINDOW)
text=result.read_text();print(text);assert text.startswith('PASS'),text
(out/'world-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':text,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/world_reference.lua','tests/run_world_reference.py','platform/world.s','src/snes.c']}},indent=2)+'\n')

