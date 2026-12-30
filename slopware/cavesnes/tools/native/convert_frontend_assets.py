"""Exact source title/sound-test BGs and the exclusive frontend tilemap."""
from pathlib import Path
import hashlib,json,re
from PIL import Image
ROOT=Path(__file__).resolve().parents[2]
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def generate():
    pin=json.loads((ROOT/'port/upstream/gba-frontend.json').read_text())
    for path,value in pin['inputs'].items():assert sha(ROOT/path)==value
    body='/* Generated exact indexed source art; frontend-only VRAM ownership. */\n#include "native_frontend.h"\n'
    reports=[];verified=0
    for symbol,path,kind in [('title_en','res/sprite/title.png','title'),('title_ja','res/sprite/title_ja.png','title'),('sound','port/upstream/gba-soundtest.bmp','sound')]:
        im=Image.open(ROOT/path);assert im.mode=='P';pal=im.getpalette();colors=[(pal[i*3]>>3)|((pal[i*3+1]>>3)<<5)|((pal[i*3+2]>>3)<<10)for i in range(16)]
        blocks=[bytes(64)];ids={blocks[0]:0};tilemap=[0]*1024;references={}
        cells=[(x,y,x,y)for y in range(0,224,8)for x in range(0,256,8)]if kind=='sound'else[(56+x,24+y,x,y)for y in range(0,32,8)for x in range(0,144,8)]+[(56+x,184+y,x,y+32)for y in range(0,16,8)for x in range(0,144,8)]
        for x,y,sx,sy in cells:
            pixels=bytes(im.crop((sx,sy,sx+8,sy+8)).getdata());assert max(pixels)<16
            if pixels not in ids:ids[pixels]=len(blocks);blocks.append(pixels)
            tilemap[(y//8)*32+x//8]=ids[pixels];references[(x,y)]=pixels
        packed=bytearray()
        for pixels in blocks:
            for base in [0,2]:
                for row in range(8):
                    for plane in [base,base+1]:packed.append(sum(((pixels[row*8+x]>>plane)&1)<<(7-x)for x in range(8)))
        assert len(packed)<=CS_BG_LIMIT
        for (x,y),original in references.items():
            block=tilemap[y//8*32+x//8]
            for py in range(8):
                for px in range(8):
                    at=block*32+py*2;bit=7-px
                    index=((packed[at]>>bit)&1)|(((packed[at+1]>>bit)&1)<<1)|(((packed[at+16]>>bit)&1)<<2)|(((packed[at+17]>>bit)&1)<<3)
                    assert index==original[py*8+px];assert colors[index]==colors[original[py*8+px]];verified+=1
        for suffix,ctype,values,align in [('tiles','uint8_t',packed,8192),('map','uint16_t',tilemap,2048),('palette','uint16_t',colors,32)]:
            body+='static const '+ctype+' '+symbol+'_'+suffix+'['+str(len(values))+'] __attribute__((aligned('+str(align)+')))={'+','.join(map(str,values))+'};\n'
        reports.append(dict(name=symbol,source=path,source_sha256=sha(ROOT/path),tile_bytes=len(packed),cells=len(cells),palette=colors,crop=[0,0,256,224]if kind=='sound'else None))
    body+='const CSFrontendImage cs_frontend_images[3]={'+','.join('{'+s+'_tiles,'+s+'_map,'+s+'_palette,'+str(r['tile_bytes'])+'}'for s,r in zip(['title_en','title_ja','sound'],reports))+'};\n'
    ui=[i|(4<<10)|0x2000 if i<896 else 896|(4<<10)|0x2000 for i in range(1024)]
    body+='const uint16_t cs_frontend_text_map[1024] __attribute__((aligned(2048)))={'+','.join(map(str,ui))+'};\n'
    # Bonus entries are enabled only by a build with all three checked banks.
    body+='#if defined(CS_NATIVE_BONUS_MUSIC)\n#define CS_FRONTEND_BONUS 1\n#else\n#define CS_FRONTEND_BONUS 0\n#endif\n'
    enum=(ROOT/'src/audio_data.h').read_text();names=re.findall(r'^\s*(MOD_\w+)',enum,re.M);names=[n for n in names if n!='MOD_COUNT']
    display=['Silence'if n=='MOD_SILENCE'else n[4:].replace('_',' ').title()for n in names]
    body+='const char *const cs_frontend_song_names['+str(len(display))+']={'+','.join(json.dumps(n)for n in display)+'};\n'
    supported={0}|{names.index(n)for n in re.findall(r'^\s*case (MOD_\w+):\s*spcSetBank', (ROOT/'src/game.c').read_text(),re.M)}
    bonus={'MOD_PIER_WALK','MOD_PEOPLE_OF_THE_ROOT','MOD_WIND_FORTRESS'}
    body+='const uint8_t cs_frontend_song_available['+str(len(names))+']={'+','.join('1'if i in supported else 'CS_FRONTEND_BONUS'if n in bonus else'0'for i,n in enumerate(names))+'};\n'
    p=ROOT/'src/native_frontend_data.c'
    if not p.exists()or p.read_text()!=body:p.write_text(body)
    out=ROOT/'out/native-frontend';out.mkdir(exist_ok=True)
    (out/'assets.json').write_text(json.dumps(dict(status='passed',upstream=pin['commit'],images=reports,verified_source_pixels=verified,c_sha256=sha(p),inputs={p:sha(ROOT/p)for p in list(pin['inputs'])+['port/upstream/gba-frontend.json','tools/native/convert_frontend_assets.py','src/audio_data.h','src/game.c']}),indent=2)+'\n')
    print('Frontend source art:',verified,'exact source pixels; largest BG',max(r['tile_bytes']for r in reports),'of',CS_BG_LIMIT,'bytes')
CS_BG_LIMIT=6144
if __name__=='__main__':generate()
