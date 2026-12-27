from pathlib import Path
import hashlib,json,os,re,shutil,subprocess,zipfile
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build';from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
archive=out/'before-performance-fifth-pass.zip'
fixture=[]
for n in range(96):
 b=bytearray(3786)
 def byte(a,v):b[a]=v%256
 def word(a,v):b[a:a+2]=(v%65536).to_bytes(2,'little')
 group=n//4;mode=(n//16)%3
 word(4,1);word(8,group*5+1+n%4);word(12,(n%4)*15);byte(20,1);byte(21,mode);byte(22,(n//8)%18);byte(24,1+n//8)
 b[0:4]=[0,9999999,10000000,4294967295][n%4].to_bytes(4,'little');word(25,18-n%4);byte(28,1);byte(29,9);byte(3253,1);byte(3255,1);byte(3258,2)
 byte(3575,28);byte(3576,20);byte(3577,80 if group%3==0 else 0);byte(3578,2);byte(3580,5+(n%4)*25)
 for i in range(2):
  at=1668+i*36;word(at,232+i*40);word(at+2,200);byte(at+5,0 if group%5==0 and n%4==3 else 100-group%7-n%4);weapon=(group+i)%10;byte(at+6,weapon);byte(at+8,90);byte(at+10,(9 if i==0 else 4) if n%4==3 else 0)
  for w in range(10):word(at+11+w*2,123)
  word(at+11+weapon*2,[0,1,400,1200][n%4])
 fixture.append(b)
(out/'hud-reference.bin').write_bytes(b''.join(fixture))
rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest();outputs=[]
for previous in [True,False]:
 if previous:
  with zipfile.ZipFile(archive) as z:raw=z.read('build/SNESZombies.sfc');mapping=z.read('build/SNESZombies.map').decode()
 else:raw=rom.read_bytes();mapping=(out/'optimized/SNESZombies.map').read_text()
 symbols={}
 for line in mapping.splitlines():
  m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
  if m:symbols[m[2]]=int(m[1],16)
 (out/'hud-reference-symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
 isolated=out/('mesen-session/SNESZombies-hud-'+('previous' if previous else 'current')+'.sfc');isolated.write_bytes(raw)
 result=out/'hud-reference-result.txt';result.unlink(missing_ok=True)
 subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=60','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/hud_reference.lua'),str(isolated)],env=env,check=True,timeout=80,creationflags=subprocess.CREATE_NO_WINDOW)
 assert result.read_text().startswith('PASS'),result.read_text();outputs.append((out/'hud-reference-output.bin').read_bytes())
assert len(outputs[0])==96*384 and outputs[0]==outputs[1],next((i for i,(a,b)in enumerate(zip(*outputs))if a!=b),None)
assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha
message='PASS 96 HUD states match every tile byte against full redraw, including ammo-only changes, clamping, inactive ammo, weapons, both players and deathmatch frags';print(message)
(out/'hud-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':message,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/hud_reference.lua','tests/run_hud_reference.py','platform/hud.s','src/render.c','build/before-performance-fifth-pass.zip']}},indent=2)+'\n')
