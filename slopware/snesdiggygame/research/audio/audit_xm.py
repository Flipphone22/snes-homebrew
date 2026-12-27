"""Inspect XM 1.04 patterns and extract embedded delta-PCM samples for audition.

BRR sizes are estimates, not a conversion proof: round sample frame counts to
16, multiply by 9; no resampling, loop repair, pattern/driver/echo/SFX included.
"""
from pathlib import Path
import collections, hashlib, json, math, re, struct, wave
ROOT=Path(__file__).resolve().parent

def audit(path):
    b=path.read_bytes()
    assert b[:17]==b'Extended Module: ' and struct.unpack_from('<H',b,58)[0]==0x104
    u16=lambda p:struct.unpack_from('<H',b,p)[0]
    u32=lambda p:struct.unpack_from('<I',b,p)[0]
    name=lambda p,n:b[p:p+n].split(b'\0')[0].decode('cp437').strip()
    channels,patterns,instruments=u16(68),u16(70),u16(72)
    orders=list(b[80:80+u16(64)]);used_patterns=set(orders)
    pos=60+u32(60);used_channels=set();effects=collections.Counter();volfx=collections.Counter();used_instruments=set()
    notes_per_channel=collections.Counter();pattern_bytes=0
    for pat in range(patterns):
        rows,size=u16(pos+5),u16(pos+7);pos+=u32(pos);end=pos+size
        pattern_bytes+=size
        if size:
            for cell in range(rows*channels):
                tag=b[pos];pos+=1
                if tag&128:
                    event=[0]*5
                    for j in range(5):
                        if tag&(1<<j):event[j]=b[pos];pos+=1
                else:event=[tag,*b[pos:pos+4]];pos+=4
                note,inst,vol,fx,param=event
                if pat in used_patterns:
                    if 1<=note<=96:used_channels.add(cell%channels+1);notes_per_channel[cell%channels+1]+=1
                    if inst:used_instruments.add(inst)
                    if fx or param:effects[f'{fx:02X}']+=1
                    if vol>=0x60:volfx[f'{vol>>4:X}']+=1
            assert pos==end,(path,pat,pos,end)
        pos=end
    samples=[];instrument_meta=[]
    slug=re.sub('[^a-z0-9]+','-',path.stem.lower()).strip('-')
    dest=ROOT/'samples'/slug;dest.mkdir(parents=True,exist_ok=True)
    for ins in range(1,instruments+1):
        start=pos;header=u32(start);count=u16(start+27)
        meta=dict(index=ins,name=name(start+4,22),samples=count)
        if count:
            sh=u32(start+29)
            meta.update(volume_envelope_type=b[start+233],panning_envelope_type=b[start+234],
                        vibrato_type=b[start+235],vibrato_depth=b[start+237],vibrato_rate=b[start+238])
        pos+=header;headers=[]
        for j in range(count):
            length,loop_start,loop_length=struct.unpack_from('<III',b,pos)
            typ=b[pos+14];bits=16 if typ&16 else 8
            assert not typ&32,'Stereo extension not supported by this audit'
            fine=struct.unpack_from('b',b,pos+13)[0];relative=struct.unpack_from('b',b,pos+16)[0]
            headers.append(dict(instrument=ins,index=j+1,name=name(pos+18,22),bytes=length,
                frames=length//(bits//8),bits=bits,loop_type=typ&3,
                loop_start_frames=loop_start//(bits//8),loop_length_frames=loop_length//(bits//8),
                finetune=fine,relative_note=relative,volume=b[pos+12],panning=b[pos+15]))
            pos+=sh
        for s in headers:
            raw=b[pos:pos+s['bytes']];assert len(raw)==s['bytes'];pos+=len(raw)
            accum=0;pcm=bytearray();mod=1<<s['bits'];half=mod//2
            for delta in struct.unpack('<'+('h' if s['bits']==16 else 'b')*s['frames'],raw):
                accum=(accum+delta)%mod;value=accum if accum<half else accum-mod
                pcm.extend(struct.pack('<h',value*(256 if s['bits']==8 else 1)))
            s['c4_rate']=round(8363*2**(s['relative_note']/12+s['finetune']/1536))
            s['estimated_brr_bytes']=math.ceil(s['frames']/16)*9
            s['loop_aligned_16']=not s['loop_type'] or (s['loop_start_frames']%16==0 and s['loop_length_frames']%16==0)
            out=dest/f"{ins:02d}-{s['index']:02d}.wav"
            if s['frames']:
                with wave.open(str(out),'wb') as w:
                    w.setnchannels(1);w.setsampwidth(2);w.setframerate(s['c4_rate']);w.writeframes(pcm)
                s['wav']=out.relative_to(ROOT).as_posix()
            samples.append(s)
        instrument_meta.append(meta)
    assert pos==len(b),(path,pos,len(b))
    result=dict(file=path.relative_to(ROOT).as_posix(),sha256=hashlib.sha256(b).hexdigest(),title=name(17,20),
        tracker=name(38,20),channels=channels,note_channels=sorted(used_channels),notes_per_channel=notes_per_channel,
        patterns=patterns,orders=orders,packed_pattern_bytes=pattern_bytes,instruments=instrument_meta,
        used_instruments=sorted(used_instruments),effects=dict(effects),volume_effects=dict(volfx),
        speed=u16(76),bpm=u16(78),samples=samples,
        estimated_brr_bytes=sum(s['estimated_brr_bytes'] for s in samples),
        estimated_used_instrument_brr_bytes=sum(s['estimated_brr_bytes'] for s in samples if s['instrument'] in used_instruments))
    (dest/'sample-metadata.json').write_text(json.dumps(result,indent=2)+'\n')
    return result

if __name__=='__main__':
    results=[]
    for p in (ROOT/'sources').rglob('*.xm'):
        r=audit(p);results.append(r)
        print(p.stem,'declared',r['channels'],'note channels',r['note_channels'],'BRR estimate',r['estimated_brr_bytes'],
              'patterns',r['packed_pattern_bytes'],'effects',r['effects'],flush=True)
    (ROOT/'module-audit.json').write_text(json.dumps(results,indent=2)+'\n')
