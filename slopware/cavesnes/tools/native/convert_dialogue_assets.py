"""Pin the upstream proportional font and encode the original frame for BG3."""
from pathlib import Path
import hashlib,json,re
from convert_player_assets import indexed_png
ROOT=Path(__file__).resolve().parents[2]

def generate():
    fixture=ROOT/'port/upstream/gba-gbatext.c.txt'
    meta=json.loads(fixture.with_suffix('.json').read_text())
    assert hashlib.sha256(fixture.read_bytes()).hexdigest()==meta['sha256']
    source=fixture.read_text()
    arrays=[]
    for old,new,count in [('thinfontTiles','cs_dialog_font',1152),('thinfont_widths','cs_dialog_widths',96)]:
        body=re.search(r'const uint8_t '+old+r'\[[^\]]*\] = \{(.*?)\};',source,re.S)[1]
        body=re.sub(r'//[^\n]*','',body)
        values=[int(v,0) for v in re.findall(r'0x[\da-fA-F]+|\d+',body)]
        assert len(values)==count
        arrays.append((new,values))
    w,h,image,palette=indexed_png(ROOT/'res/window.png');assert (w,h)==(24,24)
    packed=[];attributes=[]
    rgb=lambda i:(palette[i*3]>>3)|((palette[i*3+1]>>3)<<5)|((palette[i*3+2]>>3)<<10)
    for tile in range(9):
        pixels=[image[(tile//3)*8+y][(tile%3)*8+x] for y in range(8) for x in range(8)]
        if tile==6:pixels=[0 if v==3 else v for v in pixels] # exact extra-color OBJ overlay
        mapping=[0,2,3,11] if set(pixels)<={0,2,3,11} else [0,1,2,11]
        assert set(pixels)<=set(mapping)
        attributes.append(5 if mapping[1]==2 else 6)
        for y in range(8):
            for plane in range(2):packed.append(sum(((mapping.index(pixels[y*8+x])>>plane)&1)<<(7-x) for x in range(8)))
    assert attributes==[5]*5+[6]*4 # CS_DIALOG_FRAME_PAL in src/native_dialogue.h
    arrays += [('cs_dialog_frame',packed+[0]*16),('cs_dialog_frame_pal',attributes)]
    # Original frame colors plus the white/blue text canvas palette.
    palettes=[0,32767,rgb(2),0,0,rgb(2),rgb(3),rgb(11),0,rgb(1),rgb(2),rgb(11)]
    text='/* Generated from pinned GBA font and source window PNG. */\n#include <stdint.h>\n'
    for name,values in arrays:
        text+='const uint8_t '+name+'['+str(len(values))+']={\n'+''.join(' '+','.join(map(str,values[i:i+24]))+',\n' for i in range(0,len(values),24))+'};\n'
    text+='const uint16_t cs_dialog_palettes[12]={'+','.join(map(str,palettes))+'};\n'
    target=ROOT/'src/native_dialogue_data.c'
    if not target.exists() or target.read_text()!=text:target.write_text(text)
    print('Dialogue font: 96 exact 12-row glyphs; frame: 9 2bpp tiles + blank + extra-color corner overlay')
if __name__=='__main__':generate()
