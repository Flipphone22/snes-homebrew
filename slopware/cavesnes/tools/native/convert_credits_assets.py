"""Compile complete credits programs, source art and bounded Mode5 text plans."""
from pathlib import Path
from PIL import Image
import hashlib,json,re,struct,subprocess
from convert_sprite_assets import encode,decode,indexed_png
from audit_stage_assets import decode as decode_slz
ROOT=Path(__file__).resolve().parents[2]
TEXT,ICON,WAIT,MOVE,SONG,SONG_FADE,FLAG_JUMP,JUMP,LABEL,PALETTE,LOADPXE,END=range(12)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def rle(data):
    out=bytearray();i=0
    while i<len(data):
        run=1
        while i+run<len(data)and data[i+run]==data[i]and run<128:run+=1
        if run>=3:out.extend([127+run,data[i]]);i+=run;continue
        start=i;i+=run
        while i<len(data)and i-start<128:
            n=1
            while i+n<len(data)and data[i+n]==data[i]and n<3:n+=1
            if n>=3:break
            i+=min(n,128-(i-start))
        out.append(i-start-1);out.extend(data[start:i])
    assert unrle(out)==bytes(data)
    return bytes(out)
def unrle(data):
    out=bytearray();i=0
    while i<len(data):
        c=data[i];i+=1;n=(c&127)+1
        if c&128:out.extend([data[i]]*n);i+=1
        else:out.extend(data[i:i+n]);i+=n
    return bytes(out)

def lz(data):
    """4 KiB history, eight literal/backreference tokens per flag byte."""
    result=bytearray();i=0
    while i<len(data):
        mark=len(result);result.append(0);flags=0
        for bit in range(8):
            if i==len(data):break
            best=distance=0;at=i;start=max(0,i-4096)
            for _ in range(32 if len(data)-i>=3 else 0):
                at=data.rfind(data[i:i+3],start,at)
                if at<0:break
                n=3
                while n<18 and i+n<len(data)and data[at+n]==data[i+n]:n+=1
                if n>best:best=n;distance=i-at
                if best==18:break
            if best>=3:flags|=1<<bit;result.extend(struct.pack('<H',((best-3)<<12)|(distance-1)));i+=best
            else:result.append(data[i]);i+=1
        result[mark]=flags
    assert unlz(result,len(data))==data
    return bytes(result)

def unlz(data,length):
    result=bytearray();i=0
    while len(result)<length:
        flags=data[i];i+=1
        for bit in range(8):
            if len(result)==length:break
            if flags&(1<<bit):
                word=struct.unpack_from('<H',data,i)[0];i+=2;distance=(word&4095)+1;n=(word>>12)+3
                assert distance<=len(result)and len(result)+n<=length
                for _ in range(n):result.append(result[-distance])
            else:result.append(data[i]);i+=1
    assert i==len(data)
    return bytes(result)
def flip(raw,h,v):
    rows=[raw[y*16:y*16+16]for y in range(8)]
    return b''.join(r[::-1]if h else r for r in(rows[::-1]if v else rows))
