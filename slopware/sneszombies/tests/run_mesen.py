from pathlib import Path
from _optional_storage import supplied_storage
import argparse,hashlib,json,os,re,subprocess,shutil
ROOT=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser();ap.add_argument('--mesen',default=__import__('os').environ.get('MESEN','Mesen.exe'));a=ap.parse_args()
symbols={}
for line in (ROOT/'build/optimized/SNESZombies.map').read_text().splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
    if m:symbols[m[2]]=int(m[1],16)
(ROOT/'build/symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
out=ROOT/'build';result=out/'mesen-result.txt';result.unlink(missing_ok=True)
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=str(ROOT).replace('\\','/')
rom_sha256=hashlib.sha256((out/'optimized/SNESZombies.sfc').read_bytes()).hexdigest()
session=out/'mesen-session';session.mkdir(exist_ok=True)
validation_rom=session/'SNESZombies-validation.sfc';validation_rom.write_bytes(supplied_storage((out/'optimized/SNESZombies.sfc').read_bytes()))
proc=subprocess.run([a.mesen,'--testRunner','--doNotSaveSettings','--snes.region=Ntsc','--snes.ppuExtraScanlinesBeforeNmi=0','--snes.ppuExtraScanlinesAfterNmi=0','--snes.spcClockSpeedAdjustment=0','--timeout=180','--snes.port1.type=SnesController','--snes.port2.type=SnesController','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/smoke.lua'),str(validation_rom)],env=env,timeout=210,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
assert hashlib.sha256((out/'optimized/SNESZombies.sfc').read_bytes()).hexdigest()==rom_sha256,'ROM changed during emulator run'
if not result.exists():raise SystemExit('Mesen did not write a result: '+str(proc.returncode))
text=result.read_text();print(text)
if not text.rstrip().endswith('PASS compiled SNES ROM'):raise SystemExit(1)
from PIL import Image

def video_top(im):
    # Mesen can pad its capture above and below the 224-line SNES viewport.
    # The game backdrop is nonblack, so locate it instead of treating all
    # extra lines as a top border.
    return next(y for y in range(im.height) if any(im.getpixel((x,y))!=(0,0,0) for x in range(im.width)))
font=Image.open(ROOT/'assets/font.png').resize((128,256),Image.Resampling.NEAREST)
def check_glyph_backgrounds(name,word,x,y,large=False):
    shot=Image.open(out/(name+'.png')).convert('RGB');top=video_top(shot)
    background=shot.getpixel((25,57+top) if large else (255,15+top));checked=0
    for n,ch in enumerate(word):
        for py in range(16 if large else 8):
            for px in range(16 if large else 8):
                tile=128+(ord(ch)-65)*4+(py//8)*2+px//8 if large else ord(ch)
                value=font.getpixel(((tile%16)*8+px%8,(tile//16)*8+py%8))
                if value==3:
                    assert shot.getpixel((x+n*(16 if large else 8)+px,y+py+top))==background,(name,ch,px,py)
                    checked+=1
    assert checked>0
check_glyph_backgrounds('coop','0000000',144,0)
check_glyph_backgrounds('gameover-opaque','GAMEOVER',64,72,True)
print('PASS HUD and large-letter background pixels match the opaque panel')
terrain=Image.open(ROOT/'assets/terrain.png').resize((128,96),Image.Resampling.NEAREST).convert('RGB')
for name in ['terrain-proof','terrain-return']:
    shot=Image.open(out/(name+'.png')).convert('RGB');top=video_top(shot)
    for i,kind in enumerate([0,1,2,3,4,5,6,8,9]):
        sx=(kind%8)*16;sy=32 if kind>=8 else 0
        for y in range(16):
            for x in range(16):
                expected=terrain.getpixel((sx+x,sy+y));actual=shot.getpixel((16+i*16+x,80+y+top))
                assert max(abs(a-b) for a,b in zip(expected,actual))<=8,(name,kind,x,y,expected,actual)
    for i,kind in enumerate([10,8,12,11,14,13,16,15]):
        for y in range(16):
            for x in range(16):
                expected=terrain.getpixel(((kind%8)*16+x,(kind//8)*32+y));actual=shot.getpixel((i*16+x,64+y+top))
                assert max(abs(a-b) for a,b in zip(expected,actual))<=8,(name,'blood density',kind,x,y)
print('PASS floor, blood and prop pixels match source graphics before and after camera ring-buffer reuse')
shot=Image.open(out/'hud-cache.png').convert('RGB');top=video_top(shot)
blob=(ROOT/'assets/graphics.bin').read_bytes();palette=blob[-512:]
for icon,cx,cy,pal in [(1,0,26,6),(10,2,0,7),(12,16,0,5),(15,10,26,4)]:
    for y in range(16):
        for x in range(16):
            tile=256+icon*4+(y//8)*2+x//8;value=font.getpixel(((tile%16)*8+x%8,(tile//16)*8+y%8));at=(pal*4+value)*2;word=palette[at]|palette[at+1]<<8
            expected=tuple(((word>>shift)&31)*255//31 for shift in [0,5,10]);actual=shot.getpixel((cx*8+x,cy*8+y+top))
            assert max(abs(a-b) for a,b in zip(expected,actual))<=8,('HUD icon',icon,x,y)
print('PASS four accumulating blood densities, both patterns, and actual HUD icon pixels')
from collections import deque
cells=(out/'flow-cells.bin').read_bytes();actual=(out/'flow-result.bin').read_bytes();expected=bytearray([255]*768);seed=12*32+16;expected[seed]=0;todo=deque([seed])
while todo:
    c=todo.popleft();x,y=c%32,c//32
    for xx,yy in [(x,y-1),(x,y+1),(x-1,y),(x+1,y)]:
        n=yy*32+xx
        if 0<=xx<32 and 0<=yy<24 and expected[n]==255 and cells[n]!=1:expected[n]=expected[c]+1;todo.append(n)
assert actual==expected,'Native flow field differs from reference BFS'
print('PASS all 768 native pathfinding distances match reference BFS with stone, barrels and breakable walls')
atlas=(out/'composite-atlas.bin').read_bytes();metadata=json.loads((out/'composites.json').read_text());actors=Image.open(ROOT/'assets/sprites.png').resize((128,128),Image.Resampling.NEAREST)
assert len(metadata['clusters'])==8
assert all(len(c['members'])==4 for c in metadata['clusters'])
assert any(len({e['id']%4 for e in c['members']})>1 for c in metadata['clusters']), 'mixed movement phases were not composited'
all_members=[e for c in metadata['clusters']for e in c['members']]
for i,a in enumerate(all_members):
 for b in all_members[:i]:
  assert (a['x']//16,a['y']//16)!=(b['x']//16,b['y']//16),'composite members share a tile'
  assert abs(a['x']-b['x'])>=12 or abs(a['y']-b['y'])>=12,'composite bodies overlap'
uploaded=(out/'composite-vram.bin').read_bytes()
for c in metadata['clusters']:
    slot=c['slot'];phase=c['phase']
    for label,pixels,base,stride in [('cache',atlas,(phase*8+slot)*16,4),('VRAM',uploaded,phase*128+(slot%4)*4+(slot//4)*64,16)]:
        decoded=Image.new('P',(32,32))
        for y in range(32):
            for x in range(32):
                at=(base+(y//8)*stride+x//8)*32+(y%8)*2
                pixel=sum(((pixels[at+(plane//2)*16+plane%2]>>(7-x%8))&1)<<plane for plane in range(4))
                decoded.putpixel((x,y),pixel)
        matches=False
        for phase in [0,1]:
            expected=Image.new('P',(32,32))
            for e in c['members']:
                idx=(20 if e['x']<metadata['player_x'] else 28)+(phase+e['id'])%2
                for y in range(16):
                    for x in range(16):
                        pixel=actors.getpixel(((idx%8)*16+x,(idx//8)*16+y))
                        if pixel:expected.putpixel((e['x']-8-c['x']+x,e['y']-8-c['y']+y),pixel)
            if decoded.tobytes()==expected.tobytes():matches=True
        assert matches,('Composite planar pixels differ from individual actors',c['slot'],label)
print('PASS native composite atlas matches individual zombie pixels, including shifts and overlaps')

# Menu panels blend with the full-room thumbnail; actor previews keep their full palette.
def rgb5(index):
    word=palette[index*2]|palette[index*2+1]<<8
    return tuple((word>>shift)&31 for shift in (0,5,10))
terrain_indices=Image.open(ROOT/'assets/terrain.png').resize((128,96),Image.Resampling.NEAREST)
rooms=(ROOT/'assets/maps.bin').read_bytes()
for name,room in [('title',0),('map-select',1)]:
    menu=Image.open(out/(name+'.png')).convert('RGB');top=video_top(menu)
    for y in range(64,72):
        for x in range(256):
            kind=rooms[room*768+((y-16)//8)*32+x//8];pixel=terrain_indices.getpixel((kind*8+x%8,80+y%8));bg=rgb5(((room&3)+4)*16+pixel)
            expected=tuple((a+b)//2 for a,b in zip(rgb5(19),bg)) if 16<=x<240 else bg
            actual=tuple(v>>3 for v in menu.getpixel((x,y+top)))
            assert actual==expected,(name,'menu blend',x,y,expected,actual)
for name,pal in [('character-sarge',0),('character-scout',1),('character-doc',6),('character-rook',7)]:
    menu=Image.open(out/(name+'.png')).convert('RGB');top=video_top(menu);matches=False
    for frame in (8,9):
        valid=True
        for y in range(16):
            for x in range(16):
                pixel=actors.getpixel(((frame%8)*16+x,(frame//8)*16+y))
                if pixel and tuple(v>>3 for v in menu.getpixel((208+x,104+y+top)))!=rgb5(128+pal*16+pixel):valid=False
        matches|=valid
    assert matches,(name,'selected actor preview does not match its in-game palette')
print('PASS full-room menu blending and all four selected player sprite palettes')

(out/'emulator-report.json').write_text(json.dumps({'status':'passed','rom_sha256':rom_sha256,'optional_storage_fixture_sha256':hashlib.sha256(validation_rom.read_bytes()).hexdigest(),'results':text.splitlines()+['PASS HUD and large-letter opacity pixels','PASS native planar composite pixels match individual zombies','PASS terrain pixels including blood/charges and camera ring-buffer reuse','PASS native BFS matches reference on all 768 cells'],'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['tests/run_mesen.py','tests/_optional_storage.py','tests/smoke.lua','assets/graphics.bin','assets/zombie-shifts.bin']}},indent=2)+'\n')
