"""Run the pre-change cartridge with the same pinned settings and fixture."""
from pathlib import Path
import hashlib,json,os,re,subprocess,zipfile
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build'
archive=out/'before-performance-third-pass.zip'
with zipfile.ZipFile(archive) as z:
    assert z.read('src/game.h')==(ROOT/'src/game.h').read_bytes(),'last-release Game layout changed'
    rom=z.read('build/SNESZombies.sfc');map_text=z.read('build/SNESZombies.map').decode()
symbols={}
for line in map_text.splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
    if m:symbols[m[2]]=int(m[1],16)
(out/'last-release-symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
script=(ROOT/'tests/perf.lua').read_text().replace('/build/symbols.lua','/build/last-release-symbols.lua').replace('/build/perf-result.txt','/build/perf-last-release-result.txt')
(out/'perf-last-release.lua').write_text(script)
session=out/'mesen-session';session.mkdir(exist_ok=True);isolated=session/'SNESZombies-last-release.sfc';isolated.write_bytes(rom)
result=out/'perf-last-release-result.txt';result.unlink(missing_ok=True)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=150','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(out/'perf-last-release.lua'),str(isolated)],env=env,check=True,timeout=175,creationflags=subprocess.CREATE_NO_WINDOW)
text=result.read_text();print(text);cases=[]
for line in text.splitlines():
    count,ticks=map(int,re.match(r'(\d+) enemies, firing: (\d+) ticks',line).groups())
    cases.append({'enemies':count,'ticks':ticks,'video_frames':600,'ticks_per_second':ticks/10,'movement':'moving' if ' moving;' in line else 'stationary'})
assert len(cases)==7
(out/'performance-last-release.json').write_text(json.dumps({'status':'passed','rom_sha256':hashlib.sha256(rom).hexdigest(),'cases':cases,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/perf.lua','tests/run_perf_last_release.py','build/before-performance-third-pass.zip']}},indent=2)+'\n')
