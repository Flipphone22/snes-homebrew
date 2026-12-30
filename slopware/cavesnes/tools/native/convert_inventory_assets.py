"""Original inventory glyphs and a source-shaped SNES window mask."""
from pathlib import Path
import hashlib,json
from convert_player_assets import indexed_png
ROOT=Path(__file__).resolve().parents[2]
def generate():
    meta=json.loads((ROOT/'port/upstream/gba-pause.c.json').read_text())
    for p,v in meta['art_sha256'].items():assert hashlib.sha256((ROOT/p).read_bytes()).hexdigest()==v
    w,h,image,pal=indexed_png(ROOT/'res/font_blue.png');assert (w,h)==(128,64)
    chars='0123456789Lv/-';tiles=[];mapping=[0,15,2,13]
    for c in chars:
        n=ord(c)-32;tiles.append([[image[n//16*8+y][n%16*8+x] for x in range(8)]for y in range(8)])
    w,h,image,_=indexed_png(ROOT/'res/itemsel.png');assert (w,h)==(32,8)
    for n in range(4):tiles.append([row[n*8:n*8+8]for row in image])
    packed=[]
    for tile in tiles:
        for row in tile:
            assert set(row)<=set(mapping)
            for plane in range(2):packed.append(sum(((mapping.index(v)>>plane)&1)<<(7-x)for x,v in enumerate(row)))
    assert len(packed)==288
    rgb=lambda i:(pal[i*3]>>3)|((pal[i*3+1]>>3)<<5)|((pal[i*3+2]>>3)<<10)
    colors=[0]+[rgb(i)for i in mapping[1:]]
    # Match each original frame scanline's opaque extent, including corners.
    _,_,image,_=indexed_png(ROOT/'res/window.png');bounds=[]
    for y in range(160):
        row=y//8;sy=y%8;pixels=[]
        for col in range(28):
            tile=(0 if col==0 else 2 if col==27 else 1)if row==0 else (6 if col==0 else 8 if col==27 else 7)if row==19 else (3 if col==0 else 5 if col==27 else 4)
            pixels+=image[tile//3*8+sy][tile%3*8:tile%3*8+8]
        opaque=[x+16 for x,v in enumerate(pixels)if v];bounds.append((min(opaque),max(opaque)))
    bounds += [(1,0)]*64;table=[];at=0
    while at<len(bounds):
        n=1
        while n<127 and at+n<len(bounds)and bounds[at+n]==bounds[at]:n+=1
        table += [n,*bounds[at]];at+=n
    table.append(0);assert len(table)<=768
    text='/* Generated from pinned original inventory/font/frame PNGs. */\n#include "native_inventory.h"\n'
    text+='const uint8_t cs_inventory_glyphs[288]={'+','.join(map(str,packed))+'};\n'
    text+='const uint16_t cs_inventory_palette[4]={'+','.join(map(str,colors))+'};\n'
    text+='const uint8_t cs_inventory_window['+str(len(table))+'] __attribute__((aligned(1024)))={'+','.join(map(str,table))+'};\n'
    target=ROOT/'src/native_inventory_data.c'
    if not target.exists()or target.read_text()!=text:target.write_text(text)
    out=ROOT/'out/native-inventory';out.mkdir(exist_ok=True)
    (out/'glyphs.bin').write_bytes(bytes(packed));(out/'palette.bin').write_bytes(b''.join(v.to_bytes(2,'little')for v in colors));(out/'window.bin').write_bytes(bytes(table))
    report=dict(status='passed',upstream=meta['commit'],inputs=meta['art_sha256'],glyph_bytes=len(packed),window_bytes=len(table),window_lines=len(bounds),palette_colors=[28,32],indices_verified=len(tiles)*64,c_sha256=hashlib.sha256(target.read_bytes()).hexdigest())
    (out/'assets.json').write_text(json.dumps(report,indent=2)+'\n');print('Inventory:18 original glyphs,288 VRAM bytes,source-shaped224-line window mask');return report
if __name__=='__main__':generate()
