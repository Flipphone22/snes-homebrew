from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,zipfile
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build';symbols={}
ap=argparse.ArgumentParser();ap.add_argument('--previous',action='store_true');args=ap.parse_args()
archive=out/'before-performance-seventh-pass.zip'
if args.previous:
 with zipfile.ZipFile(archive)as z:raw=z.read('build/SNESZombies.sfc');mapping=z.read('build/SNESZombies.map').decode()
else:raw=(out/'optimized/SNESZombies.sfc').read_bytes();mapping=(out/'optimized/SNESZombies.map').read_text()
prefix='grid-reference-previous'if args.previous else'grid-reference'
for line in mapping.splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
 if m:symbols[m[2]]=int(m[1],16)
(out/(prefix+'-symbols.lua')).write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
sha=hashlib.sha256(raw).hexdigest();rom=out/('mesen-session/SNESZombies-'+prefix+'.sfc');rom.write_bytes(raw)
proof=out/(prefix+'-proof.json');proof.unlink(missing_ok=True)
script=out/(prefix+'-fixture.lua');script.write_text((ROOT/'tests/grid_reference.lua').read_text().replace('/build/grid-reference-','/build/'+prefix+'-'))
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=240','--snes.port1.type=SnesController','--snes.port2.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(script),str(rom)],env=env,timeout=270,check=True,creationflags=subprocess.CREATE_NO_WINDOW)
if not args.previous:assert hashlib.sha256((out/'optimized/SNESZombies.sfc').read_bytes()).hexdigest()==sha
result=json.loads(proof.read_text());assert args.previous or result['bulk_rebuilds']<=8,result;print('PASS incremental grid matches full rebuild after every query, including exact collision order:',result)
(out/(prefix+'-report.json')).write_text(json.dumps({'status':'passed','rom_sha256':sha,'proof':result,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest()for p in ['tests/grid_reference.lua','tests/run_grid_reference.py','tests/survival_perf.lua']+(['build/before-performance-seventh-pass.zip']if args.previous else ['platform/grid.s','platform/simulation.s','src/game.c'])}},indent=2)+'\n')
