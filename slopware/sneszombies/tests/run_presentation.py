"""Repeatable firing benchmarks against the compiled cartridge."""
from pathlib import Path
import hashlib,json,os,re,shutil,subprocess
ROOT=Path(__file__).resolve().parents[1]
out=ROOT/'build'
symbols={}
for line in (out/'optimized/SNESZombies.map').read_text().splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
    if m:symbols[m[2]]=int(m[1],16)
(out/'presentation-symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest()
session=out/'mesen-session';session.mkdir(exist_ok=True)
isolated=session/'SNESZombies-presentation.sfc';shutil.copyfile(rom,isolated)
result=out/'presentation-perf-result.txt';result.unlink(missing_ok=True);(out/'presentation-proof.json').unlink(missing_ok=True)
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=240','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/presentation.lua'),str(isolated)],env=env,timeout=270,check=True,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha
text=result.read_text();print(text);proof=json.loads((out/'presentation-proof.json').read_text());assert proof['status']=='passed' and (proof['reused_vblanks']>0 or proof.get('asynchronous'));print('PASS late VBlank reuse:',proof['reused_vblanks'],'presentations; all video DMA, scroll and display-enable writes stayed in VBlank')
cases=[]
for line in text.splitlines():
    count,ticks=map(int,re.match(r'(\d+) enemies, firing: (\d+) ticks',line).groups())
    clocks={int(k):int(v) for k,v in re.findall(r'(\d+)=(\d+)',line.split('master_clocks=')[1])}
    cases.append({'enemies':count,'ticks':ticks,'video_frames':600,'ticks_per_second':ticks/10,'movement':'moving' if ' moving;' in line else 'stationary','stage_master_clocks':clocks})
assert len(cases)==7
(out/'presentation-report.json').write_text(json.dumps({'status':'passed','reused_vblanks':proof['reused_vblanks'],'rom_sha256':sha,'cases':cases,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/perf.lua','tests/presentation.lua','tests/run_presentation.py','src/snes.c','platform/hud.s']}},indent=2)+'\n')
