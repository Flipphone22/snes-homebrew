from pathlib import Path
import hashlib,json,os,subprocess,shutil
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build'
cc='C:/msys64/mingw64/bin/gcc.exe'
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH'];env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/bullet_reference.c','src/game_ui.c','src/cold.c','src/save.c','-o',str(out/'bullet_reference.exe')],cwd=ROOT,env=env,check=True)
subprocess.run([str(out/'bullet_reference.exe'),str(out/'bullet-reference.bin')],env=env,check=True)
rom_sha=hashlib.sha256((out/'optimized/SNESZombies.sfc').read_bytes()).hexdigest()
isolated=out/'mesen-session/SNESZombies-reference.sfc';shutil.copyfile(out/'optimized/SNESZombies.sfc',isolated)
result=out/'bullet-reference-result.txt';result.unlink(missing_ok=True)
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=60','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/bullet_reference.lua'),str(isolated)],env=env,check=True,timeout=80,creationflags=subprocess.CREATE_NO_WINDOW)
message=result.read_text();print(message);assert message.startswith('PASS'),message
(out/'bullet-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':rom_sha,'result':message.strip(),'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/bullet_reference.c','tests/bullet_reference.lua','tests/run_bullet_reference.py','platform/bullets.s','platform/blast.s','platform/hits.s','platform/objects.s','platform/grid.s','src/game.c']}},indent=2)+'\n')
