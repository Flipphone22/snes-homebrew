"""Experimental fixed-access Core assets. Ordinary OBJ graphics stay raw."""
from pathlib import Path
import hashlib,json,re,struct
ROOT=Path(__file__).resolve().parents[2]

PIXEL_DECODER='''static void cs_core_copy_tile(uint8_t *destination,uint16_t tile) {
 extern const uint16_t cs_core_strip_words[];
 uint16_t index=tile<<2;
 uint16_t *to=(uint16_t *)(void *)destination;
 uint8_t i;
 for(i=0;i<4;++i) {
  const uint16_t *from=(const uint16_t *)(const void *)(cs_core_pixels+((uint32_t)cs_core_strip_words[index+i]<<3));
  to[0]=from[0];to[1]=from[1];to[8]=from[2];to[9]=from[3];to+=2;
 }
}
'''


def generate(overlay):
    overlay=Path(overlay);source=ROOT/'src/native_core_data.c';body=source.read_text()
    original=body;added=[];saved=0
    def array(name):
        return [int(v)for v in re.findall(r'-?\d+',re.search(r'\b'+name+r'\[\d+\]=\{(.*?)\};',original,re.S)[1])]
    def declaration(name,typ,values):
        return 'const '+typ+' '+name+'['+str(len(values))+'] __attribute__((aligned(2)))={\n'+''.join(
            ' '+','.join(map(str,values[i:i+24]))+',\n'for i in range(0,len(values),24))+'};\n'
    def replace(name,oldtype,newtype,values):
        nonlocal body,saved
        saved+=len(array(name))*(2 if oldtype=='uint16_t'else 1)-len(values)*(2 if newtype=='uint16_t'else 1)
        body,n=re.subn(r'const '+oldtype+' '+name+r'\[\d+\]=\{.*?\};',lambda _:declaration(name,newtype,values),body,flags=re.S);assert n==1,name
    def add(name,typ,values):
        nonlocal saved
        body=declaration(name,typ,values);added.append(body)
        saved-=len(values)*(2 if typ=='uint16_t'else 1)
    pixels=bytes(array('cs_core_pixels'));dictionary=bytearray();ids={};words=[]
    for at in range(0,len(pixels),32):
        tile=pixels[at:at+32]
        for y in range(0,8,2):
            fragment=tile[y*2:y*2+4]+tile[16+y*2:20+y*2]
            if fragment not in ids:ids[fragment]=len(dictionary)//8;dictionary.extend(fragment)
            words.append(ids[fragment])
    assert len(words)<65536 and len(ids)<65536
    for tile in range(len(pixels)//32):
        decoded=bytearray(32)
        for strip in range(4):
            first=words[tile*4+strip]*8;fragment=dictionary[first:first+8]
            decoded[strip*4:strip*4+4]=fragment[:4];decoded[16+strip*4:20+strip*4]=fragment[4:]
        assert decoded==pixels[tile*32:tile*32+32]
    replace('cs_core_pixels','uint8_t','uint8_t',dictionary);add('cs_core_strip_words','uint16_t',words)
    groups=array('cs_core_map_groups');high=bytes(v>>8 for v in groups);high_ids={};high_data=bytearray();high_refs=[]
    for at in range(0,len(high),8):
        block=high[at:at+8].ljust(8,b'\0')
        if block not in high_ids:high_ids[block]=len(high_data)//8;high_data.extend(block)
        high_refs.append(high_ids[block])
    for i,value in enumerate(groups):assert (value&255)+(high_data[high_refs[i>>3]*8+(i&7)]<<8)==value
    replace('cs_core_map_groups','uint16_t','uint8_t',[v&255 for v in groups])
    add('cs_core_group_high_refs','uint16_t',high_refs);add('cs_core_group_high_data','uint8_t',high_data)
    map_words=array('cs_core_map_words');word_high=bytes(value>>8 for value in map_words)
    word_ids={};word_data=bytearray();word_refs=[]
    for at in range(0,len(word_high),4):
        block=word_high[at:at+4].ljust(4,b'\0')
        if block not in word_ids:word_ids[block]=len(word_data)//4;word_data.extend(block)
        word_refs.append(word_ids[block])
    for i,value in enumerate(map_words):assert (value&255)+(word_data[word_refs[i>>2]*4+(i&3)]<<8)==value
    replace('cs_core_map_words','uint16_t','uint8_t',[value&255 for value in map_words])
    add('cs_core_word_high_refs','uint16_t',word_refs);add('cs_core_word_high_data','uint8_t',word_data)
    offsets=[lo+(hi<<16)for lo,hi in zip(array('cs_core_row_offsets'),array('cs_core_row_banks'))]
    bases=offsets[::4];relative=[value-bases[i>>2]for i,value in enumerate(offsets)];assert max(relative)<256
    banks=[value>>16 for value in bases];packed_banks=[sum(v<<(2*i)for i,v in enumerate(banks[at:at+4]))for at in range(0,len(banks),4)]
    for i,value in enumerate(offsets):
        g=i>>2;assert (bases[g]&65535)+(((packed_banks[g>>2]>>((g&3)*2))&3)<<16)+relative[i]==value
    replace('cs_core_row_offsets','uint16_t','uint16_t',[v&65535 for v in bases])
    replace('cs_core_row_banks','uint8_t','uint8_t',packed_banks);add('cs_core_row_relative','uint8_t',relative)
    for name in ['cs_core_xclass','cs_core_yclass']:
        raw=bytes(array(name));patterns=bytearray();indices=[];lookup={}
        for at in range(0,len(raw),32):
            block=raw[at:at+32]
            if block not in lookup:lookup[block]=len(patterns)//32;patterns.extend(block)
            indices.append(lookup[block])
        assert bytes(patterns[indices[i>>5]*32+(i&31)]for i in range(len(raw)))==raw
        replace(name,'uint8_t','uint8_t',indices);add(name+'_patterns','uint8_t',patterns)
    poses=[(list(map(int,a.split(','))),list(map(int,b.split(','))))for a,b in re.findall(r'\{\{([\d,]+)\},\{([-\d,]+)\}\}',original)]
    assert len(poses)==2956
    xs=[];ys=[];xids={};yids={};packed_poses=[]
    for rows,xy in poses:
        assert all(v%26==0 for v in rows)
        x=tuple(xy[::2]);y=tuple(xy[1::2])
        if x not in xids:xids[x]=len(xs);xs.extend(x)
        if y not in yids:yids[y]=len(ys);ys.extend(y)
        packed_poses.append(([v//26 for v in rows],xids[x],yids[y]))
    for (rows,xy),(scaled,x,y)in zip(poses,packed_poses):
        assert [v*26 for v in scaled]==rows
        assert [v for pair in zip(xs[x:x+4],ys[y:y+4])for v in pair]==xy
    pose_body='const CSCorePose cs_core_poses['+str(len(poses))+']={\n'+''.join(
        '{{'+','.join(map(str,rows))+'},'+str(x)+','+str(y)+'},\n'for rows,x,y in packed_poses)+'};'
    body,n=re.subn(r'const CSCorePose cs_core_poses\[\d+\]=\{.*?\};',lambda _:pose_body,body,flags=re.S);assert n==1
    saved+=len(poses)*12;add('cs_core_xvectors','int8_t',xs);add('cs_core_yvectors','int8_t',ys)
    body+='\n'+''.join(added);(overlay/'native_core_data.c').write_text(body)
    header=(ROOT/'src/native_core_data.h').read_text().replace('uint32_t rows[4];int8_t xy[8];','uint16_t rows[4];uint16_t xid,yid;')
    header=header.replace('extern const uint16_t cs_core_map_groups[],cs_core_map_words[];','extern const uint8_t cs_core_map_groups[],cs_core_map_words[];')
    extra='''extern const uint16_t cs_core_strip_words[],cs_core_group_high_refs[],cs_core_word_high_refs[];
extern const uint8_t cs_core_group_high_data[],cs_core_word_high_data[],cs_core_row_relative[],cs_core_xclass_patterns[],cs_core_yclass_patterns[];
extern const int8_t cs_core_xvectors[],cs_core_yvectors[];
'''
    header=header.replace('#define CS_CORE_STATIC_TILES',extra+'#define CS_CORE_STATIC_TILES');(overlay/'native_core_data.h').write_text(header)
    renderer=(ROOT/'src/native_core.c').read_text().replace('#define cache (cs_modal_work.core)',PIXEL_DECODER+'\n#define cache (cs_modal_work.core)')
    renderer=renderer.replace('p->xy[n*2+1]','cs_core_yvectors[p->yid+n]').replace('p->xy[n*2]','cs_core_xvectors[p->xid+n]')
    renderer=renderer.replace('p->rows[next_variant]+y','(uint32_t)p->rows[next_variant]*26+y').replace('old->rows[cs_core_visible_variant]+y','(uint32_t)old->rows[cs_core_visible_variant]*26+y')
    for axis,frac in [('x','fx'),('y','fy')]:
        renderer=renderer.replace('cs_core_'+axis+'class[(uint16_t)phase*32+'+frac+']',
            'cs_core_'+axis+'class_patterns[(uint16_t)cs_core_'+axis+'class[phase]*32+'+frac+']')
    for old,new in [
        ('memcpy((uint8_t*)map_buffer_bg2+i*32,cs_core_pixels+((uint32_t)cache.key[at+i]<<5),32);','cs_core_copy_tile((uint8_t*)map_buffer_bg2+i*32,cache.key[at+i]);'),
        ('memcpy((uint8_t*)map_buffer_bg2+i*32,cs_core_pixels+((uint32_t)(at+i)<<5),32);','cs_core_copy_tile((uint8_t*)map_buffer_bg2+i*32,at+i);')]:
        assert renderer.count(old)==1;renderer=renderer.replace(old,new)
    (overlay/'native_core.c').write_text(renderer)
    decoder=(ROOT/'src/native_core_rows.c').read_text()
    decoder=decoder.replace(' uint16_t group=cs_core_map_groups[(uint16_t)(index>>2)];',
        ' uint16_t i=(uint16_t)(index>>2);\n uint16_t group=cs_core_map_groups[i]|((uint16_t)cs_core_group_high_data[(cs_core_group_high_refs[i>>3]<<3)+(i&7)]<<8);')
    decoder=decoder.replace(' return cs_core_map_words[(uint16_t)(group<<2)|((uint8_t)index&3)];',
        ' uint8_t part=(uint8_t)index&3;\n return cs_core_map_words[(uint16_t)(group<<2)|part]|((uint16_t)cs_core_word_high_data[(cs_core_word_high_refs[group]<<2)+part]<<8);')
    decoder=decoder.replace(' uint32_t offset=cs_core_row_offsets[row]|((uint32_t)cs_core_row_banks[row]<<16);',
        ' uint16_t g=row>>2;\n uint8_t bank=(cs_core_row_banks[g>>2]>>((g&3)*2))&3;\n uint32_t offset=(cs_core_row_offsets[g]|((uint32_t)bank<<16))+cs_core_row_relative[row];')
    (overlay/'native_core_rows.c').write_text(decoder)
    (overlay.parent/'core-pixel-reference.bin').write_bytes(pixels)
    (overlay.parent/'core-pose-reference.bin').write_bytes(b''.join(struct.pack('<4I8b',*rows,*xy)for rows,xy in poses))
    report=dict(saved_data_bytes=saved,atlas_tiles=len(pixels)//32,atlas_fragments=len(ids),
                original_pixels_sha256=hashlib.sha256(pixels).hexdigest(),poses=len(poses),
                raw_obj_unchanged=True,status='host-layout-proved; runtime-cost-not-yet-qualified',
                inputs={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest()for name in
                        ['src/native_core.c','src/native_core_rows.c','src/native_core_data.c','src/native_core_data.h','tools/native/pack_core_data.py']})
    (overlay.parent/'packed-core-data.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Fixed-access Core data:',saved,'data bytes saved; ordinary OBJ unchanged',flush=True)
    return report


if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser();p.add_argument('--overlay',type=Path,required=True);a=p.parse_args()
    a.overlay.mkdir(parents=True,exist_ok=True);generate(a.overlay)
