"""Repeatable firing benchmarks against the compiled cartridge."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,zipfile
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build'
args=argparse.ArgumentParser();args.add_argument('--previous',action='store_true');args=args.parse_args()
archive=out/'before-performance-ninth-pass.zip'
if args.previous:
    with zipfile.ZipFile(archive) as z:rom_bytes=z.read('build/SNESZombies.sfc');mapping=z.read('build/SNESZombies.map').decode()
else:rom_bytes=(out/'optimized/SNESZombies.sfc').read_bytes();mapping=(out/'optimized/SNESZombies.map').read_text()
prefix='survival-previous' if args.previous else 'survival'
symbols={}
for line in mapping.splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
    if m:symbols[m[2]]=int(m[1],16)
(out/(prefix+'-symbols.lua')).write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom_bytes).hexdigest()
session=out/'mesen-session';session.mkdir(exist_ok=True)
isolated=session/('SNESZombies-'+prefix+'.sfc');isolated.write_bytes(rom_bytes)
result=out/(prefix+'-perf-result.txt');result.unlink(missing_ok=True);proof_path=out/(prefix+'-proof.json');proof_path.unlink(missing_ok=True)
script=(ROOT/'tests/survival_perf.lua').read_text().replace('/build/survival-','/build/'+prefix+'-')
script_path=out/(prefix+'-fixture.lua');script_path.write_text(script)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=240','--snes.port1.type=SnesController','--snes.port2.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(script_path),str(isolated)],env=env,timeout=270,check=True,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
if not args.previous:assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha
text=result.read_text();print(text);cases=[]
for line in text.splitlines():
 weapon,ticks=map(int,re.search(r'\bweapon=(\d+).*firing: (\d+) ticks',line).groups())
 clocks={int(k):int(v) for k,v in re.findall(r'(\d+)=(\d+)',line.split('master_clocks=')[1])}
 cases.append({'weapon':weapon,'ticks':ticks,'video_frames':1200,'ticks_per_second':ticks/20,'presentations':int(re.search(r'presentations=(\d+)',line)[1]),'presentations_per_second':int(re.search(r'presentations=(\d+)',line)[1])/20,'catchup_updates':int(re.search(r'catchup_updates=(\d+)',line)[1]),'clock_resyncs':int(re.search(r'clock_resyncs=(\d+)',line)[1]),'min_alive':int(re.search(r'min_alive=(\d+)',line)[1]),'kills':int(re.search(r'kills=(\d+)',line)[1]),'p2_motion':int(re.search(r'p2_motion=(\d+)',line)[1]),'p2_weapon':int(re.search(r'p2_weapon=(\d+)',line)[1]),'p2_ammo':int(re.search(r'p2_ammo=(\d+)',line)[1]),'elapsed_master_clocks':int(re.search(r'elapsed_master_clocks=(\d+)',line)[1]),'max_bullets':int(re.search(r'max_bullets=(\d+)',line)[1]),'stage_master_clocks':clocks})
assert len(cases)==2
(out/(prefix+'-report.json')).write_text(json.dumps({'status':'passed','rom_sha256':sha,'cases':cases,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/survival_perf.lua','tests/run_survival_perf.py']+(['build/before-performance-ninth-pass.zip'] if args.previous else [])}},indent=2)+'\n')
