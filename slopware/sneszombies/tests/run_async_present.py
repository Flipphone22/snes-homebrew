from pathlib import Path
import hashlib,json,os,shutil,subprocess
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build';rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest()
shutil.copyfile(out/'symbols.lua',out/'async-symbols.lua');(out/'async-base.lua').write_text((ROOT/'tests/matched_perf.lua').read_text().replace('matched-','async-'))
isolated=out/'mesen-session/SNESZombies-async-proof.sfc';shutil.copyfile(rom,isolated);proof=out/'async-proof.json';proof.unlink(missing_ok=True)
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.spcClockSpeedAdjustment=0','--timeout=240','--snes.port1.type=SnesController','--snes.port2.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/async_present.lua'),str(isolated)],env=env,check=True,timeout=270,creationflags=subprocess.CREATE_NO_WINDOW)
p=json.loads(proof.read_text());assert p['uploads']>100 and p['uploads_during_simulation']>100 and p['presentations']>100,p
assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha;print('PASS NMI/channel-7 DMA, scroll and display writes stay in VBlank; immutable camera snapshots; simulation/DMA overlap',p)
files=['src/main.c','src/snes.c','src/cold.c','platform/present.s','platform/vectors.s','tests/async_present.lua','tests/run_async_present.py','tests/matched_perf.lua']
(out/'async-present-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'proof':p,'sources':{f:hashlib.sha256((ROOT/f).read_bytes()).hexdigest()for f in files}},indent=2)+'\n')
