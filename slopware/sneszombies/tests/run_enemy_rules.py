from pathlib import Path
import hashlib,json,os,shutil,subprocess
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build';rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest();isolated=out/'mesen-session/SNESZombies-enemy-rules.sfc';shutil.copyfile(rom,isolated)
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
result=out/'enemy-rules-result.txt';result.unlink(missing_ok=True)
p=subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.spcClockSpeedAdjustment=0','--timeout=120','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/enemy_rules.lua'),str(isolated)],env=env,timeout=150,creationflags=subprocess.CREATE_NO_WINDOW)
message=result.read_text();print(message);assert p.returncode==0 and message.startswith('PASS');assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha
files=['src/game.c','platform/simulation.s','platform/crowd.s','platform/objects.s','tools/assets.py','tests/enemy_rules.lua','tests/run_enemy_rules.py']
(out/'enemy-rules-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':message.strip(),'sources':{f:hashlib.sha256((ROOT/f).read_bytes()).hexdigest()for f in files}},indent=2)+'\n')
