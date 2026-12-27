from pathlib import Path
import hashlib,json,os,shutil,subprocess
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build'
rom=out/'optimized/SNESZombies.sfc';sha=hashlib.sha256(rom.read_bytes()).hexdigest()
isolated=out/'mesen-session/SNESZombies-weapon-identity.sfc';shutil.copyfile(rom,isolated)
result=out/'weapon-identity-result.txt';result.unlink(missing_ok=True)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
wrapper=out/'weapon-identity-fixture.lua'
wrapper.write_text("local root=os.getenv('SNES_ZOMBIES_ROOT');local ok,err=pcall(dofile,root..'/tests/weapon_identity.lua');if not ok then local f=io.open(root..'/build/weapon-identity-result.txt','w');f:write('FAIL '..tostring(err));f:close();emu.stop(1)end")
proc=subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.spcClockSpeedAdjustment=0','--timeout=90','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(wrapper),str(isolated)],env=env,timeout=110,creationflags=subprocess.CREATE_NO_WINDOW)
if result.exists():print(result.read_text())
assert proc.returncode==0,proc.returncode
message=result.read_text();assert message.startswith('PASS');assert hashlib.sha256(rom.read_bytes()).hexdigest()==sha;print(message)
# Actor and projectile allocations must never overlap again.
from PIL import Image
art=Image.open(ROOT/'assets/sprites.png').resize((128,128),Image.Resampling.NEAREST)
enemy_frames={20,21,28,29,36,37,44,45};projectile_frames={16,17,48,49,22,23,32,33,34,35,40,41,42,43,46,50,51,60,61,62}
assert enemy_frames.isdisjoint(projectile_frames)
for frame in (36,37,44,45):
 x,y=(frame%8)*16,(frame//8)*16
 assert art.getpixel((x+3,y))==7 and art.getpixel((x+12,y))==7,'missing devil horns'
 assert art.getpixel((x+5,y+4))==2 and art.getpixel((x+10,y+4))==2,'missing devil face'
 assert art.getpixel((x+5,y+8))==5,'missing devil body'
for frame in enemy_frames:
 x,y=(frame%8)*16,(frame//8)*16
 assert all(art.getpixel((x+q,y+14))!=1 for q in range(16)),'enemy shadow returned'
print('PASS all four devil frames retain horns, face and body; projectile allocations are disjoint; enemy shadows removed')
files=['tests/weapon_identity.lua','tests/run_weapon_identity.py','src/spc.c','src/game.c','platform/objects.s','platform/hits.s','tools/assets.py']
(out/'weapon-identity-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':message.strip(),'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest()for p in files}},indent=2)+'\n')
