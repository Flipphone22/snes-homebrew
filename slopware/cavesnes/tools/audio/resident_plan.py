"""Resident song spans refer to existing packed ROM literals, never raw copies."""
import hashlib,struct

def config_addresses(apu):
    s=apu['symbols']
    return ([s['GameFXPeriod']]+[s['GameFXRing']+i for i in range(0,8,2)]+
            [s['GameFastPitch']]+[s['GameAllowedMask']+i for i in range(0,10,2)]+
            [s['HarnessMusicBurstBlocks'],s['HarnessBusEntry']+1]+
            [s['HarnessMusicRing']+i for i in range(0,18,2)]+
            [s['HarnessCopyBlocks'],s['HarnessMusicEnabled']])

def pack(image,record,apu,parts,pool,fills):
    lo,hi=record['cache_start'],record['cache_end']
    windows=[(0x200,0x340),(0x344,0x400),(0x1e00,lo),(hi,0xff00)]
    spans=[];covered=bytearray(65536)
    for kind,source,size,target in parts:
        for first,last in windows:
            begin=max(first,target);end=min(last,target+size)
            if begin>=end:continue
            at=source if kind else source+begin-target
            if end-begin==1:
                word=begin-1 if begin>first else begin
                spans.append((2,int.from_bytes(image[word:word+2],'little'),2,word))
            else:
                spans.append((kind,at,end-begin,begin))
            covered[begin:end]=bytes([1])*(end-begin)
            if kind and at not in fills:fills[at]=pool.add(bytes([at])*756)
    for first,last in windows:assert all(covered[first:last]),('resident image gap',record['name'],first,last)
    body=b''.join(bytes([kind])+source.to_bytes(3,'little')+struct.pack('<HH',size,target)
                  for kind,source,size,target in spans)
    pointer=pool.add(body)
    config=[]
    for address in config_addresses(apu):
        value=int.from_bytes(image[address:address+2],'little')
        if address==apu['symbols']['GameFXPeriod']:value&=255
        if address==apu['symbols']['GameFastPitch']:value=(value&255)|0xff00
        config.append(value)
    record['resident_plan']=dict(address=pointer,spans=len(spans),bytes=sum(n for _,_,n,_ in spans),
        descriptor_sha256=hashlib.sha256(body).hexdigest(),owned_windows=windows)
    return dict(pointer=pointer,count=len(spans),config=config,image=bytes(image))

def header(apu,songs,plans,fills,out,*,source_map=None):
    s=apu['symbols'];addresses=config_addresses(apu)
    allowed=set()
    for address in addresses:allowed.update([address,address+1])
    # Every per-song variation in the running kernel must be explicitly owned
    # by the config transaction. Unlisted code/data differences fail the build.
    base=plans[0]['image']
    for song,plan in zip(songs,plans):
        image=plan['image']
        auxiliary=apu.get('auxiliary_program')
        windows=[(0x400,0x1e00),(0xff00,0xffde)]
        if auxiliary:windows.append((auxiliary['start'],auxiliary['end']))
        fill=apu.get('zero_fill_program')
        if fill:windows.append((fill['guard_start'],fill['guard_end']))
        for first,last in windows:
            for address in range(first,last):
                assert image[address]==base[address]or address in allowed,('unowned per-song kernel byte',song['name'],hex(address))
    macros={'FLAG':s['stream_size'],'ECHO_STOP':s['GameEchoCountdown'],
            'ECHO_MARKER':s['GameEchoInitialized'],'MUSIC_ENABLE':s['HarnessMusicEnabled'],
            'ALLOWED':s['GameAllowedMask']}
    assert s['GameEchoPlayRequested']==s['GameEchoCountdown']+1
    assert s['GameEchoInitialized']==apu['low_end']-1 and s['GameEchoInitialized']<0x1e00
    assert s['stream_region']==s['stream_size']+1
    assert s['GameHoldInverse']==s['GameFastPitch']+1
    lines=['#ifndef CS_RESIDENT_PLAN_H','#define CS_RESIDENT_PLAN_H','#include <stdint.h>']
    lines+=['#define CS_RES_'+key+' '+str(value) for key,value in macros.items()]
    lines+=['#define CS_RES_CONFIG_COUNT '+str(len(addresses)),
            'static const uint16_t cs_res_config_addresses[]={'+','.join(map(str,addresses))+'};',
            'typedef struct {uint32_t plan;uint16_t count,start,end;uint8_t allowed,free_mask;uint16_t marker_word,config[CS_RES_CONFIG_COUNT];} cs_resident_song;',
            'static const cs_resident_song cs_res_songs[]={']
    for song,plan in zip(songs,plans):
        marker=1|(plan['image'][s['GameEchoInitialized']+1]<<8)
        values=[plan['pointer'],plan['count'],song['cache_start'],song['cache_end'],song['game_sfx_allowed_mask'],song['free_mask'],marker]
        lines.append('{'+','.join(map(str,values))+',{'+','.join(map(str,plan['config']))+'}},')
    lines+=['};','static const uint32_t cs_res_fill_sources[256]={'+','.join(str(fills.get(i,0))for i in range(256))+'};']
    lines+=['#define CS_AUDIO_VIRTUAL_SOURCES '+str(int(source_map is not None))]
    if source_map is not None:
        for part,address in enumerate(source_map['tables']):
            lines+=['#define CS_AUDIO_SOURCE_MAP_'+str(part)+' ((const uint8_t *)(uint32_t)'+str(address)+'UL)']
        lines+=['''static inline uint8_t cs_audio_source_byte(uint32_t source) {
 uint8_t bank=(uint8_t)(source>>16);uint16_t index;uint32_t pointer;
 if((bank&0xc0)==0x80)index=(uint16_t)((source&0x3fffffUL)>>7);
 else if((bank&0xf0)==0x10)index=(uint16_t)(((source&0xfffffUL)>>7)+32768UL);
 else return *(const uint8_t *)source;
 pointer=CS_AUDIO_SOURCE_MAP_0[index]|((uint32_t)CS_AUDIO_SOURCE_MAP_1[index]<<8)|((uint32_t)CS_AUDIO_SOURCE_MAP_2[index]<<16);
 return ((const uint8_t *)pointer)[(uint8_t)source&127];
}''']
    lines+=['#endif']
    (out/'resident_plan.h').write_text('\n'.join(lines)+'\n')
