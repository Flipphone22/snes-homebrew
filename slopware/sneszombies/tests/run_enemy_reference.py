from pathlib import Path
import hashlib,json,os,subprocess,shutil
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build'
cc='C:/msys64/mingw64/bin/gcc.exe'
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH'];env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/enemy_reference.c','src/game_ui.c','src/cold.c','src/save.c','-o',str(out/'enemy_reference.exe')],cwd=ROOT,env=env,check=True)
subprocess.run([str(out/'enemy_reference.exe'),str(out/'enemy-reference.bin')],env=env,check=True)
rom_sha=hashlib.sha256((out/'optimized/SNESZombies.sfc').read_bytes()).hexdigest()
isolated=out/'mesen-session/SNESZombies-reference.sfc';shutil.copyfile(out/'optimized/SNESZombies.sfc',isolated)
result=out/'enemy-reference-result.txt';result.unlink(missing_ok=True)
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=120','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/enemy_reference.lua'),str(isolated)],env=env,check=True,timeout=150,creationflags=subprocess.CREATE_NO_WINDOW)
message=result.read_text();print(message);assert message.startswith('PASS'),message
(out/'enemy-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':rom_sha,'result':message.strip(),'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/enemy_reference.c','tests/enemy_reference.lua','tests/run_enemy_reference.py','platform/simulation.s','src/game.c']}},indent=2)+'\n')
