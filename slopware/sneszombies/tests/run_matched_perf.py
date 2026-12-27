from pathlib import Path
import argparse,hashlib,json,os,re,subprocess,zipfile
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build'
ap=argparse.ArgumentParser();ap.add_argument('--previous',action='store_true');args=ap.parse_args()
if args.previous:
 with zipfile.ZipFile(out/'before-performance-ninth-pass.zip')as z:raw=z.read('build/SNESZombies.sfc');mapping=z.read('build/SNESZombies.map').decode()
else:raw=(out/'optimized/SNESZombies.sfc').read_bytes();mapping=(out/'optimized/SNESZombies.map').read_text()
prefix='matched-previous'if args.previous else'matched';symbols={}
for line in mapping.splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
 if m:symbols[m[2]]=int(m[1],16)
(out/(prefix+'-symbols.lua')).write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
script=out/(prefix+'-fixture.lua');script.write_text((ROOT/'tests/matched_perf.lua').read_text().replace('matched-',prefix+'-'))
rom=out/('mesen-session/SNESZombies-'+prefix+'.sfc');rom.write_bytes(raw)
result=out/(prefix+'-result.json');result.unlink(missing_ok=True)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=240','--snes.port1.type=SnesController','--snes.port2.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(script),str(rom)],env=env,timeout=270,check=True,creationflags=subprocess.CREATE_NO_WINDOW)
cases=json.loads(result.read_text());states=(out/(prefix+'-states.bin')).read_bytes();assert len(cases)==2 and len(states)==3786*2
for i,case in enumerate(cases):case['ticks_per_second']=case['ticks']*60*357366/case['master_clocks'];case['presentations_per_second']=case['presentations']*60*357366/case['master_clocks'];case['state_sha256']=hashlib.sha256(states[i*3786:(i+1)*3786]).hexdigest()
sha=hashlib.sha256(raw).hexdigest()
if not args.previous:assert hashlib.sha256((out/'optimized/SNESZombies.sfc').read_bytes()).hexdigest()==sha
print(cases)
files=['tests/matched_perf.lua','tests/run_matched_perf.py','assets/maps.bin']+(['build/before-performance-ninth-pass.zip']if args.previous else['src/game.c','platform/grid.s'])
(out/(prefix+'-report.json')).write_text(json.dumps({'status':'passed','rom_sha256':sha,'cases':cases,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest()for p in files}},indent=2)+'\n')
