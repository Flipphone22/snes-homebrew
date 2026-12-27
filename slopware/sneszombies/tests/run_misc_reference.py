from pathlib import Path
import hashlib,json,os,re,subprocess,zipfile
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build'
# Inject packed Game snapshots at the render boundary, then compare hardware
# sprite lists and scanline admission byte for byte against the old C renderer.
fixtures=[]
for n in range(96):
 b=bytearray(3786)
 def byte(a,v):b[a]=v%256
 def word(a,v):b[a:a+2]=(v%65536).to_bytes(2,'little')
 tick=n if n<12 else (n*997)%65536
 word(4,tick);byte(20,1);byte(21,n%3);word(8,1+n*7);word(12,(n*137)%4000);byte(24,1)
 cx=(n%3)*64;cy=(n%4)*48;word(32,cx);word(34,cy)
 for i in range(2):
  p=1668+i*36;word(p,cx+128+i*20);word(p+2,cy+80+i*8);byte(p+4,(n+i)%8);byte(p+5,0 if n%11==0 else 100);byte(p+8,n%5);byte(3259+i,(n+i)%4)
 for i in range(24):
  a=2796+i*11;word(a,cx+((i*31+n*7)%300)-24);word(a+2,cy+((i*17+n*11)%230)-24)
  byte(a+4,[-3,0,3][i%3]);byte(a+5,[-3,0,3][(i//3)%3]);byte(a+6,30 if i%7 else 0);byte(a+7,(i+n)%12);byte(a+8,i%3);byte(a+9,(i+n)%24)
  a=3060+i*8;word(a,cx+((i*23+n*13)%304)-24);word(a+2,cy+((i*19+n*3)%224)-24);byte(a+4,(i*3+n)%15-7);byte(a+5,(i*5+n)%15-7);byte(a+7,(i+n)%2);byte(a+6,1+(i+n)%(16 if b[a+7] else 10))
 fixtures.append(b)
(out/'misc-reference.bin').write_bytes(b''.join(fixtures))
enemy_fixtures=[]
for n,base in enumerate(fixtures):
 b=bytearray(base);word(4,1+4*n)
 for i in range(24):byte(2796+i*11+6,0);byte(3060+i*8+6,0)
 for i in range(96):
  a=1740+i*11;word(a,(i*31+n*7)%560-24);word(a+2,(i*17+n*5)%432-24);byte(a+4,120);byte(a+5,i%9==0);byte(a+10,4 if i%7==0 else 0)
 if n>=84:
  cx=int.from_bytes(b[32:34],'little');cy=int.from_bytes(b[34:36],'little');byte(21,2)
  for i in range(2):
   a=1668+i*36;word(a,cx+16+i*32);word(a+2,cy+8);byte(a+5,100);byte(a+8,0)
  for i in range(24):
   j=i+2;a=2796+i*11;word(a,cx+16+(j%4)*32);word(a+2,cy+8+(j//4)*16);byte(a+4,3);byte(a+5,0);byte(a+6,4);byte(a+7,0);byte(a+8,0)
  for i in range(6):
   j=i+26;a=3060+i*8;word(a,cx+16+(j%4)*32);word(a+2,cy+8+(j//4)*16);byte(a+6,16);byte(a+7,1)
  for i in range(96):
   a=1740+i*11;word(a,cx+8+(i%12)*20);word(a+2,cy+8+(i//12)*16);byte(a+5,0);byte(a+10,0)
 enemy_fixtures.append(b)
(out/'enemy-render-fixtures.bin').write_bytes(b''.join(enemy_fixtures))

from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
outputs=[]
for variant in ['baseline','current']:
 if variant=='baseline':
  with zipfile.ZipFile(out/'before-performance-second-pass.zip') as z:
   assert z.read('src/game.h')==(ROOT/'src/game.h').read_bytes()
   rom=z.read('build/SNESZombies.sfc');mapping=z.read('build/SNESZombies.map').decode();members=8 if b'member[8]' in z.read('src/render.c') else 4
 else:rom=(out/'optimized/SNESZombies.sfc').read_bytes();mapping=(out/'optimized/SNESZombies.map').read_text();members=8
 (out/'misc-cluster-layout.lua').write_text('return {size=%d,count=%d}'%(members+6,members+4))
 symbols={}
 for line in mapping.splitlines():
  m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
  if m:symbols[m[2]]=int(m[1],16)
 (out/'misc-symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
 isolated=out/('mesen-session/SNESZombies-misc-'+variant+'.sfc');isolated.write_bytes(rom)
 (out/'misc-result.bin').unlink(missing_ok=True)
 subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=90','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/misc_reference.lua'),str(isolated)],env=env,check=True,timeout=110,creationflags=subprocess.CREATE_NO_WINDOW)
 outputs.append((out/'misc-result.bin').read_bytes())
a,b=outputs
assert len(a)==96*(574*2+3786) and len(b)==len(a),(len(a),len(b))
for i,(x,y) in enumerate(zip(a,b)):
 # Projectile art deliberately changed. Preserve exact admission, positions,
 # player/effect graphics, and palette/priority bits; the dedicated cartridge
 # weapon test checks each new directional tile and rocket flip separately.
 record=i//574;at=i%574
 if i>=96*574+96*3786:
  record=(i-96*574-96*3786)//574;at=(i-96*574-96*3786)%574
 elif i>=96*574:
  record=-1
 if record>=0 and at<512 and at%4 in (2,3):
  base=i-at+at//4*4
  if a[base+1]<240 and a[base+2] in (192,194,196,198,232,234,236):
   if at%4==3:assert (x^y)&0x3f==0,(i,'projectile palette/priority changed')
   continue
 assert x==y,f'output byte {i}: old C {x}, native {y}'
message='PASS 96 object renders and 96 enemy renders preserve positions/admission/player/effect graphics; changed projectile tiles separately verified; 96 effects fixtures match every Game byte against previous C'
print(message)
(out/'misc-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':hashlib.sha256(rom).hexdigest(),'result':message,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/run_misc_reference.py','tests/misc_reference.lua','platform/objects.s','platform/enemies.s','platform/graphics.s','platform/hud.s','src/render.c','src/game.c','build/before-performance-second-pass.zip']}},indent=2)+'\n')
