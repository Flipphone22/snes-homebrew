"""Original pixel art, bitmap lettering and SNES planar packing. No downloads."""
from pathlib import Path
from PIL import Image, ImageDraw
import struct
ROOT=Path(__file__).resolve().parents[1]
FONT={
'A':['01110','10001','10001','11111','10001','10001','10001'],
'B':['11110','10001','10001','11110','10001','10001','11110'],
'C':['01111','10000','10000','10000','10000','10000','01111'],
'D':['11110','10001','10001','10001','10001','10001','11110'],
'E':['11111','10000','10000','11110','10000','10000','11111'],
'F':['11111','10000','10000','11110','10000','10000','10000'],
'G':['01111','10000','10000','10111','10001','10001','01111'],
'H':['10001','10001','10001','11111','10001','10001','10001'],
'I':['11111','00100','00100','00100','00100','00100','11111'],
'J':['00111','00010','00010','00010','10010','10010','01100'],
'K':['10001','10010','10100','11000','10100','10010','10001'],
'L':['10000','10000','10000','10000','10000','10000','11111'],
'M':['10001','11011','10101','10101','10001','10001','10001'],
'N':['10001','11001','10101','10011','10001','10001','10001'],
'O':['01110','10001','10001','10001','10001','10001','01110'],
'P':['11110','10001','10001','11110','10000','10000','10000'],
'Q':['01110','10001','10001','10001','10101','10010','01101'],
'R':['11110','10001','10001','11110','10100','10010','10001'],
'S':['01111','10000','10000','01110','00001','00001','11110'],
'T':['11111','00100','00100','00100','00100','00100','00100'],
'U':['10001','10001','10001','10001','10001','10001','01110'],
'V':['10001','10001','10001','10001','10001','01010','00100'],
'W':['10001','10001','10001','10101','10101','10101','01010'],
'X':['10001','10001','01010','00100','01010','10001','10001'],
'Y':['10001','10001','01010','00100','00100','00100','00100'],
'Z':['11111','00001','00010','00100','01000','10000','11111'],
'0':['01110','10001','10011','10101','11001','10001','01110'],
'1':['00100','01100','00100','00100','00100','00100','01110'],
'2':['01110','10001','00001','00010','00100','01000','11111'],
'3':['11110','00001','00001','01110','00001','00001','11110'],
'4':['00010','00110','01010','10010','11111','00010','00010'],
'5':['11111','10000','10000','11110','00001','00001','11110'],
'6':['01110','10000','10000','11110','10001','10001','01110'],
'7':['11111','00001','00010','00100','01000','01000','01000'],
'8':['01110','10001','10001','01110','10001','10001','01110'],
'9':['01110','10001','10001','01111','00001','00001','01110'],
':':['00000','00100','00100','00000','00100','00100','00000'],
'-':['00000','00000','00000','11111','00000','00000','00000'],
'/':['00001','00001','00010','00100','01000','10000','10000'],
'>':['01000','00100','00010','00001','00010','00100','01000'],
'+':['00000','00100','00100','11111','00100','00100','00000'],
'!':['00100','00100','00100','00100','00100','00000','00100'],
}
def planar(im,bpp):
    data=bytearray()
    for ty in range(0,im.height,8):
        for tx in range(0,im.width,8):
            for pair in range(bpp//2):
                for y in range(8):
                    for plane in range(2):
                        data.append(sum(((im.getpixel((tx+x,ty+y))>>(pair*2+plane))&1)<<(7-x) for x in range(8)))
    return data
def terrain():
    im=Image.new('P',(128,96));d=ImageDraw.Draw(im)
    for kind in range(20):
        if kind>=17:
            x=(kind%8)*16;y=(kind//8)*32;im.paste(im.crop((48,0,64,16)),(x,y));stage=kind-16
            d.line((x+9,y+2,x+7,y+4,x+9,y+6,x+6,y+8),fill=1)
            if stage>=2:d.line((x+3,y+3,x+5,y+5,x+3,y+8,x+6,y+10),fill=1);d.rectangle((x+10,y+8,x+13,y+10),fill=2)
            if stage>=3:d.rectangle((x+7,y+5,x+10,y+9),fill=1);d.line((x+2,y+10,x+5,y+12,x+9,y+11,x+12,y+13),fill=2,width=2);d.point((x+3,y+14),fill=10)
            continue
        if kind>=8:
            x=(kind%8)*16;y=(kind//8)*32;im.paste(im.crop((0,0,16,16)),(x,y))
            if kind==9:
                d.rectangle((x+4,y+5,x+12,y+11),fill=1);d.rectangle((x+4,y+4,x+11,y+9),fill=7);d.line((x+5,y+3,x+8,y+1,x+10,y+3),fill=12);d.point((x+6,y+6),fill=13)
            else:
                level,variant=(0,kind==10) if kind in (8,10) else ((kind-11)//2+1,(kind-11)%2)
                drops=[(4,5),(6,6),(11,10),(9,12),(12,4),(3,11),(7,9),(10,6),(4,9),(12,12),(8,3),(2,6),(13,8),(6,12),(10,3),(3,13)]
                for a,b in drops[:5+level*3]:d.point((x+(14-a if variant else a),y+b),fill=7)
                if level:
                    cx=x+(7 if variant else 8);cy=y+8;rx=[0,2,4,5][level];ry=[0,1,2,4][level]
                    d.ellipse((cx-rx,cy-ry,cx+rx,cy+ry),fill=14);d.ellipse((cx-rx+1,cy-ry,cx+rx,cy+ry-1),fill=7)
                    if level==3:d.line((cx-2,cy+3,cx-4,cy+5),fill=15,width=2)
            continue
        x=kind*16
        d.rectangle((x,0,x+15,15),fill=2);d.line((x,15,x+15,15),fill=1);d.line((x+15,0,x+15,15),fill=1)
        for a,b in [(3,4),(12,10),(6,13)]:d.point((x+a,b),fill=3)
        if kind==1:
            d.rectangle((x,0,x+15,15),fill=1);d.rectangle((x+1,1,x+14,12),fill=5);d.line((x+2,2,x+13,2),fill=6);d.line((x+8,3,x+8,11),fill=4);d.line((x+1,7,x+14,7),fill=4)
        elif kind==2:
            d.ellipse((x+3,2,x+12,14),fill=1);d.rectangle((x+3,3,x+12,11),fill=7);d.rectangle((x+4,4,x+6,10),fill=8);d.line((x+3,6,x+12,6),fill=9);d.line((x+3,11,x+12,11),fill=9);d.ellipse((x+3,1,x+12,4),fill=8);d.point((x+9,2),fill=1)
        elif kind==3:
            d.rectangle((x+1,2,x+14,14),fill=1);d.rectangle((x+1,1,x+14,11),fill=10);d.line((x+2,2,x+13,2),fill=11);d.line((x+1,6,x+14,6),fill=1);d.line((x+7,2,x+7,5),fill=1);d.line((x+4,7,x+4,10),fill=1)
        elif kind==4:
            d.ellipse((x+3,7,x+12,13),fill=1);d.rectangle((x+5,7,x+10,10),fill=9);d.point((x+8,7),fill=12)
        elif kind==5:
            d.rectangle((x+3,5,x+12,13),fill=1);d.rectangle((x+4,4,x+11,11),fill=13);d.rectangle((x+7,5,x+8,10),fill=7);d.line((x+5,7,x+10,7),fill=7)
        elif kind==6:
            d.rectangle((x+3,4,x+12,13),fill=1);d.rectangle((x+4,3,x+11,11),fill=10)
            for a in [5,8,11]:d.line((x+a,5,x+a,9),fill=12)
        elif kind==7:
            d.rectangle((x,0,x+15,15),fill=1)
            for a in range(-12,20,8):d.line((x+max(a,0),min(15,-a) if a<0 else 0,x+min(a+15,15),min(15,30-a)),fill=12,width=3)
    # Tile ordering for each metatile: contiguous x, then next row 16 tiles down.
    # Complete-room menu preview: one 8x8 character per world cell.
    for kind in range(8):
        source=9 if kind==7 else kind
        small=im.crop(((source%8)*16,(source//8)*32,(source%8)*16+16,(source//8)*32+16)).resize((8,8),Image.Resampling.NEAREST)
        im.paste(small,(kind*8,80))
    return im
def actors():
    im=Image.new('P',(128,128));dirs=[(0,-1),(1,-1),(1,0),(1,1),(0,1),(-1,1),(-1,0),(-1,-1)]
    for idx in range(64):
        s=Image.new('P',(16,16));d=ImageDraw.Draw(s)
        if idx in (*range(16,20),22,23,*range(32,36),*range(40,44),46):
            # Enemy frames 20/21/28/29 and 36/37/44/45 are reserved.
            if idx in (*range(16,20),*range(32,36),*range(40,44)):
                family=1 if idx<20 else 0 if idx<36 else 2;dire=idx%4
                endpoints=[(3,8,12,8),(8,3,8,12),(4,4,11,11),(4,11,11,4)]
                x0,y0,x1,y1=endpoints[dire]
                if family==0: # brass pistol slug, with a short bright core
                    x0=(x0+8)//2;y0=(y0+8)//2;x1=(x1+8)//2;y1=(y1+8)//2
                    d.line((x0,y0,x1,y1),fill=8,width=2);d.point((x1,y1),fill=9)
                elif family==1: # long, thin Uzi tracer
                    d.line((x0,y0,x1,y1),fill=8);d.line(((x0+8)//2,(y0+8)//2,x1,y1),fill=9)
                else: # finned rocket; exhaust is part of this same sprite
                    d.line((x0,y0,x1,y1),fill=3,width=3)
                    d.line((8,8,x1,y1),fill=7,width=2)
                    d.line((x0,y0,(x0+8)//2,(y0+8)//2),fill=8,width=3)
                    d.point((x0,y0),fill=9)
            elif idx==22:d.rectangle((7,7,8,8),fill=9) # individual shotgun pellet
            elif idx==23:
                d.ellipse((4,4,11,11),fill=8);d.ellipse((6,6,10,10),fill=9) # devil fireball
            elif idx==46:d.rectangle((6,7,8,9),fill=3);d.point((9,6),fill=8) # shrapnel
        elif idx<48:
            kind=idx//16;dire=idx//2%8;step=idx%2;dx,dy=dirs[dire]
            if kind==0:d.ellipse((2,11,13,15),fill=1)
            d.rectangle((5,10,7,13+step),fill=2);d.rectangle((9,10,11,14-step),fill=2)
            d.rectangle((4,7,12,11),fill=4);d.rectangle((5,7,11,9),fill=5)
            d.rectangle((3,1,12,7),fill=2);d.rectangle((4,1,11,6),fill=6);d.line((4,1,11,1),fill=7)
            if dy>=0:d.point((5,4),fill=2);d.point((10,4),fill=2)
            if kind==2:d.point((3,0),fill=7);d.point((12,0),fill=7)
            if kind==0:
                d.line((8,9,8+dx*7,9+dy*6),fill=2,width=3);d.line((8,8,8+dx*7,8+dy*6),fill=3,width=1)
            else:d.line((4,9,3+dx*2,10+dy*3),fill=6,width=2);d.line((12,9,12+dx*2,10+dy*3),fill=6,width=2)
        elif idx<52:
            if idx==48:d.rectangle((6,6,9,9),fill=8);d.rectangle((7,7,8,8),fill=9)
            elif idx==49:d.ellipse((4,4,11,11),fill=10);d.ellipse((6,6,9,9),fill=9)
            elif idx==50:d.ellipse((5,5,10,10),fill=4);d.point((8,4),fill=9)
            else:d.line((1,8,14,8),fill=11,width=3);d.line((2,8,13,8),fill=9)
        elif idx<56:
            rad=min(7,3+(idx-52)%4*2);d.ellipse((8-rad,8-rad,7+rad,7+rad),fill=7);d.ellipse((10-rad,10-rad,5+rad,5+rad),fill=8);d.rectangle((6,6,9,9),fill=9)
        elif idx<60:
            spread=2+(idx%4)*2
            for px,py in [(8-spread,7),(7+spread,5),(5,8+spread),(9,9-spread),(11,11)]:
                d.rectangle((px,py,px+1,py+1),fill=8)
            d.point((8,8),fill=9)
        elif idx==60:d.line((8,1,8,14),fill=11,width=3);d.line((8,2,8,13),fill=9)
        elif idx==61:d.line((2,2,13,13),fill=11,width=3);d.line((3,3,12,12),fill=9)
        elif idx==62:d.line((2,13,13,2),fill=11,width=3);d.line((3,12,12,3),fill=9)
        else:
            d.ellipse((1,10,14,14),fill=1);d.rectangle((1,6,6,12),fill=6);d.line((1,6,6,6),fill=7);d.rectangle((7,7,11,12),fill=4);d.rectangle((12,7,14,8),fill=2);d.rectangle((12,11,14,12),fill=2)
        im.paste(s,((idx%8)*16,(idx//8)*16))
    # Move two diagonal Uzi frames to unused cells, freeing two 32x32 blocks.
    for old,new in [(18,48),(19,49)]:
        tile=im.crop(((old%8)*16,(old//8)*16,(old%8)*16+16,(old//8)*16+16))
        im.paste(tile,((new%8)*16,(new//8)*16))
    for pack_phase,origin in enumerate([(32,32),(96,48)]):
        for member in range(4):
            frame=20+((pack_phase+member)%2)
            tile=im.crop(((frame%8)*16,(frame//8)*16,(frame%8)*16+16,(frame//8)*16+16))
            im.paste(tile,(origin[0]+(member%2)*16,origin[1]+(member//2)*16))
    return im
def hud_icons():
    names=['pistol','uzi','shotgun','barrel','grenade','wall','mine','rocket','charges','railgun','health','wave','score','combo','enemies','ammo','frags','target','infinity','timer','next','player1','player2']
    icons=[]
    for name in names:
        s=Image.new('P',(16,16),3);d=ImageDraw.Draw(s)
        if name in ('pistol','uzi','shotgun','rocket','railgun'):
            if name=='pistol':d.rectangle((2,5,13,7),fill=1);d.polygon([(4,7),(8,7),(7,12),(4,12)],fill=2);d.rectangle((2,4,10,5),fill=2)
            elif name=='uzi':d.rectangle((2,5,12,8),fill=1);d.rectangle((7,9,9,13),fill=2);d.rectangle((3,4,7,5),fill=2);d.line((1,9,4,8),fill=1)
            elif name=='shotgun':d.line((1,7,14,5),fill=1,width=2);d.line((2,8,5,9),fill=2,width=3);d.rectangle((8,6,11,8),fill=2)
            elif name=='rocket':d.rectangle((2,5,12,9),fill=2);d.rectangle((2,6,12,8),fill=1);d.polygon([(12,4),(15,7),(12,10)],fill=1);d.line((4,10,5,12),fill=1,width=2)
            else:d.rectangle((2,6,13,8),fill=1);d.rectangle((3,5,6,9),fill=2);d.line((7,3,7,11),fill=1);d.line((10,4,10,10),fill=2);d.line((3,9,4,12),fill=1,width=2)
        elif name=='barrel':d.rectangle((4,4,11,12),fill=2);d.ellipse((4,2,11,5),fill=1);d.line((4,7,11,7),fill=1);d.arc((4,9,11,14),0,180,fill=1)
        elif name=='grenade':d.ellipse((4,5,11,13),fill=1);d.rectangle((6,2,9,5),fill=2);d.line((10,2,12,4,11,7),fill=1);d.line((5,8,10,8),fill=2)
        elif name=='wall':
            d.rectangle((1,3,14,12),fill=2)
            for yy in (3,7,11):d.line((1,yy,14,yy),fill=1)
            for xx,yy in ((5,4),(10,4),(3,8),(8,8),(13,8)):d.line((xx,yy,xx,yy+2),fill=1)
        elif name=='mine':d.arc((2,5,13,13),180,360,fill=1,width=2);d.rectangle((3,9,12,12),fill=2);d.line((5,4,5,7),fill=1);d.line((10,4,10,7),fill=1)
        elif name=='charges':d.rectangle((2,6,10,12),fill=2);d.rectangle((3,5,11,10),fill=1);d.line((5,4,7,2,13,2,13,9),fill=1);d.rectangle((12,9,14,12),fill=2)
        elif name=='health':d.polygon([(2,4),(4,2),(6,2),(8,4),(10,2),(12,2),(14,4),(14,7),(8,13),(2,7)],fill=1);d.line((4,4,6,4),fill=2)
        elif name in ('wave','enemies','frags'):
            d.rectangle((3,3,12,10),fill=1);d.rectangle((5,11,10,13),fill=2);d.rectangle((5,6,6,7),fill=3);d.rectangle((9,6,10,7),fill=3)
            if name=='wave':d.line((1,1,4,3),fill=2);d.line((14,1,11,3),fill=2)
            elif name=='frags':d.line((1,13,14,2),fill=2);d.line((1,2,14,13),fill=2)
        elif name=='score':d.rectangle((4,2,11,6),fill=1);d.arc((1,2,6,7),90,270,fill=2);d.arc((9,2,14,7),270,90,fill=2);d.line((7,7,7,11),fill=1,width=2);d.rectangle((4,12,11,13),fill=2)
        elif name=='combo':d.ellipse((1,3,9,10),outline=1,width=2);d.ellipse((6,6,14,13),outline=1,width=2);d.line((5,8,10,8),fill=2)
        elif name=='ammo':
            for xx in (3,7,11):d.rectangle((xx,6,xx+1,12),fill=1);d.polygon([(xx,5),(xx,3),(xx+1,5)],fill=2);d.line((xx,11,xx+1,11),fill=2)
        elif name=='target':d.ellipse((2,2,13,13),outline=2);d.ellipse((5,5,10,10),outline=1);d.line((8,0,8,15),fill=1);d.line((0,8,15,8),fill=1)
        elif name=='infinity':d.line((1,8,4,4,11,11,14,8,11,4,4,11,1,8),fill=1,width=2)
        elif name=='timer':d.ellipse((3,3,12,13),outline=1,width=2);d.line((8,5,8,9,11,9),fill=2);d.rectangle((6,0,9,1),fill=1)
        elif name=='next':d.line((2,8,13,8),fill=1,width=2);d.polygon([(8,3),(14,8),(8,13)],fill=1)
        else:d.rectangle((3,2,12,9),fill=1);d.rectangle((4,10,11,14),fill=2);d.point((5,6),fill=3);d.point((10,6),fill=3)
        icons.append(s)
    return names,icons

def build():
    out=ROOT/'assets';out.mkdir(exist_ok=True)
    bg=terrain();obj=actors();font=Image.new('P',(128,256))
    for ch,rows in FONT.items():
        ImageDraw.Draw(font).rectangle(((ord(ch)%16)*8,(ord(ch)//16)*8,(ord(ch)%16)*8+7,(ord(ch)//16)*8+7),fill=3)
        for y,row in enumerate(rows):
            for x,p in enumerate(row):
                if p=='1':font.putpixel(((ord(ch)%16)*8+x+1,(ord(ch)//16)*8+y),1)
    ImageDraw.Draw(font).rectangle((120,56,127,63),fill=3) # opaque panel, tile 127
    ImageDraw.Draw(font).rectangle((0,16,7,23),fill=3) # opaque space
    for ch in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ':
        rows=FONT[ch];idx=128+(ord(ch)-65)*4
        for tile in range(idx,idx+4):ImageDraw.Draw(font).rectangle(((tile%16)*8,(tile//16)*8,(tile%16)*8+7,(tile//16)*8+7),fill=3)
        for y,row in enumerate(rows):
            for x,p in enumerate(row):
                if p=='1':
                    for yy in range(2):
                        for xx in range(2):
                            px=x*2+xx+2;py=y*2+yy;tile=idx+(py//8)*2+px//8
                            font.putpixel(((tile%16)*8+px%8,(tile//16)*8+py%8),1)
    for mask in range(16):
        tile=232+mask;ox=(tile%16)*8;oy=(tile//16)*8;d=ImageDraw.Draw(font);d.rectangle((ox,oy,ox+7,oy+7),fill=3)
        for q in range(4):
            if mask&(1<<q):x=ox+(q&1)*4;y=oy+(q>>1)*4;d.rectangle((x,y,x+3,y+3),fill=1)
    names,icons=hud_icons()
    for i,icon in enumerate(icons):
        for q in range(4):
            tile=256+i*4+q;font.paste(icon.crop(((q&1)*8,(q>>1)*8,(q&1)*8+8,(q>>1)*8+8)),((tile%16)*8,(tile//16)*8))
    for style in range(2):
        for amount in range(5):
            tile=448+style*5+amount;x=(tile%16)*8;y=(tile//16)*8;d=ImageDraw.Draw(font);d.rectangle((x,y,x+7,y+7),fill=3);d.rectangle((x,y+2,x+7,y+5),outline=2)
            if amount:d.rectangle((x+1,y+3,x+min(6,amount*2),y+4),fill=1)
    (out/'hud.h').write_text('#define HUD_ICON_BASE 256\n'+''.join(f'#define ICON_{name.upper()} {i}\n' for i,name in enumerate(names))+'#define HUD_GAUGE_BASE 448\n')
    pal=[(12,17,20)]*256
    terrain_pal=[(12,17,20),(30,37,39),(65,76,74),(75,86,81),(53,61,63),(103,114,112),(144,154,143),(145,42,35),(218,79,46),(45,32,30),(113,89,56),(173,147,89),(242,186,59),(209,218,191),(104,25,32),(70,24,29)]
    for bank in range(4):
        pp=list(terrain_pal)
        if bank==1:pp[2]=(62,68,82);pp[3]=(72,80,94)
        if bank==2:pp[2]=(90,77,64);pp[3]=(105,89,69)
        if bank==3:pp[2]=(65,62,70);pp[3]=(81,75,81)
        pal[(bank+4)*16:(bank+4)*16+16]=pp
    for bank,color in enumerate([(234,241,219),(250,192,69),(83,195,222),(242,90,65)]):
        pal[(4+bank)*4:(4+bank)*4+4]=[(0,0,0),color,(120,130,120),(20,28,33)]
    for bank,shirt in enumerate([(49,123,188),(211,119,42),(186,202,164),(158,35,33)]):
        pal[128+bank*16:144+bank*16]=[(0,0,0),(26,33,30),(26,27,29),(140,155,150),shirt,tuple(min(255,c+35) for c in shirt),(205,199,161) if bank<2 else (164,184,140) if bank==2 else (200,52,38),(240,231,194) if bank<2 else (216,221,177) if bank==2 else (255,143,51),(249,162,39),(255,242,166),(88,100,62),(104,226,242),(0,0,0),(0,0,0),(0,0,0),(0,0,0)]
    pal[192:208]=[(0,0,0)]+[(255,242,211)]*15
    pal[208:224]=[(0,0,0),(32,12,17),(70,18,24),(106,22,29),(130,24,30),(154,28,34),(175,34,38),(113,16,26),(206,39,45),(249,83,64)]+[(140,25,33)]*6
    pal[224:240]=list(pal[128:144]);pal[228]=(56,139,75);pal[229]=(94,181,104)
    pal[240:256]=list(pal[128:144]);pal[244]=(83,77,111);pal[245]=(131,122,157)
    # Shifted planar rows: inverse opacity mask, plane 0/1, plane 2/3.
    # Three eight-pixel columns let native word operations composite at any x.
    shifts=bytearray()
    for idx in [20,21,28,29]:
        tile=obj.crop(((idx%8)*16,(idx//8)*16,(idx%8)*16+16,(idx//8)*16+16))
        for shift in range(8):
            for y in range(16):
                for col in range(3):
                    pixels=[tile.getpixel((x-shift,y)) if 0<=x-shift<16 else 0 for x in range(col*8,col*8+8)]
                    mask=sum((1 if p else 0)<<(7-x) for x,p in enumerate(pixels))
                    shifts.extend([mask^255,mask^255])
                    for plane in range(4):shifts.append(sum(((p>>plane)&1)<<(7-x) for x,p in enumerate(pixels)))
    (out/'zombie-shifts.bin').write_bytes(shifts)
    palette=b''.join(struct.pack('<H',(r>>3)|((g>>3)<<5)|((b>>3)<<10)) for r,g,b in pal)
    blob=planar(bg,4)+planar(obj,4)+planar(font,2)+palette
    (out/'graphics.bin').write_bytes(blob)
    (out/'graphics.h').write_text(f'#define BG_BYTES {len(planar(bg,4))}\n#define OBJ_OFFSET {len(planar(bg,4))}\n#define OBJ_BYTES {len(planar(obj,4))}\n#define FONT_OFFSET {len(planar(bg,4))+len(planar(obj,4))}\n#define FONT_BYTES {len(planar(font,2))}\n#define PAL_OFFSET {len(blob)-512}\n')
    for name,im,offset in [('terrain',bg,64),('sprites',obj,128),('font',font,0)]:
        colors=pal[offset:offset+16];im.putpalette([v for c in colors for v in c]+[0]*(768-len(colors)*3));im.resize((im.width*4,im.height*4),Image.Resampling.NEAREST).save(out/(name+'.png'))
    return blob
if __name__=='__main__':build()
