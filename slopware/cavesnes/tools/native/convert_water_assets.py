"""Keep all 24 source water tiles and prepend a bounded transparent tile."""
from pathlib import Path
from PIL import Image
import hashlib,json
from convert_sprite_assets import encode,decode
ROOT=Path(__file__).resolve().parents[2]
def generate():
    meta=json.loads((ROOT/'port/upstream/water-reference.json').read_text());path=ROOT/meta['image']
    assert hashlib.sha256(path.read_bytes()).hexdigest()==meta['image_sha256']
    image=Image.open(path);assert image.mode=='P' and image.size==(32,48)
    raw=list(image.getdata());assert max(raw)<16;palette=image.getpalette()
    tiles=bytearray(32)
    for ty in range(6):
        for tx in range(4):
            pixels=tuple(raw[(ty*8+y)*32+tx*8+x] for y in range(8) for x in range(8))
            tile=encode(pixels,8);assert decode(tile,8)==pixels;tiles.extend(tile)
    # PutFront draws body first, then a color-keyed16px surface over it.
    # Preserve all original tiles and append the eight exact composites.
    for ty in range(2):
        for tx in range(4):
            pixels=tuple(raw[(ty*8+y)*32+tx*8+x] or raw[(16+ty*8+y)*32+tx*8+x] for y in range(8) for x in range(8))
            tile=encode(pixels,8);assert decode(tile,8)==pixels;tiles.extend(tile)
    assert len(tiles)==1056 and len(tiles)<2048
    colors=[(palette[i*3]>>3)|((palette[i*3+1]>>3)<<5)|((palette[i*3+2]>>3)<<10) for i in range(16)];colors[0]=0
    text='/* Generated from pinned32x48 source:24 tiles,8 surface/body composites,blank. */\n#include "native_water.h"\nconst uint8_t cs_water_tiles[1056]={'+','.join(map(str,tiles))+'};\nconst uint16_t cs_water_palette[16]={'+','.join(map(str,colors))+'};\n'
    target=ROOT/'src/native_water_data.c'
    if not target.exists() or target.read_text()!=text:target.write_text(text)
    out=ROOT/'out/native-water';out.mkdir(exist_ok=True)
    (out/'assets.json').write_text(json.dumps(dict(status='passed',source=meta,tiles=33,tile_bytes=1056,indices_verified=1536,composite_indices_verified=512,palette=colors,c_sha256=hashlib.sha256(target.read_bytes()).hexdigest()),indent=2)+'\n')
    print('Water:24 original tiles +8 exact composites +blank,1056 bytes;1536+512 indices verified')
if __name__=='__main__':generate()
