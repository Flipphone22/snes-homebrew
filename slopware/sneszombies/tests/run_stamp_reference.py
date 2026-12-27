from pathlib import Path
import hashlib,json,os,re,shutil,subprocess
from PIL import Image
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build'
symbols={}
for line in (out/'optimized/SNESZombies.map').read_text().splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
    if m:symbols[m[2]]=int(m[1],16)
rom=(out/'optimized/SNESZombies.sfc').read_bytes();sha=hashlib.sha256(rom).hexdigest()
start=symbols['cluster_blit']-0x8000;end=rom.index(b'\xab\xe2\x30\x60',start,start+128)
symbols.update(stamp_entry=0x800000+symbols['cluster_blit'],stamp_done=0x808000+end)
(out/'stamp-symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
session=out/'mesen-session';session.mkdir(exist_ok=True);isolated=session/'SNESZombies-stamps.sfc';shutil.copyfile(out/'optimized/SNESZombies.sfc',isolated)
result=out/'stamp-reference-result.txt';result.unlink(missing_ok=True)
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=90','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/stamp_reference.lua'),str(isolated)],env=env,check=True,timeout=110,creationflags=subprocess.CREATE_NO_WINDOW)
message=result.read_text();print(message);assert message.startswith('PASS'),message
data=(out/'stamp-reference.bin').read_bytes();assert len(data)==256*512
actors=Image.open(ROOT/'assets/sprites.png').resize((128,128),Image.Resampling.NEAREST)
for case in range(256):
    source=case//8;dy=case%8;frame=[20,21,28,29][source//8];shift=source%8
    for y in range(32):
        for x in range(32):
            at=case*512+((y//8)*4+x//8)*32+(y%8)*2
            actual=sum(((data[at+(p//2)*16+p%2]>>(7-x%8))&1)<<p for p in range(4))
            pixel=actors.getpixel(((frame%8)*16+x-shift,(frame//8)*16+y-dy)) if shift<=x<shift+16 and dy<=y<dy+16 else 0
            expected=pixel or 15
            assert actual==expected,(case,x,y,expected,actual)
assert hashlib.sha256((out/'optimized/SNESZombies.sfc').read_bytes()).hexdigest()==sha
message='PASS all 256 compiled stamp variants match sprite pixels over an opaque background'
print(message)
(out/'stamp-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':message,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/stamp_reference.lua','tests/run_stamp_reference.py','tools/stamps.py','platform/graphics.s','assets/sprites.png']}},indent=2)+'\n')
