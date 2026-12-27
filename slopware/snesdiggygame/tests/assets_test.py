"""Check CC0 sprite/palette conversion and source-pack provenance."""
from pathlib import Path
import hashlib,json,re,struct
from PIL import Image
root=Path(__file__).resolve().parents[1]
header=(root/'src/assets/graphics.h').read_text()
defines={k:int(v) for k,v in re.findall(r'#define (\w+) (\d+)u',header)}
indices=list(map(int,re.findall(r'\d+',header.split('= {')[1].split('}')[0])))
terrain_indices=list(map(int,re.findall(r'\d+',header.split('= {')[2].split('}')[0])))
assert len(terrain_indices)==1024
for region in range(4):
    expected=indices.copy()
    for i,tile in enumerate(list(range(4,16))+list(range(21,27))):
        expected[tile]=indices[144+region*18+i]
    expected[20]=indices[228+region]
    assert terrain_indices[region*256:(region+1)*256]==expected,'Regional world-ID lookup'
data=(root/'src/assets/graphics.bin').read_bytes()
assert len(indices)==256
source=Image.open(root/'assets/snes/terrain.png').convert('RGBA')
pal=struct.unpack_from('<256H',data,defines['PAL_OFFSET'])
def rgb(color):return ((color&31)*8,((color>>5)&31)*8,((color>>10)&31)*8)
def pixel(start,x,y):
    bit=7-x%8
    return sum(((data[start+(plane//2)*16+(y%8)*2+plane%2]>>bit)&1)<<plane for plane in range(4))
for n in range(256):
    for y in range(16):
        for x in range(16):
            tile=(indices[n]&1023)+(y//8)*2+x//8;start=tile*32
            got=pixel(start,x,y);group=(indices[n]>>10)&7
            want=source.getpixel(((n%16)*16+x,(n//16)*16+y))
            assert bool(got)==bool(want[3]),(n,x,y,'alpha')
            if got:assert rgb(pal[group*16+got])==want[:3],(n,x,y,'color')
            assert group not in (1,5),'Art overlaps HUD or lighting palettes'
objects=Image.open(root/'assets/snes/machine.png').convert('RGBA')
manifest=json.loads((root/'assets/snes/manifest.json').read_text())
assert manifest['object_frames']==25 and objects.width==25*16
for n in range(manifest['object_frames']):
    for y in range(16):
        for x in range(16):
            tile=(n//8)*32+(n%8)*2+(y//8)*16+x//8
            got=pixel(defines['OBJ_OFFSET']+tile*32,x,y)
            want=objects.getpixel((n*16+x,y))
            assert bool(got)==bool(want[3]),(n,x,y,'OBJ alpha')
            if got:assert rgb(pal[128+got])==want[:3],(n,x,y,'OBJ color')
ore_ids=list(range(4,16))+list(range(21,27))
assert len({source.crop((n%16*16,n//16*16,n%16*16+16,n//16*16+16)).tobytes() for n in ore_ids})==18
regions=[]
for region in range(4):
    images=[source.crop((n%16*16,n//16*16,n%16*16+16,n//16*16+16)).tobytes()
            for n in range(128+region*4,132+region*4)]
    assert len(set(images))==4,('indistinct terrain variants',region)
    regions.append(b''.join(images))
assert len(set(regions))==4,'Depth regions must have distinct packed art'
for region in range(4):
    n=228+region
    assert indices[n]>>10==indices[128+region*4]>>10
    for y in range(16):
        for x in range(16):
            tile=(indices[n]&1023)+(y//8)*2+x//8
            assert pixel(tile*32,x,y)<=4,'Boulder uses mineral colors instead of local rock shades'
assert len({source.crop((n%16*16,n//16*16,n%16*16+16,n//16*16+16)).tobytes() for n in range(228,232)})==4
assert len({objects.crop((n*16,0,n*16+16,16)).tobytes() for n in range(16,25)})==9
# Check the actual quantized backing, not just the source PNG or palette ID.
# Minerals must retain the same colors across regions; their exposed rock
# must be pixel-identical to that region's neighboring dirt tile.
import sys
sys.path.insert(0,str(root/'python'))
from cc0_art import make_art
overlays=make_art()[3]
def art(n):return source.crop((n%16*16,n//16*16,n%16*16+16,n//16*16+16))
for region in range(4):
    rock=art(128+region*4)
    variants=[]
    for i,overlay in enumerate(overlays):
        ore=art(144+region*18+i);upper=art(144+i)
        variants.append(ore.tobytes())
        for y in range(16):
            for x in range(16):
                want=upper if overlay.getpixel((x,y))[3]>=128 else rock
                assert ore.getpixel((x,y))==want.getpixel((x,y)),('ore backing/mineral mismatch',region,i,x,y)
    assert len(set(variants))==18,('indistinct regional ores',region)
assert len(data)<=32768 and defines['BG_BYTES']<=0x4000
assert defines['OBJ_OFFSET']==defines['BG_BYTES']
assert defines['FONT_OFFSET']==defines['OBJ_OFFSET']+defines['OBJ_BYTES']
assert defines['PAL_OFFSET']+512==len(data)
assert defines['FONT_BYTES']<=0x2000,'BG3 font and title exceed their VRAM allocation'
assert struct.unpack_from('<H',data,defines['PAL_OFFSET']+128*2+10*2)[0]!=0
for package in json.loads((root/'assets/cc0/manifest.json').read_text()):
    assert package['license']=='CC0-1.0'
    for path,digest in package['sha256'].items():
        assert hashlib.sha256((root/'assets/cc0'/path).read_bytes()).hexdigest()==digest,path
print('PASS assets: all CC0 terrain/OBJ pixels, palettes, 72 biome-matched ore variants, VRAM layout, source provenance hashes')
