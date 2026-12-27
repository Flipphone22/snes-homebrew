"""Build SNES graphics from licensed CC0 packs and code-native UI glyphs."""
from pathlib import Path
from lighting_assets import generate_lighting, LEVELS
from cc0_art import export_graphics

ROOT = Path(__file__).resolve().parents[1]

def planar(pixels, bpp=4):
    out = bytearray()
    for plane in range(0, bpp, 2):
        for y in range(8):
            for p in (plane, plane+1):
                out.append(sum(((pixels[y*8+x] >> p)&1) << (7-x) for x in range(8)))
    return out

def array(name, data, section=None, ctype='unsigned char'):
    attr = ' __attribute__((section("%s")))' % section if section else ''
    return 'const %s %s[%d]%s = {\n%s\n};\n' % (ctype,name,len(data),attr,
        '\n'.join('  '+','.join(str(v) for v in data[i:i+24])+',' for i in range(0,len(data),24)))

def main():
    gfx, indices, obj, art_colors = export_graphics(planar)
    # A compact, readable 5x7 HUD alphabet, packed into 8x8 2bpp characters.
    letters = {
      'A':'0E11111F111111','B':'1E11111E11111E','C':'0E11101010110E',
      'D':'1E11111111111E','E':'1F10101E10101F','F':'1F10101E101010',
      'G':'0E11101711110F','H':'1111111F111111','I':'0E04040404040E',
      'J':'0702020212120C','K':'11121418141211','L':'1010101010101F',
      'M':'111B1515111111','N':'11191513111111','O':'0E11111111110E',
      'P':'1E11111E101010','Q':'0E11111115120D','R':'1E11111E141211',
      'S':'0F10100E01011E','T':'1F040404040404','U':'1111111111110E',
      'V':'11111111110A04','W':'11111115151B11','X':'11110A040A1111',
      'Y':'11110A04040404','Z':'1F01020408101F','0':'0E11131519110E',
      '1':'040C040404040E','2':'0E11010204081F','3':'1E01010601011E',
      '4':'02060A121F0202','5':'1F10101E01011E','6':'0E10101E11110E',
      '7':'1F010204080808','8':'0E11110E11110E','9':'0E11110F01010E',
      ':':'00040400040400','/':'01010204081010','-':'0000001F000000',
      '+':'0004041F040400','!':'04040404040004','?':'0E110102040004',
      '.':'00000000000606','$':'040F140E051E04','>':'10080402040810',
      '<':'01020408040201','=':'00001F001F0000','%':'19190204081313',
    }
    font=bytearray()
    for code in range(128):
        p=[1]*64 if code>=32 else [0]*64
        for y,row in enumerate(bytes.fromhex(letters.get(chr(code),'00000000000000'))):
            for x in range(5):
                if row & (16>>x): p[y*8+x+1]=2
        font += planar(p,2)
    # BG1 uses six independent 16-color art palettes. BG3 owns colors 16..31,
    # the BG2 subtraction mask owns 80..95, and OBJ owns 128..143.
    colors=[(r//8)|((g//8)<<5)|((b//8)<<10) for r,g,b in art_colors]
    for n,rgb in enumerate(((224,240,232),(248,200,88),(96,208,200),(248,112,96))):
        colors[16+n*4]=0; colors[17+n*4]=0x0821
        colors[18+n*4]=(rgb[0]//8)|((rgb[1]//8)<<5)|((rgb[2]//8)<<10)
        colors[19+n*4]=(18)|(11<<5)|(4<<10) # Reserved fourth UI color.
    # BG2 subscreen subtraction: opaque black at index 1 means no darkening.
    for i in range(1, LEVELS+1):
        shade=round((i-1)*31/(LEVELS-1))
        colors[80+i]=shade|(shade<<5)|(shade<<10)
    palbytes=bytes(v for c in colors for v in (c&255,c>>8))
    payload=gfx+obj+font+palbytes
    assert len(gfx)//32 <= 1024 and len(payload)<=32768
    dest=ROOT/'src/assets'
    (dest/'graphics.bin').write_bytes(payload)
    offsets={'BG_BYTES':len(gfx),'OBJ_OFFSET':len(gfx),'OBJ_BYTES':len(obj),
             'FONT_OFFSET':len(gfx)+len(obj),'FONT_BYTES':len(font),'PAL_OFFSET':len(payload)-512}
    # Resolve world ore/boulder IDs into each region's hardware tiles offline.
    terrain_indices=[]
    for region in range(4):
        for tile in range(256):
            art=144+region*18+tile-4 if 4<=tile<=15 else \
                144+region*18+tile-9 if 21<=tile<=26 else 228+region if tile==20 else tile
            terrain_indices.append(indices[art])
    (dest/'graphics.h').write_text('#pragma once\n'+''.join('#define %s %du\n'%v for v in offsets.items())+
        array('sprite_tiles',indices,section='.tile_lookup',ctype='unsigned short')+
        array('terrain_tiles',terrain_indices,section='.terrain_lookup',ctype='unsigned short'),encoding='ascii')
    generate_lighting(ROOT, planar)
    print("Built licensed graphics:",len(payload),"bytes")

if __name__=="__main__": main()
