"""Restrict an explicitly English binary to its two reachable credits paths."""
import re,struct,hashlib
from convert_credits_assets import unrle,rle


def compact(body,runtime,system_source):
    assert re.search(r'char LANGUAGE\[\]\s*=\s*"EN\\0\\0";',system_source),'English-only resource packing needs an English build'
    original_bytes=0;new_bytes=0
    def array(name):
        return [int(v)for v in re.findall(r'\d+',re.search(r'\b'+name+r'\[\d*\][^=]*=\{(.*?)\};',body,re.S)[1])]
    indices=array('cs_credit_text_indices');assert len(indices)%8==0;count=len(indices)//8
    selected=indices[:count]+indices[4*count:5*count]
    flat=array('cs_credit_patches');patches=list(zip(flat[::3],flat[1::3],flat[2::3]))
    live_patches=sorted({0,*selected});patch_ids={old:new for new,old in enumerate(live_patches)}
    live_rows=sorted({0,*[row for key in live_patches for row in patches[key][:2]]})
    row_ids={old:new for new,old in enumerate(live_rows)}
    row_data=bytes(array('cs_credit_row_data'));row_offsets=array('cs_credit_row_offsets')
    raw_rows={key:struct.unpack('<32H',unrle(row_data[row_offsets[key]:row_offsets[key+1]]))for key in live_rows}
    live_tiles=sorted({0,*[word&16383 for row in raw_rows.values()for word in row]})
    tile_ids={old:new for new,old in enumerate(live_tiles)}
    text_data=bytes(array('cs_credit_text_data'));text_offsets=array('cs_credit_text_offsets')
    def replace(name,typ,values,width):
        nonlocal body,original_bytes,new_bytes
        old=array(name);original_bytes+=len(old)*width;new_bytes+=len(values)*width
        declaration='const '+typ+' '+name+'['+str(len(values))+']={'+','.join(map(str,values))+'};'
        body,n=re.subn(r'const '+typ+' '+name+r'\[\d*\][^=]*=\{.*?\};',lambda _:declaration,body,flags=re.S);assert n==1,name
    new_text=bytearray();new_offsets=[0]
    for key in live_tiles:
        new_text.extend(text_data[text_offsets[key]:text_offsets[key+1]]);new_offsets.append(len(new_text))
    new_row_data=bytearray();new_row_offsets=[0]
    for key in live_rows:
        remapped=[tile_ids[word&16383]|(word&49152)for word in raw_rows[key]]
        # Independent semantic replay: every retained palette/flip bit and
        # rendered tile still maps to its original source.
        assert all(live_tiles[word&16383]==old&16383 and word&49152==old&49152
                   for word,old in zip(remapped,raw_rows[key]))
        new_row_data.extend(rle(struct.pack('<32H',*remapped)));new_row_offsets.append(len(new_row_data))
    new_patches=[(row_ids[patches[key][0]],row_ids[patches[key][1]],patches[key][2])for key in live_patches]
    original_bytes+=len(patches)*6;new_bytes+=len(new_patches)*6
    declaration='const CSCreditPatch cs_credit_patches[]={'+','.join('{'+','.join(map(str,row))+'}'for row in new_patches)+'};'
    body,n=re.subn(r'const CSCreditPatch cs_credit_patches\[\]\s*=\{.*?\};',lambda _:declaration,body,flags=re.S);assert n==1
    replace('cs_credit_text_indices','uint16_t',[patch_ids[key]for key in selected],2)
    replace('cs_credit_row_data','uint8_t',new_row_data,1);replace('cs_credit_row_offsets','uint16_t',new_row_offsets,2)
    replace('cs_credit_text_data','uint8_t',new_text,1);replace('cs_credit_text_offsets','uint32_t',new_offsets,4)
    old='s.selector=system_get_flag(2000)?4:0;';assert runtime.count(old)==1
    runtime=runtime.replace(old,'s.selector=system_get_flag(2000)?1:0;')
    old=' if(cfg_language>=LANG_JA&&cfg_language<=LANG_KO)s.selector+=1+cfg_language-LANG_JA;'
    assert runtime.count(old)==1;runtime=runtime.replace(old,' /* English build: both ending paths, no runtime language selector. */')
    result=dict(language='EN',other_locales='Retained in source; separate localized builds require the full tables.',
                retained_endings=2,retained_tiles=len(live_tiles),retained_rows=len(live_rows),retained_patches=len(live_patches),
                saved_bytes=original_bytes-new_bytes,system_source_sha256=hashlib.sha256(system_source.encode()).hexdigest(),
                interpretation='Only tables unreachable under the explicit English build language are removed.')
    return body,runtime,result
