from pathlib import Path
from _symbols import write_symbols
import hashlib,json,os,shutil,subprocess
r=Path(__file__).resolve().parents[1];out=r/'build';rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest();isolated=out/'mesen-session/SNESZombies-feature-native.sfc';shutil.copyfile(rom,isolated)
write_symbols(r)
mapping=(r/'build/optimized/SNESZombies.map').read_text();addresses=[]
for name in ('menu_pad.0','menu_pad.1'):
 import re
 match=re.search(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+'+re.escape(name)+r'\s*$',mapping,re.M);assert match,name;addresses.append(int(match[1],16))
(out/'feature-input.lua').write_text('return {'+','.join(map(str,addresses))+'}\n')
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(r).replace('\\','/');result=out/'feature-native-result.txt';result.unlink(missing_ok=True)
p=subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.spcClockSpeedAdjustment=0','--timeout=120','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(r/'tests/feature_native.lua'),str(isolated)],env=env,timeout=150,creationflags=subprocess.CREATE_NO_WINDOW)
message=result.read_text();print(message);assert p.returncode==0 and message.startswith('PASS');assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha
files=['src/game.c','src/game_ui.c','platform/world.s','tools/assets.py','tests/feature_native.lua','tests/run_feature_native.py']
(out/'feature-native-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':message.strip(),'sources':{f:hashlib.sha256((r/f).read_bytes()).hexdigest()for f in files}},indent=2)+'\n')
