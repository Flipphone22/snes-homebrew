"""Validate the complete BG2 tile atlas, compressed stamps and palette."""
from pathlib import Path
import re,struct
root=Path(__file__).resolve().parents[1]
header=(root/'src/assets/lighting.h').read_text()
defs={k:int(v) for k,v in re.findall(r'#define (\w+) (\d+)u',header)}
offsets=list(map(int,header.split('= {')[1].split('}')[0].split(',')))
blob=(root/'src/assets/lighting.bin').read_bytes();pos=defs['LIGHT_GFX_BYTES'];words=[]
while pos<len(blob):
    control=blob[pos];pos+=1;n=(control&127)+1
    if control&128:
        word=struct.unpack_from('<H',blob,pos)[0];pos+=2;words.extend([word]*n)
    else:
        words.extend(struct.unpack_from('<'+'H'*n,blob,pos));pos+=n*2
assert len(words)==defs['LIGHT_MAP_WORDS'] and len(words)*2<=0xa000 and len(blob)<=32768
assert sum((i+1)*w for i,w in enumerate(words))&0xffffffff==defs['LIGHT_MAP_CHECKSUM']
tiles=[]
for t in range(defs['LIGHT_GFX_BYTES']//32):
    tiles.append([sum(((blob[t*32+(p//2)*16+y*2+p%2]>>(7-x))&1)<<p for p in range(4))
                  for y in range(8) for x in range(8)])
assert all(1<=v<=10 for tile in tiles for v in tile)
assert tiles[0]==[1]*64 and tiles[-1]==[10]*64
assert [sum(t) for t in tiles]==sorted(sum(t) for t in tiles)
assert all((w&1023)<len(tiles) and (w>>10)&7==5 for w in words)
def pixel(radius,phase,x,y):
    side=(radius+1)*4+1
    word=words[offsets[(radius-1)*4+phase]//2+(y//8)*side+x//8]
    xx=x%8;yy=y%8
    if word&0x4000:xx=7-xx
    if word&0x8000:yy=7-yy
    return tiles[word&1023][yy*8+xx]
for r in range(1,9):
    for phase in range(4):
        center=(r+1)*16;cx=center+(phase&1)*4;cy=center+(phase>>1)*4
        # The emergency radius has no flat inner disc; interpolation at the
        # half-tile phases leaves its center a little dimmer than a fueled lamp.
        assert pixel(r,phase,cx,cy)<=(3 if r==1 else 1) and pixel(r,phase,0,0)==10
        # The radial falloff is gradual and monotone, including tile seams.
        ray=[pixel(r,phase,x,cy) for x in range(cx,(r+1)*32+8)]
        assert ray==sorted(ray) and max(b-a for a,b in zip(ray,ray[1:]))<=1
gfxdefs={k:int(v) for k,v in re.findall(r'#define (\w+) (\d+)u',(root/'src/assets/graphics.h').read_text())}
gfx=(root/'src/assets/graphics.bin').read_bytes()
pal=struct.unpack_from('<256H',gfx,gfxdefs['PAL_OFFSET'])
assert pal[81]==0 and pal[90]==0x7fff
assert all((c&31)==((c>>5)&31)==((c>>10)&31) for c in pal[81:91])
assert all(max(0,((c>>shift)&31)-((pal[90]>>shift)&31))==0
           for c in pal[:16] for shift in (0,5,10))
print('PASS BG2 gradient atlas, all radius/phase stamps, compression, seams, grayscale palette and VRAM/WRAM bounds')
