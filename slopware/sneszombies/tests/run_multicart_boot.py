from pathlib import Path
import os,subprocess,hashlib,json,shutil
r=Path(__file__).resolve().parents[1];out=r/'build/multicart';rom=out/'SNESCollection.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest();isolated=r/'build/mesen-session/SNESCollection-boot.sfc';shutil.copyfile(rom,isolated);result=out/'boot-result.txt';result.unlink(missing_ok=True)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(r).replace('\\','/')
p=subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=120','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(r/'tests/multicart_boot.lua'),str(isolated)],env=env,timeout=150,creationflags=subprocess.CREATE_NO_WINDOW)
message=result.read_text();print(message);assert p.returncode==0 and message.rstrip().splitlines()[-1].startswith('PASS both'),p.returncode;assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha
(out/'boot-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':message,'sources':{f:hashlib.sha256((r/f).read_bytes()).hexdigest()for f in ['tests/multicart_boot.lua','tests/run_multicart_boot.py','multicart/loader.s','multicart/meta.inc']}},indent=2)+'\n')
