"""Fixed-cost eight-byte credits fragments, preserving every rendered tile."""
from pathlib import Path
import hashlib,json,re
from convert_credits_assets import unrle

ROOT=Path(__file__).resolve().parents[2]
DECODER='''static void cs_packed_credit_text(uint16_t key,uint8_t *destination) {
 extern const uint16_t cs_credit_text_words[];
 uint16_t index=key<<2;
 uint16_t *to=(uint16_t *)(void *)destination;
 uint8_t i;
 for(i=0;i<4;++i) {
  const uint16_t *from=(const uint16_t *)(const void *)(cs_credit_text_data+cs_credit_text_words[index+i]);
  to[0]=from[0];to[1]=from[1];to[2]=from[2];to[3]=from[3];to+=4;
 }
}
'''


def generate(overlay,english_only=False):
    source=ROOT/'src/native_credits_data.c';body=source.read_text()
    runtime=(ROOT/'src/native_credits.c').read_text();english=None
    if english_only:
        from english_credit_tables import compact
        body,runtime,english=compact(body,runtime,(ROOT/'src/system.c').read_text())
    def array(name):return [int(v)for v in re.search(r'\b'+name+r'\[\d+\][^=]*=\{(.*?)\};',body,re.S)[1].split(',')if v.strip()]
    packed=bytes(array('cs_credit_text_data'));offsets=array('cs_credit_text_offsets')
    dictionary=bytearray();ids={};words=[];reference=bytearray()
    for first,last in zip(offsets,offsets[1:]):
        raw=unrle(packed[first:last]);assert len(raw)==32;reference.extend(raw)
        for at in range(0,32,8):
            fragment=raw[at:at+8]
            if fragment not in ids:ids[fragment]=len(dictionary);dictionary.extend(fragment)
            words.append(ids[fragment])
    assert len(dictionary)<65536 and len(words)<65536
    assert b''.join(dictionary[offset:offset+8]for offset in words)==reference
    def declaration(name,typ,data,alignment=''):
        return 'const '+typ+' '+name+'['+str(len(data))+']'+alignment+'={\n'+''.join(
            ' '+','.join(map(str,data[i:i+24]))+',\n'for i in range(0,len(data),24))+'};'
    body,n=re.subn(r'const uint8_t cs_credit_text_data\[\d+\][^=]*=\{.*?\};',
                  lambda _:declaration('cs_credit_text_data','uint8_t',dictionary,' __attribute__((aligned(2)))'),body,flags=re.S);assert n==1
    body,n=re.subn(r'const uint32_t cs_credit_text_offsets\[\d+\][^=]*=\{.*?\};',
                  lambda _:declaration('cs_credit_text_words','uint16_t',words),body,flags=re.S);assert n==1
    target=Path(overlay)/'native_credits_data.c';target.write_text(body)
    start=runtime.index('  uint16_t k=cache.key[slot];uint32_t start=cs_credit_text_offsets[k]')
    end=runtime.index('\n  ++s.chunk_count;++slot;',start)
    runtime=runtime[:start]+'  cs_packed_credit_text(cache.key[slot],s.io.bytes+s.chunk_count*32);'+runtime[end:]
    runtime=runtime.replace('static void prepare_chunk(void){',DECODER+'\nstatic void prepare_chunk(void){')
    (Path(overlay)/'native_credits.c').write_text(runtime)
    result=dict(raw_sprites_unchanged=True,tiles=len(offsets)-1,fragments=len(ids),dictionary_bytes=len(dictionary),
                index_bytes=len(words)*2,previous_bytes=len(packed)+len(offsets)*4,
                packed_bytes=len(dictionary)+len(words)*2,
                decoded_sha256=hashlib.sha256(reference).hexdigest(),
                source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                runtime_source_sha256=hashlib.sha256((ROOT/'src/native_credits.c').read_bytes()).hexdigest(),
                overlay_sha256=hashlib.sha256(target.read_bytes()).hexdigest(),
                runtime_overlay_sha256=hashlib.sha256((Path(overlay)/'native_credits.c').read_bytes()).hexdigest())
    result['saved_bytes']=result['previous_bytes']-result['packed_bytes']
    result['english_only']=english
    if english:result['saved_bytes']+=english['saved_bytes']
    (Path(overlay).parent/'packed-credit-text.json').write_text(json.dumps(result,indent=2)+'\n')
    (Path(overlay).parent/'credit-text-reference.bin').write_bytes(reference)
    print('Fixed credits fragments:',result['saved_bytes'],'bytes saved;',result['tiles'],'tiles exact',flush=True)
    return result


if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser();parser.add_argument('--overlay',type=Path,required=True)
    args=parser.parse_args();args.overlay.mkdir(parents=True,exist_ok=True);generate(args.overlay)
