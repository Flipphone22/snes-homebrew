"""Exact Core body/rotator composites; gameplay and source subpixel math stay C."""
from pathlib import Path
from PIL import Image
import hashlib,json,re,struct
from convert_sprite_assets import encode,decode,flipped
ROOT=Path(__file__).resolve().parents[2]
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def generate():
    out=ROOT/'out/core-background';out.mkdir(exist_ok=True)
    if(out/'assets.json').exists():
        old=json.loads((out/'assets.json').read_text())
        if all((ROOT/f).exists()and sha(ROOT/f)==h for f,h in old['inputs'].items())and old.get('c_sha256')==sha(ROOT/'src/native_core_data.c')and old.get('h_sha256')==sha(ROOT/'src/native_core_data.h'):
            print('Core composites: exact source hashes unchanged;',old['poses'],'poses,',old['total_bytes'],'ROM bytes');return old
    paths=['src/trig.c','src/ai/coreu.c','src/native_sprite_entities.c']
    crops=[('ucore.png',(0,0,64,96)),('ucore.png',(64,0,128,96)),('ucoreback.png',(0,0,80,96)),('ucoreminif.png',(96,0,128,32)),('ucoreminib.png',(24,0,48,32)),('ucoreminit.png',(32,0,64,8)),('ucoreminif.png',(64,0,96,32))]
    rgb=set();images=[]
    for name,box in crops:
        path=ROOT/'res/sprite'/name;paths.append(path.relative_to(ROOT).as_posix());im=Image.open(path);pal=im.getpalette();im=im.crop(box)
        values=list(im.getdata());colors={i:(pal[i*3]>>3)|((pal[i*3+1]>>3)<<5)|((pal[i*3+2]>>3)<<10)for i in set(values)-{0}}
        rgb.update(colors.values());images.append((im.size,values,colors))
    base_colors=sorted({c for _,_,colors in images[:3]for c in colors.values()});rot_colors=sorted(rgb);assert len(base_colors)==3
    # Distinct indices retain whether a pixel came from the body or rotators.
    # Only the body's three CGRAM colors change on damage. Index0 alone is
    # transparent: source index4's RGB black must remain opaque.
    palette=[0]+base_colors+rot_colors;hurt_palette=palette.copy()
    alt_path=ROOT/'res/sprite/misery2.png';paths.append(alt_path.relative_to(ROOT).as_posix())
    alt=Image.open(alt_path).getpalette()
    alt_colors={i:(alt[i*3]>>3)|((alt[i*3+1]>>3)<<5)|((alt[i*3+2]>>3)<<10)for i in images[0][2]}
    for index,color in images[0][2].items():hurt_palette[1+base_colors.index(color)]=alt_colors[index]
    arts=[];masks=[];references=[[],[]]
    opaque_black=0
    for role,(size,values,colors) in enumerate(images):
        art=Image.new('P',size);art.putdata([(1+base_colors.index(colors[v])if role<3 else 1+len(base_colors)+rot_colors.index(colors[v]))if v else 0 for v in values]);arts.append(art);masks.append(art.point(lambda v:255 if v else 0,'1'))
        opaque_black+=sum(v!=0 and colors[v]==0 for v in values)
        # Independent source alpha and RGB5, without the generated index mask.
        for tint in range(2):
            source_colors=alt_colors if tint and role<3 else colors
            ref=Image.new('RGBA',size)
            ref.putdata([((source_colors[v]&31)*8,((source_colors[v]>>5)&31)*8,((source_colors[v]>>10)&31)*8,255)if v else(0,0,0,0)for v in values])
            references[tint].append(ref)
    assert opaque_black>0
    print('Core semantic palette entries',len(palette),'opaque source black pixels',opaque_black,flush=True)
    text=(ROOT/'src/trig.c').read_text();trig=[]
    for name in ['cos','sin']:
        t=text[text.index('const int16_t '+name):];t=t[t.index('{')+1:t.index('}')]
        vals=[int(x.strip(),0)for x in t.split(',')if x.strip()];trig.append([v if v<32768 else v-65536 for v in vals]);assert len(vals)==256
    cos,sin=trig
    blocks=[];lookup={};raw_tiles=[];encoded=[]
    def tile(raw):
        if raw in lookup:return lookup[raw]
        variants=[bytes(flipped(raw,8,f))for f in range(4)];canonical=min(variants)
        if canonical not in lookup:
            idx=len(blocks);packed=encode(canonical,8);assert bytes(decode(packed,8))==canonical
            blocks.append(packed);raw_tiles.append(canonical)
            for f in range(4):lookup.setdefault(bytes(flipped(canonical,8,f)),idx|((f&1)<<14)|((f&2)<<14))
        return lookup[raw]
    tile(bytes(64));assert lookup[bytes(64)]==0
    def paint(canvas,which,x,y):canvas.paste(arts[which],(x,y),masks[which])
    def rgba(im,colors):
        rgb=[]
        for c in colors:rgb.extend([(c&31)*8,((c>>5)&31)*8,((c>>10)&31)*8])
        converted=im.copy();converted.putpalette(rgb+[0]*(768-len(rgb)))
        converted=converted.convert('RGBA');converted.putalpha(im.point(lambda v:255 if v else 0,'L'));return converted.tobytes()
    def map_image(im):
        raw=im.tobytes();words=[0]*1024
        for ty in range(26):
            for tx in range(20):
                chunk=b''.join(raw[(ty*8+y)*160+tx*8:(ty*8+y)*160+tx*8+8]for y in range(8));words[ty*32+tx]=tile(chunk)
        return words
    bases=[]
    for variant in range(2):
        im=Image.new('P',(160,208));paint(im,variant&1,0,48);paint(im,2,64,48);bases.append(map_image(im))
    static_tiles=len(blocks);row_pool=[];row_intern={};map_pool=[];map_intern={};needed_pool=[];needed_intern={};delta_pool=bytearray();delta_intern={};poses=[];phase_base=[];ny=[];xclasses=[];yclasses=[]
    def delta(words,base):
        data=bytearray();at=0
        while at<1024:
            if words[at]==base[at]:at+=1;continue
            first=at;part=[]
            while at<1024 and words[at]!=base[at]and len(part)<255:part.append(words[at]);at+=1
            data.extend(struct.pack('<HB',first,len(part)));data.extend(struct.pack('<'+'H'*len(part),*part))
        data.extend(b'\xff\xff');data=bytes(data)
        if data not in delta_intern:delta_intern[data]=len(delta_pool);delta_pool.extend(data)
        return delta_intern[data]
    def verify(words,expected):
        rebuilt=bytearray(160*208)
        for ty in range(26):
            for tx in range(20):
                v=words[ty*32+tx];raw=bytes(flipped(raw_tiles[v&16383],8,((v>>14)&1)|((v>>14)&2)))
                for y in range(8):rebuilt[(ty*8+y)*160+tx*8:(ty*8+y)*160+tx*8+8]=raw[y*8:y*8+8]
        assert bytes(rebuilt)==expected.tobytes()
    for phase in range(128):
        other=(phase+64)&127;angles=[(phase+192)&255,(other+192)&255,(phase+64)&255,(other+64)&255]
        xx=[tuple((f*16+cos[a]*48)>>9 for a in angles)for f in range(32)];yy=[tuple((f*16+sin[a]*80)>>9 for a in angles)for f in range(32)]
        xs=list(dict.fromkeys(xx));ys=list(dict.fromkeys(yy));phase_base.append(len(poses));ny.append(len(ys));xclasses.extend(xs.index(v)for v in xx);yclasses.extend(ys.index(v)for v in yy)
        for x in xs:
            for y in ys:
                positions=list(zip(x,y));maps=[]
                # The face is between the body and front minicores in OAM.
                # Their bounds never overlap, so retaining the face as OBJ is exact.
                for i in [0,1]:assert not(x[i]+48<64 and x[i]+104>8 and y[i]+80<114 and y[i]+120>82)
                def mini(im,i):
                    dx,dy=positions[i];paint(im,6 if variant&2 else 3,dx+48,dy+80);paint(im,4,dx+80,dy+80);paint(im,5,dx+56,dy+112)
                for variant in range(4):
                    im=Image.new('P',(160,208));mini(im,3);mini(im,2);paint(im,variant&1,0,48);paint(im,2,64,48);mini(im,1);mini(im,0)
                    words=map_image(im);verify(words,im);maps.append(words)
                    for tint,colors in enumerate([palette,hurt_palette]):
                        ref=Image.new('RGBA',(160,208))
                        def ref_paint(role,x,y):ref.alpha_composite(references[tint][role],(x,y))
                        def ref_mini(i):
                            dx,dy=positions[i];ref_paint(6 if variant&2 else 3,dx+48,dy+80);ref_paint(4,dx+80,dy+80);ref_paint(5,dx+56,dy+112)
                        ref_mini(3);ref_mini(2);ref_paint(variant&1,0,48);ref_paint(2,64,48);ref_mini(1);ref_mini(0)
                        assert rgba(im,colors)==ref.tobytes(),('original RGBA mismatch',phase,variant,tint)
                needed=[tuple(sorted({v&16383 for v in m}))for m in maps]
                for ns in needed:
                    assert len(ns)<=384,('pose tiles',phase,len(ns))
                    if ns not in needed_intern:needed_intern[ns]=len(needed_pool);needed_pool.extend(ns)
                offsets=[]
                for words in maps:
                    rowids=[]
                    for row in range(26):
                        rowdata=tuple(words[row*32:row*32+20])
                        if rowdata not in row_intern:row_intern[rowdata]=len(row_pool)//20;row_pool.extend(rowdata)
                        rowids.append(row_intern[rowdata])
                    rowids=tuple(rowids)
                    if rowids not in map_intern:map_intern[rowids]=len(map_pool);map_pool.extend(rowids)
                    offsets.append(map_intern[rowids])
                poses.append(([needed_intern[n]for n in needed],offsets,list(map(len,needed)),[v for pair in positions for v in pair]))
        if phase%16==0:print('Core phase',phase,'poses',len(poses),'tiles',len(blocks),flush=True)
    assert len(blocks)<16384 and len(poses)<65536
    max_pair=0
    for phase in range(128):
        current=poses[phase_base[phase]:phase_base[phase+1]if phase<127 else len(poses)]
        for step in [0,1,2]:
            other=(phase+step)&127;following=poses[phase_base[other]:phase_base[other+1]if other<127 else len(poses)]
            for a in current:
                for b in following:
                    for va in range(4):
                        for vb in range(4):
                            x=set(needed_pool[a[0][va]:a[0][va]+a[2][va]]);y=set(needed_pool[b[0][vb]:b[0][vb]+b[2][vb]]);max_pair=max(max_pair,len(x|y))
    print('Core maximum transition resident tiles',max_pair,flush=True)
    def array(name,typ,values):return 'const '+typ+' '+name+'['+str(len(values))+']={\n'+''.join(' '+','.join(map(str,values[i:i+24]))+',\n'for i in range(0,len(values),24))+'};\n'
    body='/* Exact source composites generated offline. */\n#include "native_core_data.h"\n'
    assert len(palette)<=16 and len(palette)==len(hurt_palette)
    body+=array('cs_core_pixels','uint8_t',list(b''.join(blocks)))
    body+=array('cs_core_palette','uint16_t',palette+[0]*(16-len(palette))).replace(']={','] __attribute__((aligned(32)))={')
    body+=array('cs_core_hurt_palette','uint16_t',hurt_palette+[0]*(16-len(hurt_palette))).replace(']={','] __attribute__((aligned(32)))={')
    from pack_core_rows import pack
    packed_rows,row_packing=pack(row_pool,map_pool)
    (out/'rows-reference.bin').write_bytes(struct.pack('<%dH'%len(row_pool),*row_pool))
    (out/'maps-reference.bin').write_bytes(struct.pack('<%dH'%len(map_pool),*map_pool))
    for name,typ,values in packed_rows:body+=array(name,typ,values)
    body+=array('cs_core_phase_base','uint16_t',phase_base)+array('cs_core_ycount','uint8_t',ny)
    body+=array('cs_core_xclass','uint8_t',xclasses)+array('cs_core_yclass','uint8_t',yclasses)
    body+='const CSCorePose cs_core_poses['+str(len(poses))+']={\n'+''.join('{{'+','.join(map(str,ds))+'},{'+','.join(map(str,p))+'}},\n'for n,ds,c,p in poses)+'};\n'
    header="""#ifndef CS_NATIVE_CORE_DATA_H
#define CS_NATIVE_CORE_DATA_H
#include <stdint.h>
typedef struct {uint32_t rows[4];int8_t xy[8];} CSCorePose;
extern const uint8_t cs_core_pixels[],cs_core_xclass[],cs_core_yclass[],cs_core_ycount[];
extern const uint16_t cs_core_palette[16],cs_core_hurt_palette[16],cs_core_row_templates[],cs_core_row_offsets[],cs_core_phase_base[128];
extern const uint8_t cs_core_row_data[],cs_core_row_banks[];
extern const uint16_t cs_core_map_groups[],cs_core_map_words[];
uint16_t cs_core_map_row(uint32_t index);
void cs_core_decode_row(uint16_t row,uint16_t *out);
extern const CSCorePose cs_core_poses[];
#define CS_CORE_STATIC_TILES """+str(static_tiles)+'u\n#endif\n'
    for file,contents in [('native_core_data.c',body),('native_core_data.h',header)]:
        target=ROOT/'src'/file
        if not target.exists()or target.read_text()!=contents:target.write_text(contents)
    sizes=dict(tile_bytes=len(blocks)*32,row_map_bytes=row_packing['packed_bytes'],pose_bytes=len(poses)*24,lookup_bytes=128*2+128+8192,palette_bytes=64)
    assert max_pair<=512
    paths.append('tools/native/pack_core_rows.py')
    report=dict(row_packing=row_packing,status='passed',c_sha256=sha(ROOT/'src/native_core_data.c'),h_sha256=sha(ROOT/'src/native_core_data.h'),map_rows=len(row_pool)//20,max_transition_tiles=max_pair,poses=len(poses),atlas_tiles=len(blocks),static_tiles=static_tiles,max_pose_tiles=max(max(p[2])for p in poses),sizes=sizes,total_bytes=sum(sizes.values()),variants=4,rotator_colors=rot_colors,verified_pixels=len(poses)*4*160*208,verified_rgba_pixels=len(poses)*8*160*208,opaque_source_black_pixels=opaque_black,semantic_body_rotator_colors=True,inputs={f:sha(ROOT/f)for f in sorted(set(paths))+[Path(__file__).resolve().relative_to(ROOT).as_posix()]},policy='Independent original PNG alpha/RGB5 comparison, including opaque black, under normal and PAL_Miza body palettes. Both body frames, four closed/open rotators, source subpixel positions/order; retained face cannot overlap front rotators. Body and rotator indices remain distinct so damage never recolors rotators.')
    (out/'assets.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
    return report
if __name__=='__main__':generate()
