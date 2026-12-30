"""Convert upstream indexed art into a shared native SNES OBJ tile pool.

PNG rows are animations; columns are frames. Empty frames are retained. Every
source index is verified after tiling, flip canonicalization and global sharing.
"""
from pathlib import Path
import argparse,hashlib,json,re,struct
from convert_player_assets import indexed_png
ROOT=Path(__file__).resolve().parents[2]
VERSION='native-obj-pool-v6-sliding-columns'

def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def flipped(pixels,size,flags):
    return tuple(pixels[(size-1-y if flags&2 else y)*size+(size-1-x if flags&1 else x)]
                 for y in range(size) for x in range(size))

def encode(pixels,size):
    result=bytearray(32 if size==8 else 128)
    for y in range(size):
        for x in range(size):
            value=pixels[y*size+x]
            start=((y//8)*(size//8)+x//8)*32+(y&7)*2
            for plane in range(4):
                if value&(1<<plane):result[start+(plane//2)*16+(plane&1)]|=1<<(7-(x&7))
    return bytes(result)

def decode(data,size):
    return tuple(sum(((data[((y//8)*(size//8)+x//8)*32+(y&7)*2+(p//2)*16+(p&1)]>>(7-(x&7)))&1)<<p
                     for p in range(4)) for y in range(size) for x in range(size))

def columns(width,shift):
    """The 16-pixel columns a frame is cut into: where each begins and ends. A
    picture that slides in from the left (shift: pixels still to come) is cut
    where it is cut at rest. Its whole columns are then the same blocks, and
    only the one at the edge needs art of its own."""
    return [(max(0,x-shift),min(x+16-shift,width)) for x in range(0,width+shift,16) if x+16>shift and x-shift<width]

def generate(force=False):
    spec=ROOT/'res/native-sprites.res'
    declarations=re.findall(r'^SPRITE\s+(\w+)\s+"([^"]+)"\s+(\d+)\s+(\d+)',spec.read_text(),re.M)
    assert len(declarations)==357 and len({r[0] for r in declarations})==357
    view_spec=ROOT/'res/native-sprite-views.json'
    views=json.loads(view_spec.read_text());view_map={v['name']:v for v in views}
    dimensions_spec=ROOT/'res/native-sprite-dimensions.json'
    dimensions=json.loads(dimensions_spec.read_text())
    assert set(dimensions)<={r[0] for r in declarations}
    assert len(view_map)==len(views) and not (set(view_map)&{r[0] for r in declarations})
    declarations += [(v['name'],v['path'],v['width']//8,v['height']//8) for v in views]
    inputs={p.relative_to(ROOT).as_posix():sha(p) for p in [spec,view_spec,dimensions_spec,Path(__file__).resolve(),ROOT/'tools/native/convert_player_assets.py',
        *sorted({ROOT/'res'/r[1] for r in declarations}|{ROOT/'res'/v['palette_path']for v in views if 'palette_path'in v})]}
    out=ROOT/'out/native-sprites';out.mkdir(exist_ok=True)
    manifest=out/'assets.json';cpath=ROOT/'src/native_sprite_data.c';hpath=ROOT/'src/native_sprite_data.h'
    if not force and manifest.exists() and cpath.exists() and hpath.exists():
        previous=json.loads(manifest.read_text())
        if previous.get('version')==VERSION and previous.get('inputs')==inputs and previous.get('c_sha256')==sha(cpath) and previous.get('h_sha256')==sha(hpath):
            print('Native sprite pool unchanged:',previous['sprites'],'sprites,',previous['blocks'],'shared blocks')
            return previous
    block_lookup={};blocks=[];palette_lookup={};palettes=[];parts=[];frames=[];sprites=[(0,0,0,0,0,0,0)]
    masks=[0];inventory=[];verified=0;raw_bytes=0;expected_frames=[]
    for name,file,tw,th in declarations:
        w,h,image,palette=indexed_png(ROOT/'res'/file);fw=int(tw)*8;fh=int(th)*8
        if name in dimensions:
            fw,fh=dimensions[name]
            assert (w,h)==(fw,fh),(name,'review changed single-frame source dimensions')
        view=view_map.get(name)
        if view:
            assert fw==view['width'] and fh==view['height'] and len(view['origins'])>0
            rows=[[] for _ in range(fh)]
            for number,(x,y) in enumerate(view['origins']):
                repeat=view.get('repeat_size',[fw,fh]);sw,sh=repeat
                assert 0<sw<=fw and 0<sh<=fh
                assert 0<=x<=w-sw and 0<=y<=h-sh,(name,'source view outside PNG')
                shift=view.get('row_shifts',[0]*len(view['origins']))[number]
                column_shift=view.get('column_shifts',[0]*len(view['origins']))[number]
                assert 0<=shift<=fh
                assert 0<=column_shift<=fw
                for row in range(fh):
                    rows[row].extend(image[y+(row+shift)%sh][x+(col+column_shift)%sw]
                                     if row+shift<fh and col+column_shift<fw else 0 for col in range(fw))
                if 'keep_colors' in view:
                    for row in range(fh):
                        for col in range(fw):
                            if rows[row][number*fw+col] not in view['keep_colors']:rows[row][number*fw+col]=0
                if 'health_fills' in view:
                    active,drain=view['health_fills'][number]
                    assert fw==fh==8 and 0<=active<=8 and 0<=drain<=8
                    for row in range(2,6):
                        for col in range(8):rows[row][number*fw+col]=6 if col<active else 4 if col<drain else 5
            image=rows;w=fw*len(view['origins']);h=fh
        assert 0<fw<=255 and 0<fh<=255,(name,'invalid frame dimensions')
        nf,na=w//fw,h//fh;assert 0<nf<=255 and 0<na<=255
        padding_pixels=w*h-(nf*fw)*(na*fh)
        if padding_pixels:
            assert all(image[y][x]==0 for y in range(h) for x in range(w) if x>=nf*fw or y>=na*fh),(name,'nontransparent pixels outside declared frame grid')
        used={v for row in image for v in row}
        assert max(used)<16 and max(used)<len(palette)//3,(name,'palette indices exceed source/4bpp')
        if view and 'palette_path'in view:
            # Same indexed pixels, with the palette selected by upstream AI.
            # No RGB approximation or replacement tile payload is necessary.
            _,_,_,palette=indexed_png(ROOT/'res'/view['palette_path'])
            assert max(used)<len(palette)//3,(name,'alternate palette lacks source indices')
        colors=[0]*16
        for i in range(1,min(16,len(palette)//3)):
            r,g,b=palette[i*3:i*3+3];colors[i]=(r>>3)|((g>>3)<<5)|((b>>3)<<10)
        key=tuple(colors)
        if key not in palette_lookup:palette_lookup[key]=len(palettes);palettes.append(key)
        pal=palette_lookup[key];assert pal<=255
        slides=view.get('column_shifts') if view and 'repeat_size' not in view else None
        first_frame=len(frames);max_parts=0;max_line_objects=0;max_line_tiles=0;frame_blocks=[]
        for anim in range(na):
            for frame in range(nf):
                original=[image[anim*fh+y][frame*fw:frame*fw+fw] for y in range(fh)]
                rebuilt=[[0]*fw for _ in range(fh)];first_part=len(parts);resident=set()
                for cy in range(0,fh,16):
                    for cx,end in columns(fw,slides[anim*nf+frame] if slides else 0):
                        tile=tuple(original[cy+y][cx+x] if cy+y<fh and cx+x<end else 0 for y in range(16) for x in range(16))
                        nonempty=[]
                        for q in range(4):
                            qx=(q&1)*8;qy=(q>>1)*8
                            small=tuple(tile[(qy+y)*16+qx+x] for y in range(8) for x in range(8))
                            if any(small):nonempty.append((qx,qy,small))
                        if not nonempty:continue
                        cells=[(cx+x,cy+y,8,p) for x,y,p in nonempty] if len(nonempty)<=2 else [(cx,cy,16,tile)]
                        if view and view.get('compact_8x8'):
                            occupied=[(x,y)for y in range(16)for x in range(16)if tile[y*16+x]]
                            left=min(x for x,y in occupied);top=min(y for x,y in occupied)
                            right=max(x for x,y in occupied);bottom=max(y for x,y in occupied)
                            if right-left<8 and bottom-top<8:
                                left=min(left,8);top=min(top,8)
                                small=tuple(tile[(top+y)*16+left+x]for y in range(8)for x in range(8))
                                cells=[(cx+left,cy+top,8,small)]
                        for x,y,size,pixels in cells:
                            candidates=[flipped(pixels,size,f) for f in range(4)]
                            canonical=min(candidates);flags=candidates.index(canonical)
                            packed=encode(canonical,size);block_key=(size,packed)
                            if block_key not in block_lookup:
                                block_lookup[block_key]=len(blocks);blocks.append(block_key)
                            block=block_lookup[block_key];resident.add(block)
                            decoded=flipped(decode(blocks[block][1],size),size,flags)
                            for py in range(size):
                                for px in range(size):
                                    if x+px<fw and y+py<fh:rebuilt[y+py][x+px]=decoded[py*size+px]
                                    else:assert decoded[py*size+px]==0
                            parts.append((block,x,y,flags|(4 if size==8 else 0),0));raw_bytes+=len(packed)
                assert rebuilt==original,(name,anim,frame,'native pixel round trip differs')
                count=len(parts)-first_part;assert count<=128,(name,anim,frame,'single frame exceeds OAM')
                frame_parts=parts[first_part:]
                line_objects=max(sum(p[2]<=line<p[2]+(8 if p[3]&4 else 16) for p in frame_parts) for line in range(fh))
                line_tiles=max(sum((1 if p[3]&4 else 2) for p in frame_parts if p[2]<=line<p[2]+(8 if p[3]&4 else 16)) for line in range(fh))
                assert line_objects<=32 and line_tiles<=34,(name,anim,frame,'single asset exceeds SNES scanline limits')
                max_line_objects=max(max_line_objects,line_objects);max_line_tiles=max(max_line_tiles,line_tiles)
                frames.append((first_part,count,0));max_parts=max(max_parts,count);frame_blocks.append(resident)
                expected_frames.append((fw,fh,hashlib.sha256(bytes(v for row in original for v in row)).hexdigest()))
                verified+=fw*fh
        verified+=padding_pixels
        sprites.append((first_frame,nf,na,fw,fh,pal,0));masks.append(sum(1<<v for v in used if v))
        transition=max([len(s) for s in frame_blocks]+[len(a|b) for a,b in zip(frame_blocks,frame_blocks[1:])])
        frame_bytes=max(sum(len(blocks[i][1]) for i in frame) for frame in frame_blocks)
        # Animation state changes can jump between any two frames. Count actual
        # 8x8/16x16 tile bytes, not one padded 16x16 cache cell for every part.
        pair_bytes=max(sum(len(blocks[i][1]) for i in a|b) for a in frame_blocks for b in frame_blocks)
        inventory.append(dict(name=name,path=file,frames=nf,animations=na,width=fw,height=fh,palette=pal,
                              palette_path=view.get('palette_path')if view else None,
                              source_origins=view['origins'] if view else None,used_colors=masks[-1],transparent_border_pixels=padding_pixels,max_obj_parts=max_parts,max_adjacent_unique_blocks=transition,
                              max_frame_unique_bytes=frame_bytes,max_two_frame_unique_bytes=pair_bytes,
                              max_scanline_objects=max_line_objects,max_scanline_tiles=max_line_tiles))
    assert len(frames)<65536 and len(parts)<65536 and len(blocks)<65536
    order=sorted(range(len(blocks)),key=lambda i:-len(blocks[i][1]))
    remap={old:new for new,old in enumerate(order)}
    blocks=[blocks[i] for i in order]
    # The last byte repeats what the sprite submission needs most: the flip
    # bits where OAM has them and the size bit of the high table. A frame's last
    # byte is its number of 8-pixel tiles in one row (a 16x16 part counts 2).
    parts=[(remap[b],x,y,f,(f&3)<<6|(0 if f&4 else 2)) for b,x,y,f,_ in parts]
    frames=[(first,count,count+sum(not p[3]&4 for p in parts[first:first+count])) for first,count,_ in frames]
    large_blocks=sum(size==16 for size,data in blocks)
    pixels=bytearray();block_rows=[]
    for size,data in blocks:
        alignment=len(data);padding=(-len(pixels))%alignment;pixels.extend(bytes(padding))
        block_rows.append((len(pixels),len(data),0,0,0));pixels.extend(data)
    assert len(pixels)==large_blocks*128+(len(blocks)-large_blocks)*32
    palette_masks=[0]*len(palettes)
    for sprite,mask in zip(sprites,masks):palette_masks[sprite[5]]|=mask
    # Verify the final reordered/shared ROM pool and final part IDs too.
    for (first,count,_),(fw,fh,expected) in zip(frames,expected_frames):
        rebuilt=[[0]*fw for _ in range(fh)]
        for block,x,y,flags,_ in parts[first:first+count]:
            size=8 if flags&4 else 16;offset,length,*_=block_rows[block]
            assert (block<large_blocks)==(size==16)
            assert offset==(block*128 if block<large_blocks else large_blocks*128+(block-large_blocks)*32)
            restored=flipped(decode(pixels[offset:offset+length],size),size,flags&3)
            for py in range(size):
                for px in range(size):
                    if x+px<fw and y+py<fh:rebuilt[y+py][x+px]=restored[py*size+px]
                    else:assert restored[py*size+px]==0
        assert hashlib.sha256(bytes(v for row in rebuilt for v in row)).hexdigest()==expected
    header='''/* Generated by tools/native/convert_sprite_assets.py. */
#ifndef CS_NATIVE_SPRITE_DATA_H
#define CS_NATIVE_SPRITE_DATA_H
#include <stdint.h>
enum { CS_NATIVE_PART_HFLIP=1, CS_NATIVE_PART_VFLIP=2, CS_NATIVE_PART_SMALL=4 };
typedef struct { uint16_t block; uint8_t x,y,flags,oam; } CSNativePart;
typedef struct { uint16_t first; uint8_t count,tiles; } CSNativeFrame;
typedef struct { uint16_t first; uint8_t frames,animations,width,height,palette,reserved; } CSNativeSprite;
typedef char cs_native_part_layout[(sizeof(CSNativePart)==6)?1:-1];
typedef char cs_native_frame_layout[(sizeof(CSNativeFrame)==4)?1:-1];
typedef char cs_native_sprite_layout[(sizeof(CSNativeSprite)==8)?1:-1];
enum { CS_SPR_NONE=0,
'''
    header+=''.join('    CS_'+row[0]+',\n' for row in declarations)+'    CS_NATIVE_SPRITE_COUNT\n};\n'
    header+='#define CS_NATIVE_BLOCK_COUNT '+str(len(blocks))+'u\n'
    header+='#define CS_NATIVE_LARGE_BLOCK_COUNT '+str(large_blocks)+'u\n'
    header+='#define CS_NATIVE_SMALL_BLOCK_BASE '+str(large_blocks*128)+'UL\n'
    for type_,name,count in [('uint8_t','cs_native_pixels',len(pixels)),
        ('CSNativePart','cs_native_parts',len(parts)),('CSNativeFrame','cs_native_frames',len(frames)),
        ('CSNativeSprite','cs_native_sprites',len(sprites)),('uint16_t','cs_native_used_colors',len(masks)),
        ('uint16_t','cs_native_palette_used_colors',len(palette_masks))]:
        header+='extern const '+type_+' '+name+'['+str(count)+'];\n'
    header+='extern const uint16_t cs_native_palettes['+str(len(palettes))+'][16];\n#endif\n'
    source='''#include "native_sprite_data.h"
#ifdef CS_NATIVE65816
#define CS_SPR_ALIGN(n) __attribute__((aligned(n)))
#else
#define CS_SPR_ALIGN(n)
#endif
'''
    source+='const uint8_t cs_native_pixels['+str(len(pixels))+'] CS_SPR_ALIGN(128) = {\n'
    source+=''.join('    '+','.join('0x%02x'%v for v in pixels[i:i+16])+',\n' for i in range(0,len(pixels),16))+'};\n'
    for type_,name,rows in [('CSNativePart','cs_native_parts',parts),
        ('CSNativeFrame','cs_native_frames',frames),('CSNativeSprite','cs_native_sprites',sprites)]:
        source+='const '+type_+' '+name+'['+str(len(rows))+'] CS_SPR_ALIGN(2) = {\n'
        source+=''.join('    {'+','.join(map(str,r))+'},\n' for r in rows)+'};\n'
    source+='const uint16_t cs_native_used_colors['+str(len(masks))+'] CS_SPR_ALIGN(2) = {\n'
    source+=''.join('    '+','.join(str(v) for v in masks[i:i+16])+',\n' for i in range(0,len(masks),16))+'};\n'
    source+='const uint16_t cs_native_palette_used_colors['+str(len(palette_masks))+'] CS_SPR_ALIGN(2) = {\n'
    source+=''.join('    '+','.join(str(v) for v in palette_masks[i:i+16])+',\n' for i in range(0,len(palette_masks),16))+'};\n'
    source+='const uint16_t cs_native_palettes['+str(len(palettes))+'][16] CS_SPR_ALIGN(2) = {\n'
    source+=''.join('    {'+','.join('0x%04x'%v for v in row)+'},\n' for row in palettes)+'};\n'
    for path,text in [(hpath,header),(cpath,source)]:
        if not path.exists() or path.read_text()!=text:path.write_text(text)
    report=dict(status='passed',version=VERSION,inputs=inputs,sprites=len(declarations),frames=len(frames),parts=len(parts),
                blocks=len(blocks),large_blocks=large_blocks,palettes=len(palettes),verified_pixels=verified,raw_part_bytes=raw_bytes,
                shared_pixel_bytes=len(pixels),metadata_bytes=len(parts)*6+len(frames)*4+len(sprites)*8+len(masks)*2+len(palettes)*34,
                c_sha256=sha(cpath),h_sha256=sha(hpath),inventory=inventory,
                policy='Preserve animation rows, frame columns, empty frames and all source indices; color zero is transparent; RGB8 to hardware RGB5; canonical H/V sharing; split sparse cells into 8x8 OBJs.')
    manifest.write_text(json.dumps(report,indent=2)+'\n')
    print('Native sprite pool:',len(declarations),'sprites,',len(frames),'frames,',len(blocks),'blocks,',len(pixels),'pixel bytes;',verified,'indices verified')
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--force',action='store_true');args=parser.parse_args();generate(args.force)
