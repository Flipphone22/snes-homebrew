"""Repeatable firing benchmarks against the compiled cartridge."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,zipfile
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build'
args=argparse.ArgumentParser();args.add_argument('--previous',action='store_true');args=args.parse_args()
archive=out/'before-performance-fifth-pass.zip'
if args.previous:
    with zipfile.ZipFile(archive) as z:rom_bytes=z.read('build/SNESZombies.sfc');mapping=z.read('build/SNESZombies.map').decode()
else:rom_bytes=(out/'optimized/SNESZombies.sfc').read_bytes();mapping=(out/'optimized/SNESZombies.map').read_text()
prefix='idle-previous' if args.previous else 'idle'
symbols={}
for line in mapping.splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
    if m:symbols[m[2]]=int(m[1],16)
(out/(prefix+'-symbols.lua')).write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom_bytes).hexdigest()
session=out/'mesen-session';session.mkdir(exist_ok=True)
isolated=session/('SNESZombies-'+prefix+'.sfc');isolated.write_bytes(rom_bytes)
result=out/(prefix+'-perf-result.txt');result.unlink(missing_ok=True);proof_path=out/(prefix+'-proof.json');proof_path.unlink(missing_ok=True)
script=(ROOT/'tests/idle_reference.lua').read_text().replace('/build/idle-','/build/'+prefix+'-')
script_path=out/(prefix+'-fixture.lua');script_path.write_text(script)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=240','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(script_path),str(isolated)],env=env,timeout=270,check=True,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
if not args.previous:assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha
proof=json.loads(proof_path.read_text());print(proof)
if not args.previous:assert proof['interrupt_waits']>0,proof
(out/(prefix+'-report.json')).write_text(json.dumps({'status':'passed','rom_sha256':sha,'proof':proof,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/perf.lua','tests/idle_reference.lua','tests/run_idle_reference.py']+(['build/before-performance-fifth-pass.zip'] if args.previous else ['src/snes.c','platform/idle.s','platform/hud.s'])}},indent=2)+'\n')