def pack_pair(raw,bpp):
    out=bytearray()
    for side in [0,8]:
        part=bytes(raw[y*16+x]for y in range(8)for x in range(side,side+8))
        if bpp==4:out.extend(encode(part,8))
        else:
            for y in range(8):
                for bit in [0,1]:out.append(sum(((part[y*8+x]>>bit)&1)<<(7-x)for x in range(8)))
    # Decode the emitted SNES bitplanes independently, rather than proving only
    # that the pre-encoding canonical image survives its flip transform.
    restored=bytearray(128)
    for y in range(8):
        for x in range(16):
            base=(x//8)*8*bpp;mask=128>>(x&7)
            restored[y*16+x]=sum((1<<p)for p in range(bpp)if out[base+(p//2)*16+y*2+(p&1)]&mask)
    assert restored==raw,('credits bitplane roundtrip',bpp)
    return bytes(out)
class Pairs:
    def __init__(self,bpp):self.bpp=bpp;self.raw=[bytes(128)];self.packed=[bytes(64 if bpp==4 else 32)];self.ids={bytes(128):0}
    def tile(self,raw):
        variants=[flip(raw,h,v)for h,v in [(0,0),(1,0),(0,1),(1,1)]];canonical=min(variants)
        if canonical not in self.ids:
            n=len(self.raw);self.raw.append(canonical);self.packed.append(pack_pair(canonical,self.bpp))
            for f,(h,v)in enumerate([(0,0),(1,0),(0,1),(1,1)]):self.ids.setdefault(flip(canonical,h,v),n|((f&1)<<14)|((f&2)<<14))
        return self.ids[raw]

def infirmary(pool,base,colors):
    """Flatten only the stationary lower actors, in original PXE draw order.

    The leftmost bed extends outside the BG window and remains OBJ. Patients,
    doctor and nurse all remain OBJ above these layers. Medic blink/direction
    select four exact maps; its C update continues to run.
    """
    background=[[colors[v]if v else 0x1000 for v in row]for row in base]
    bins=[];pal_ids=[0,3,4,5,6,7];maps=[];canvases=[];checked=0;table=(ROOT/'res/npc.tbl').read_bytes()
    pxe=(ROOT/'res/Stage/e_Maze.pxe').read_bytes()
    actors=[struct.unpack_from('<6H',pxe,8+i*12)for i in range(struct.unpack_from('<I',pxe,4)[0])]
    assert [(a[0],a[1],a[4],a[5])for a in actors if a[4]in [306,34]]==[(16,11,306,0),(10,12,34,0),(12,12,34,0),(14,12,34,0),(18,12,34,0)]
    sprites={}
    for name,w,h,type in [('bed',32,16,34),('balrog_medic',40,24,306)]:
        _,_,pixels,palette=indexed_png(ROOT/'res/sprite'/f'{name}.png')
        left,top,_,_=table[361*20+type*4:361*20+type*4+4]
        sprites[name]=(w,h,pixels,[(palette[i]>>3)|((palette[i+1]>>3)<<5)|((palette[i+2]>>3)<<10)for i in range(0,len(palette),3)],left,top)
    def paint(canvas,name,cx,cy,frame,flip):
        w,h,pixels,palette,left,top=sprites[name];ox=cx+(left-w if flip else-left)-160;oy=cy-top
        for y in range(h):
            for x in range(w):
                value=pixels[y][frame*w+(w-1-x if flip else x)]
                if value:
                    assert 0<=ox+x<160 and 0<=oy+y<240
                    canvas[oy+y][ox+x]=palette[value]
    for pose in range(4):
        canvas=[row[:]for row in background];paint(canvas,'balrog_medic',264,196,pose&1,pose>>1)
        for cx in [200,232,296]:paint(canvas,'bed',cx,200,0,0)
        words=[]
        for y in range(30):
            for x in range(20):
                raw_rgb=[canvas[y*8+yy][x*8+xx]for yy in range(8)for xx in range(8)]
                old_rgb=[background[y*8+yy][x*8+xx]for yy in range(8)for xx in range(8)]
                if raw_rgb==old_rgb:
                    raw=bytes(base[y*8+yy][x*8+xx]for yy in range(8)for xx in range(8));pal=2
                else:
                    needed=set(raw_rgb)-{0x1000};assert len(needed)<=15,('infirmary tile colors',x,y,len(needed))
                    candidates=[(len(needed-set(b)),i)for i,b in enumerate(bins)if len(needed|set(b))<=15]
                    if candidates:_,index=min(candidates)
                    else:index=len(bins);assert index<6;bins.append([])
                    bins[index].extend(sorted(needed-set(bins[index])));pal=pal_ids[index]
                    raw=bytes(0 if v==0x1000 else bins[index].index(v)+1 for v in raw_rgb)
                    assert [0x1000 if not v else bins[index][v-1]for v in raw]==raw_rgb
                    checked+=64
                key=pool.tile(bytes(v for v in raw for _ in range(2)))
                words.append((key&16383)*2|(key&49152)|(pal<<10))
        maps.append(words)
        canvases.append(canvas)
    for y in range(30):
        if any(maps[p][y*20:y*20+20]!=maps[0][y*20:y*20+20]for p in range(1,4)):
            assert 23<=y<26,('infirmary patch outside medic rows',y)
    patch=[]
    for words in maps:
        for y in range(23,26):patch.extend([0]*20+words[y*20:y*20+20]+[0]*24)
    palettes=[]
    for i in range(6):palettes.extend([0x1000]+(bins[i]if i<len(bins)else[])+[0]*(15-(len(bins[i])if i<len(bins)else 0)))
    verified=0;references={}
    for pose,words in enumerate(maps):
        path=ROOT/'out/native-credits'/f'infirmary-pose-{pose}.rgb15'
        values=[v for row in canvases[pose]for v in row];path.write_bytes(struct.pack('<'+str(len(values))+'H',*values));references[str(path.relative_to(ROOT))]=sha(path)
        for y in range(30):
            for x in range(20):
                word=words[y*20+x];raw=flip(pool.raw[(word&1023)//2],bool(word&16384),bool(word&32768));pal=(word>>10)&7
                lookup=colors if pal==2 else palettes[pal_ids.index(pal)*16:pal_ids.index(pal)*16+16]
                for yy in range(8):
                    for xx in range(8):
                        value=raw[yy*16+xx*2];assert raw[yy*16+xx*2+1]==value
                        rgb=lookup[value]if value else 0x1000
                        assert rgb==canvases[pose][y*8+yy][x*8+xx],('infirmary source pixel',pose,x,y,xx,yy)
                        verified+=1
    path=ROOT/'out/native-credits/infirmary-base-palette.bin';path.write_bytes(struct.pack('<16H',*colors));references[str(path.relative_to(ROOT))]=sha(path)
    return maps[0],patch,palettes,dict(poses=4,source_pixels_checked=verified,composite_pixels_checked=checked,palette_banks=len(bins),sprites=['SPR_Bed','SPR_BalrogMedic'],retained_obj_bed_center=168,reference_files=references)
def programs(out,source):
    casts=re.search(r'enum Casts\s*\{.*?\};',source,re.S)[0]
    body=source.split('const credits_info_def credits_info[] = {',1)[1].split('\n};',1)[0]
    macros='''
#define C_TEXT(s,j) {0,j,0,s}
#define C_ICON(i,p) {1,i,p,0}
#define C_WAIT(n) {2,n,0,0}
#define C_MOVE(n) {3,n,0,0}
#define C_SONG(n) {4,n,0,0}
#define C_SONG_FADE() {5,0,0,0}
#define C_FLAG_JUMP(f,l) {6,f,l,0}
#define C_JUMP(l) {7,l,0,0}
#define C_LABEL(l) {8,l,0,0}
#define C_LOADPXE() {10,0,0,0}
#define C_END() {11,0,0,0}
'''
    probe='#include <stdint.h>\n#include <stdio.h>\n#include <string.h>\n'+macros+casts+'\ntypedef struct{uint16_t cmd,a,b;const char *s;} Row;\nstatic const Row rows[]={'+body+'\n};\n'
    probe+='int main(void){for(unsigned i=0;i<sizeof(rows)/sizeof(rows[0]);i++){const Row*r=rows+i;uint16_t n=r->s?strlen(r->s):0;uint16_t words[4]={r->cmd,r->a,r->b,n};fwrite(words,2,4,stdout);if(n)fwrite(r->s,1,n,stdout);}return 0;}\n'
    (out/'program.c').write_text(probe)
    subprocess.run(['gcc','-std=c11','-O2',str(out/'program.c'),'-o',str(out/'program')],check=True)
    data=subprocess.check_output([str(out/'program')]);rows=[];i=0
    while i<len(data):
        cmd,a,b,n=struct.unpack_from('<4H',data,i);i+=8;rows.append(dict(cmd=cmd,a=a,b=b,text=data[i:i+n].decode('ascii')));i+=n
    assert rows[-1]['cmd']==END and {r['a']for r in rows if r['cmd']==FLAG_JUMP}=={2000}
    return rows
def text_plans(rows,arrays,out):
    font=arrays['cs_dialog_font'];widths=arrays['cs_dialog_widths'];ascii_font=(ROOT/'res/cjk_ascii.dat').read_bytes()
    localized=[];inputs=['res/cjk_ascii.dat'];remaps=[]
    for lang,name in [('ja','cjk_ja_mplus.dat'),('zh','cjk_zh_zpix.dat'),('ko','cjk_ko_galmuri.dat')]:
        path=ROOT/'res/strings'/f'{lang}_credits.dat';strings=path.read_bytes();glyphs=(ROOT/'res'/name).read_bytes();inputs.extend([str(path.relative_to(ROOT)),'res/'+name])
        if lang=='zh':
            assert len(strings)==227*32 and not any(r['cmd']==TEXT and r['a']in[225,226]for r in rows)
            strings=strings[:224*32]+bytes(64)+strings[224*32:];remaps.append('ZH: insert unused contributor rows225/226; preserve messages227..229')
        assert len(strings)==229*32
        localized.append((strings,glyphs))
    pool=Pairs(2);row_pool=[tuple([0]*32)];row_ids={row_pool[0]:0};patches=[(0,0,0)];patch_ids={patches[0]:0};indices=[];max_union=0;timelines=[];reflows=[]
    def keyrow(canvas,y):
        words=[]
        for x in range(32):words.append(pool.tile(b''.join(canvas[((y*8+yy)&255)*512+x*16:((y*8+yy)&255)*512+x*16+16]for yy in range(8))))
        t=tuple(words)
        if t not in row_ids:row_ids[t]=len(row_pool);row_pool.append(t)
        return row_ids[t]
    for ending in range(2):
      for language in range(4):
        canvas=bytearray(512*256);maps=[0]*1024;selector=[0]*len(rows);pc=back=wait=0;text_y=29;text_x=0;ticks=0
        while rows[pc]['cmd']!=END:
            ticks+=1;assert ticks<100000;back=(back+1)&65535
            before=set(k&16383 for k in maps)
            if not back&15:
                text_y=(text_y+1)&65535;y=(text_y+1)&31
                canvas[y*8*512:(y+1)*8*512]=bytes(8*512);maps[y*32:y*32+32]=[0]*32
            if wait:wait-=1
            while not wait:
                r=rows[pc];cmd=r['cmd'];a=r['a'];b=r['b']
                if cmd==TEXT and (language==0 or a):
                    y=(text_y&31)*8;x=text_x*2
                    def put(xx,yy,c):
                        assert 0<=xx<512,('credits text outside viewport',language,pc,xx)
                        canvas[((yy&255)*512)+xx]=c
                    if not language:
                        width=sum(widths[ch-32]for ch in r['text'].encode('ascii'))*2
                        assert width<=512
                        if x+width>512:
                            reflows.append(dict(ending=ending,command=pc,text=r['text'],source_x=x,adapted_x=512-width));x=512-width
                        for ch in r['text'].encode('ascii'):
                            assert 32<=ch<128
                            for yy in range(12):
                                bits=font[(ch-32)*12+yy]
                                for xx in range(8):
                                    if bits&(128>>xx):put(x+xx*2,y+yy,1);put(x+xx*2+1,y+yy,1)
                            x+=widths[ch-32]*2
                    else:
                        strings,glyphs=localized[language-1];s=strings[(a-1)*32:a*32];at=0;scale=1 if text_x>=128 else 2
                        while at<len(s)and s[at]>=32:
                            ch=s[at];at+=1
                            if ch>=224:
                                assert at<len(s)and s[at]>=32;code=(ch-224)*96+s[at]-32;at+=1;bitmap=glyphs[code*32:code*32+32]
                            else:assert ch<128;bitmap=ascii_font[(ch-32)*32:(ch-31)*32]
                            assert len(bitmap)==32
                            for yy in range(16):
                                bits=int.from_bytes(bitmap[yy*2:yy*2+2],'big');last=0
                                for xx in range(12):
                                    v=bool(bits&(0x8000>>xx));c=1 if v else 2 if last else 0;last=v
                                    for dx in range(scale):put(x+xx*scale+dx,y+yy,c)
                            x+=12*scale
                    p=(keyrow(canvas,text_y&31),keyrow(canvas,(text_y+1)&31),text_y&31)
                    if p not in patch_ids:patch_ids[p]=len(patches);patches.append(p)
                    selector[pc]=patch_ids[p]
                    maps[(text_y&31)*32:(text_y&31)*32+32]=row_pool[p[0]]
                    maps[((text_y+1)&31)*32:((text_y+1)&31)*32+32]=row_pool[p[1]]
                elif cmd==WAIT:wait=a
                elif cmd==MOVE:text_x=(a>>3)*8
                elif cmd in[FLAG_JUMP,JUMP]:
                    if cmd==JUMP or ending:
                        label=b if cmd==FLAG_JUMP else a
                        pc=next(i for i in range(pc+1,len(rows))if rows[i]['cmd']==LABEL and rows[i]['a']==label)
                elif cmd==END:break
                pc+=1
                if rows[pc]['cmd']==END:break
            current=set(k&16383 for k in maps);max_union=max(max_union,len(before|current))
        indices.extend(selector);timelines.append(dict(ending=ending,language=language,ticks=ticks,back_scroll=back))
    assert max_union<=448,('credits text exceeds resident cache',max_union)
    assert len(pool.raw)<16384
    return dict(pool=pool,rows=row_pool,patches=patches,indices=indices,max_union=max_union,timelines=timelines,inputs=inputs,remaps=remaps,reflows=reflows)
def generate():
    out=ROOT/'out/native-credits';out.mkdir(exist_ok=True)
    pin=json.loads((ROOT/'port/upstream/gba-credits.json').read_text())
    for p,h in pin['inputs'].items():assert sha(ROOT/p)==h,p
    target=ROOT/'src/native_credits_data.c';previous=out/'assets.json'
    if previous.exists()and target.exists():
        old=json.loads(previous.read_text())
        if old.get('bitplane_roundtrip')and old.get('c_sha256')==sha(target)and all((ROOT/p).exists()and sha(ROOT/p)==h for p,h in old['inputs'].items()):
            print('Credits: unchanged verified resources');return old
    source=(ROOT/'port/upstream/gba-creditsdb.c.txt').read_text();rows=programs(out,source)
    arrays={}
    for p in [*sorted((ROOT/'src').glob('data_converted_part*.c')),ROOT/'src/native_dialogue_data.c']:
        data=p.read_text()
        for name,body in re.findall(r'const (?:unsigned char|uint8_t) (\w+)\[\d*\](?:[^=]*?)=\s*\{(.*?)\};',data,re.S):
            arrays[name]=bytes(int(v,0)for v in re.findall(r'0x[\da-fA-F]+|\b\d+\b',body))
    plans=text_plans(rows,arrays,out);body='/* Generated full credits resources; source pins in out/native-credits/assets.json. */\n#include "native_credits.h"\n';images=[];reports=[]
    def array(name,ctype,values,align=0):
        attrs=[]
        if align:attrs.append('aligned('+str(align)+')')
        if name.endswith('_map'):attrs.append('section(".credits.maps")')
        return 'static const '+ctype+' '+name+'['+str(len(values))+']'+(' __attribute__(('+','.join(attrs)+'))'if attrs else'')+'={'+','.join(map(str,values))+'};\n'
    for id in range(20):
        path=ROOT/'res/credits'/f'ill{id:02}.png'
        if not path.exists():images.append('{0,0,0,0,0}');continue
        im=Image.open(path);assert im.mode=='P'and im.size==(160,240)
        used=sorted(set(im.getdata()));assert len(used)<=15
        remap={v:i+1 for i,v in enumerate(used)};pal=im.getpalette();colors=[0]+[(pal[v*3]>>3)|((pal[v*3+1]>>3)<<5)|((pal[v*3+2]>>3)<<10)for v in used];colors+=[0]*(16-len(colors))
        pool=Pairs(4);tilemap=[]
        for y in range(30):
            for x in range(20):
                raw=bytes(remap[v]for v in im.crop((x*8,y*8,x*8+8,y*8+8)).getdata());doubled=bytes(v for v in raw for _ in range(2));key=pool.tile(doubled);tilemap.append(((key&16383)*2)|(key&49152)|(2<<10))
                canonical=pool.raw[key&16383];restored=flip(canonical,bool(key&16384),bool(key&32768));assert restored==doubled
        data=b''.join(pool.packed);assert len(data)<=28672;packed=lz(data);name='ill'+str(id)
        body+=array(name+'_data','uint8_t',packed)+array(name+'_map','uint16_t',tilemap)+array(name+'_pal','uint16_t',colors,32)
        images.append('{'+name+'_data,'+name+'_map,'+name+'_pal,'+str(len(packed))+','+str(len(data))+'}')
        reports.append(dict(id=id,tile_bytes=len(data),packed_bytes=len(packed),source_sha256=sha(path),opaque_source_pixels=38400));plans['inputs'].append(str(path.relative_to(ROOT)))
    stage_source=re.sub(r'/\*.*?\*/|//[^\n]*','',(ROOT/'src/db/stagedb.c').read_text(),flags=re.S)
    stages=re.findall(r'\{\s*PXM_(\w+)\s*,\s*PXE_\w+\s*,\s*(?:NULL|&\w+)\s*,\s*(\d+)\s*,',stage_source)
    tile_source=re.sub(r'/\*.*?\*/|//[^\n]*','',(ROOT/'src/tileset.c').read_text(),flags=re.S)
    tiles=[None]+re.findall(r'\{\s*\d+\s*,\s*(UFTC_\w+)\s*,\s*(PAL_\w+)\s*,',tile_source)
    stage_images=[];stage_reports=[];stage_ids=[74,75,76,77,78,89,93];infirmary_report=None
    for id in stage_ids:
        name,ts=stages[id];texture,palette=tiles[int(ts)];data=decode_slz(arrays['PXM_'+name]);w,h=struct.unpack_from('<HH',data,4)
        assert w*h+8<=18008-4096,('credits map overlaps LZ history',id,w,h)
        pool=Pairs(4);tilemap=[];source_tiles=arrays[texture];base=[[0]*160 for _ in range(240)]
        colors=struct.unpack('<16H',arrays[palette][:32]);assert all(c<32768 for c in colors)
        for y in range(30):
            for x in range(20):
                bx=(x+20)//2;by=y//2;block=data[8+by*w+bx]if bx<w and by<h else 0
                tile=block*4+((x+20)&1)+(y&1)*2;part=source_tiles[tile*32:tile*32+32];assert len(part)==32,(id,block,tile)
                raw=bytes(decode(part,8))
                for yy in range(8):base[y*8+yy][x*8:x*8+8]=raw[yy*8:yy*8+8]
                doubled=bytes(v for v in raw for _ in range(2));key=pool.tile(doubled)
                tilemap.append((key&16383)*2|(key&49152)|(2<<10))
        if id==74:
            tilemap,patch,palettes,infirmary_report=infirmary(pool,base,colors)
            body+=array('infirmary_map','uint16_t',patch).replace('static const uint16_t infirmary_map','const uint16_t cs_credit_infirmary_map')
            body+=array('infirmary_pal','uint16_t',palettes,32).replace('static const uint16_t infirmary_pal','const uint16_t cs_credit_infirmary_pal')
            body+='const uint8_t cs_credit_infirmary_pal_count='+str(infirmary_report['palette_banks'])+';\n'
        gfx=b''.join(pool.packed);assert len(gfx)<=28672,(id,len(gfx));packed=lz(gfx);symbol='stage'+str(id)
        body+=array(symbol+'_data','uint8_t',packed)+array(symbol+'_map','uint16_t',tilemap)+array(symbol+'_pal','uint16_t',colors,32)
        stage_images.append('{'+symbol+'_data,'+symbol+'_map,'+symbol+'_pal,'+str(len(packed))+','+str(len(gfx))+'}')
        stage_reports.append(dict(stage=id,map=name,tileset=texture,tile_bytes=len(gfx),packed_bytes=len(packed),map_bytes=w*h,history_start=18008-4096))
    body+='const uint8_t cs_credit_stage_ids[7]={'+','.join(map(str,stage_ids))+'};\n'
    body+='const CSCreditImage cs_credit_stages[7]={'+','.join(stage_images)+'};\n'
    text=bytearray();offsets=[0]
    for p in plans['pool'].packed:text.extend(rle(p));offsets.append(len(text))
    body+=array('text_data','uint8_t',text).replace('static const uint8_t text_data','const uint8_t cs_credit_text_data')
    body+=array('text_offsets','uint32_t',offsets).replace('static const uint32_t text_offsets','const uint32_t cs_credit_text_offsets')
    body+='const CSCreditImage cs_credit_images[20]={'+','.join(images)+'};\n'
    body+='const CSCreditCommand cs_credit_commands[]={'+','.join('{'+str(r['a'])+','+str(r['b'])+','+str(r['cmd'])+'}'for r in rows)+'};\n'
    body+='const uint16_t cs_credit_command_count='+str(len(rows))+';\n'
    body+=array('indices','uint16_t',plans['indices']).replace('static const uint16_t indices','const uint16_t cs_credit_text_indices')
    row_data=bytearray();row_offsets=[0]
    for row in plans['rows']:row_data.extend(rle(struct.pack('<32H',*row)));row_offsets.append(len(row_data))
    assert len(row_data)<65536
    body+=array('row_data','uint8_t',row_data).replace('static const uint8_t row_data','const uint8_t cs_credit_row_data')
    body+=array('row_offsets','uint16_t',row_offsets).replace('static const uint16_t row_offsets','const uint16_t cs_credit_row_offsets')
    body+='const CSCreditPatch cs_credit_patches[]={'+','.join('{'+','.join(map(str,p))+'}'for p in plans['patches'])+'};\n'
    target=ROOT/'src/native_credits_data.c'
    if not target.exists()or target.read_text()!=body:target.write_text(body)
    paths=plans['inputs']+list(pin['inputs'])+['res/npc.tbl','res/sprite/bed.png','res/sprite/balrog_medic.png','res/Stage/e_Maze.pxe','port/upstream/gba-credits.json','src/native_credits.h','tools/native/convert_credits_assets.py','tools/native/convert_sprite_assets.py','tools/native/audit_stage_assets.py','src/native_dialogue_data.c','src/db/stagedb.c','src/tileset.c']+[str(p.relative_to(ROOT))for p in (ROOT/'src').glob('data_converted_part*.c')]
    report=dict(status='passed-resources-not-game-qualified',bitplane_roundtrip=True,image_codec='lz4k-18',row_packed_bytes=len(row_data),row_offset_bytes=len(row_offsets)*2,viewport_reflows=plans['reflows'],images=reports,stages=stage_reports,text_pairs=len(plans['pool'].raw),text_rows=len(plans['rows']),patches=len(plans['patches']),max_old_new_resident_pairs=plans['max_union'],commands=len(rows),timelines=plans['timelines'],remaps=plans['remaps'],c_sha256=sha(target),inputs={p:sha(ROOT/p)for p in sorted(set(paths))})
    report['infirmary']=infirmary_report
    (out/'assets.json').write_text(json.dumps(report,indent=2)+'\n');print('Credits:',len(reports),'images,',len(rows),'commands,',plans['max_union'],'peak text pairs of448')
    return report
if __name__=='__main__':generate()
