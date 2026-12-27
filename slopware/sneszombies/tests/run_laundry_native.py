from pathlib import Path
import hashlib,json,os,re,shutil,subprocess
r=Path(__file__).resolve().parents[1];out=r/'build/multicart';cc='C:/msys64/mingw64/bin/gcc.exe';env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH'];env['SNES_ZOMBIES_ROOT']=r.as_posix()
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/laundry_native.c','src/game_ui.c','src/cold.c','src/save.c','-o','build/laundry_native.exe'],cwd=r,env=env,check=True)
subprocess.run([str(r/'build/laundry_native.exe'),str(r/'build/laundry-native.bin')],cwd=r,env=env,check=True)
mapping=(r/'build/optimized/SNESZombies.map').read_text();symbols={}
for line in mapping.splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+([\w.]+)\s*$',line)
 if m:symbols[m[2]]=int(m[1],16)
text=(out/'symbols.lua').read_text().rstrip();assert text.endswith('}')
text=text[:-1]+',test_pad0=%d,test_pad1=%d,menu_pad=%d}\n'%(symbols['menu_pad.0'],symbols['menu_pad.1'],symbols['menu_pad.0']);(out/'symbols.lua').write_text(text)
rom=out/'SNESCollection.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest();isolated=r/'build/mesen-session/SNESCollection-laundry.sfc';shutil.copyfile(rom,isolated)
result=out/'laundry-native-result.txt';result.unlink(missing_ok=True)
p=subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=240','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(r/'tests/laundry_native.lua'),str(isolated)],env=env,timeout=270,creationflags=subprocess.CREATE_NO_WINDOW)
message=result.read_text();print(message);assert p.returncode==0 and message.startswith('PASS');assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha
files=['tests/laundry_native.c','tests/laundry_native.lua','tests/run_laundry_native.py','src/game.c','src/game.h','src/cold.c','src/cold.h','platform/bullets.s','platform/shots.s','platform/simulation.s','platform/steer.s','platform/flow.s']
(out/'laundry-native-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':message.strip(),'sources':{f:hashlib.sha256((r/f).read_bytes()).hexdigest()for f in files}},indent=2)+'\n')
