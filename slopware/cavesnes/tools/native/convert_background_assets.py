"""Encode complete source backgrounds as shared 4bpp tiles and SNES tilemaps.
Palette index zero retains its source RGB5 value through the SNES backdrop.
No color reduction, dimension crop, or implicit source-background alias.
"""
from pathlib import Path
from PIL import Image
import hashlib,json
from convert_sprite_assets import encode,decode,flipped
ROOT=Path(__file__).resolve().parents[2]
def generate():
    spec=ROOT/'res/native-backgrounds.json';rows=json.loads(spec.read_text())
    provenance=json.loads((ROOT/'port/upstream/gba-back.c.json').read_text())
    inputs={str(spec.relative_to(ROOT)):hashlib.sha256(spec.read_bytes()).hexdigest()}
    text='/* Generated from pinned original background images. */\n#include "native_background.h"\n'
    table=['{0}']*17;inventory=[]
    for row in rows:
        path=ROOT/'res'/row['path'];data=path.read_bytes();relative=path.relative_to(ROOT).as_posix()
        inputs[relative]=hashlib.sha256(data).hexdigest();assert inputs[relative]==provenance['art_sha256'][relative]
        image=Image.open(path);assert image.mode=='P';w,h=image.size
        assert w%8==h%8==0 and 0<w<=256 and 0<h<=256
        raw=list(image.getdata());palette=image.getpalette();assert max(raw)<16
        if 'sky_top' in row:
            # Preserve the full newer 256x240 source picture. Pad unused
            # map rows rather than repeating a partial 240-pixel image.
            assert (w,h)==(256,240)
            raw=raw+[0]*(256*16)
            w=h=256
        colors=[((palette[i*3]>>3)|((palette[i*3+1]>>3)<<5)|((palette[i*3+2]>>3)<<10)) if i<len(palette)//3 else 0 for i in range(16)]
        # Index zero is transparent on the PPU. Use the backdrop to retain a
        # source zero color; a magenta transparency key and unused zero use black.
        if 0 not in raw or colors[0]==0x7c1f:colors[0]=0
        blocks=[];lookup={};tiles=[]
        for ty in range(h//8):
            for tx in range(w//8):
                pixels=tuple(raw[(ty*8+y)*w+tx*8+x] for y in range(8) for x in range(8))
                candidates=[flipped(pixels,8,f) for f in range(4)];canonical=min(candidates);flip=candidates.index(canonical)
                packed=encode(canonical,8)
                if packed not in lookup:lookup[packed]=len(blocks);blocks.append(packed)
                index=lookup[packed];assert flipped(decode(blocks[index],8),8,flip)==pixels
                tiles.append(index|((flip&1)<<14)|((flip&2)<<14)|(2<<10))
        assert len(blocks)*32<=12288
        tilemap=[tiles[(y%(h//8))*(w//8)+x%(w//8)] for y in range(32) for x in range(32)]
        name='cs_background_'+str(row['id'])
        for suffix,ctype,values in [('tiles','uint8_t',list(b''.join(blocks))),('map','uint16_t',tilemap),('palette','uint16_t',colors)]:
            text+='static const '+ctype+' '+name+'_'+suffix+'['+str(len(values))+']={\n'+''.join(' '+','.join(map(str,values[i:i+24]))+',\n' for i in range(0,len(values),24))+'};\n'
        table[row['id']]='{'+name+'_tiles,'+name+'_map,'+name+'_palette,'+str(len(blocks)*32)+','+str(w//8)+','+str(h//8)+','+str(row['type'])+',0}'
        inventory.append(dict(**row,width=w,height=h,unique_tiles=len(blocks),tile_bytes=len(blocks)*32,palette=colors,source_sha256=inputs[relative]))
    text+='const CSNativeBackground cs_backgrounds[17]={\n'+',\n'.join(table)+'\n};\n'
    target=ROOT/'src/native_background_data.c'
    if not target.exists() or target.read_text()!=text:target.write_text(text)
    out=ROOT/'out/native-backgrounds';out.mkdir(exist_ok=True)
    (out/'assets.json').write_text(json.dumps(dict(status='passed',upstream=provenance['commit'],inputs=inputs,inventory=inventory,c_sha256=hashlib.sha256(target.read_bytes()).hexdigest()),indent=2)+'\n')
    print('Backgrounds:',len(inventory),'exact-source routes;',sum(x['tile_bytes'] for x in inventory),'tile bytes; maximum',max(x['tile_bytes'] for x in inventory),'of 12288 VRAM bytes')
if __name__=='__main__':generate()
