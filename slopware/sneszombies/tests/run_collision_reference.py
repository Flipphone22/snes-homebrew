from pathlib import Path
import hashlib,json,os,re,shutil,struct,subprocess
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build'
maps=[bytearray(768)]
for x,y,t in [(8,8,1),(9,8,2),(8,9,3),(10,9,1),(11,8,3),(7,9,2),(9,10,1)]:maps[0][y*32+x]=t
maps.append(maps[0].copy());maps[1][8*32+8]=0;maps[1][7*32+8]=3;maps[1][9*32+8]=0
(out/'collision-maps.bin').write_bytes(b''.join(maps));queries=[]
for version in range(2):
    for props in range(2):
        for tx,ty in [(8,8),(9,9)]:
            for y in range(16):
                for x in range(16):queries.append((tx*16+x,ty*16+y,props,version))
for props in range(2):
    for x in [-1,0,3,4,507,508,511,512]:
        for y in [-1,0,2,3,380,381,383,384]:queries.append((x&65535,y&65535,props,1))
(out/'collision-queries.bin').write_bytes(b''.join(struct.pack('<HHB',x,y,p|(v<<1)) for x,y,p,v in queries))
symbols={}
for line in (out/'optimized/SNESZombies.map').read_text().splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
    if m:symbols[m[2]]=int(m[1],16)
rom=(out/'optimized/SNESZombies.sfc').read_bytes();sha=hashlib.sha256(rom).hexdigest();start=symbols['native_fits']-0x8000
yes=rom.index(b'\xe2\x30\xa9\x01\x60',start,start+512)+4;no=rom.index(b'\xe2\x30\xa9\x00\x60',start,start+512)+4
symbols.update(collision_entry=0x800000+symbols['native_fits'],collision_yes=0x808000+yes,collision_no=0x808000+no)
(out/'collision-symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
isolated=out/'mesen-session/SNESZombies-collision.sfc';shutil.copyfile(out/'optimized/SNESZombies.sfc',isolated)
result=out/'collision-reference-result.txt';result.unlink(missing_ok=True)
from _symbols import write_symbols
write_symbols(ROOT)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
subprocess.run([__import__('os').environ.get('MESEN','Mesen.exe'),'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=90','--snes.port1.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/collision_reference.lua'),str(isolated)],env=env,check=True,timeout=110,creationflags=subprocess.CREATE_NO_WINDOW)
message=result.read_text();print(message);assert message.startswith('PASS'),message
actual=(out/'collision-reference.bin').read_bytes();assert len(actual)==len(queries)
for i,(x,y,props,version) in enumerate(queries):
    expected=4<=x<508 and 3<=y<381
    if expected:
        cells=[maps[version][(cy//16)*32+cx//16] for cx,cy in [(x-4,y-3),(x+4,y-3),(x-4,y+3),(x+4,y+3)]]
        expected=not any(c==1 or props and c in (2,3) for c in cells)
    assert actual[i]==int(expected),(i,x,y,props,version,expected,actual[i])
assert hashlib.sha256((out/'optimized/SNESZombies.sfc').read_bytes()).hexdigest()==sha
message=f'PASS {len(queries)} cached collision queries match four-corner rules, terrain invalidation and world bounds'
print(message)
(out/'collision-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':sha,'result':message,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/collision_reference.lua','tests/run_collision_reference.py','platform/collision.s','src/game.c','src/cold.c','tools/stamps.py']}},indent=2)+'\n')
