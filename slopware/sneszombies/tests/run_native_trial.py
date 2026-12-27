from pathlib import Path
import hashlib,json,os,subprocess,shutil
r=Path(__file__).resolve().parents[1];out=r/'build';rom=out/'native/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest();shutil.copyfile(out/'native/symbols.lua',out/'native-trial-symbols.lua');(out/'native-trial-base.lua').write_text((r/'tests/matched_perf.lua').read_text().replace('matched-','native-trial-'))
for n in ['native-trial-result.json','native-contract-proof.json']:(out/n).unlink(missing_ok=True)
isolated=out/'mesen-session/SNESZombies-native-trial.sfc';shutil.copyfile(rom,isolated);env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(r).replace('\\','/')
p=subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=240','--snes.port1.type=SnesController','--snes.port2.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(r/'tests/native_contract.lua'),str(isolated)],env=env,timeout=270,creationflags=subprocess.CREATE_NO_WINDOW)
if(out/'native-contract-proof.json').exists():print((out/'native-contract-proof.json').read_text())
assert p.returncode==0,p.returncode
cases=json.loads((out/'native-trial-result.json').read_text())
for c in cases:c['displayed_fps']=c['presentations']*60*357366/c['master_clocks'];c['updates_per_second']=c['ticks']*60*357366/c['master_clocks']
print(cases);proof=json.loads((out/'native-contract-proof.json').read_text());assert proof['calls']>500 and proof['restored_dp']>=proof['calls']-1
assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha
(out/'native-trial-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'proof':proof,'cases':cases,'sources':{f:hashlib.sha256((r/f).read_bytes()).hexdigest()for f in ['native/bridge.s','native/worker.c','native/worker.ld','tests/native_contract.lua','tests/run_native_trial.py','tests/matched_perf.lua']}},indent=2)+'\n')
