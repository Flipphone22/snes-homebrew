"""Deterministic predictive BRR encoder, with exact forward-loop unrolling.

Loops are repeated to the next common multiple of 16 samples, never padded
with silence or retuned. A prefix ending mid-block borrows samples from the
loop; the repeated loop is rotated by that amount to preserve continuity.
"""
import math

def prepare(sample):
    pcm=list(sample['pcm']);loop=sample['loop_type'] if sample['loop_length'] else 0
    if loop not in (0,1):raise ValueError('ping-pong BRR preparation is not implemented')
    if not pcm:return [],None,{'original_frames':0,'prepared_frames':0}
    if loop:
        start=sample['loop_start'];length=sample['loop_length']
        cycle=pcm[start:start+length]
        prefix=pcm[:start];borrow=(-len(prefix))%16
        prefix += [cycle[i%length] for i in range(borrow)]
        repetitions=16//math.gcd(length,16)
        rotated=[cycle[(borrow+i)%length] for i in range(length*repetitions)]
        prepared=prefix+rotated;loop_offset=len(prefix)
    else:
        prepared=pcm+[0]*((-len(pcm))%16);loop_offset=None
    return prepared,loop_offset,{'original_frames':len(pcm),'prepared_frames':len(prepared),
        'loop_frame':loop_offset,'tuning_ratio':1.0,'method':'exact cycle repetition, no resampling'}

def encode_filter_zero(pcm,loop_offset):
    if len(pcm)%16:raise ValueError('BRR input must be block aligned')
    out=bytearray()
    for start in range(0,len(pcm),16):
        source=pcm[start:start+16];best=None
        for shift in range(13):
            step=1<<shift
            values=[max(-8,min(7,round(x/step))) for x in source]
            error=sum((x-(((v<<shift)>>1)*2))**2 for x,v in zip(source,values))
            if best is None or error<best[0]:best=(error,shift,values)
        _,shift,values=best
        final=start+16==len(pcm)
        out.append((shift<<4)|(1 if final else 0)|(2 if loop_offset is not None else 0))
        out.extend(((values[i]&15)<<4)|(values[i+1]&15) for i in range(0,16,2))
    return bytes(out),None if loop_offset is None else loop_offset//16*9

def predictor(kind,p1,p2):
    if kind==0:return 0
    if kind==1:return (p1>>1)+((-p1)>>5)
    half=p2>>1
    if kind==2:return p1-half+(half>>4)+((-3*p1)>>6)
    return p1-half+((-13*p1)>>7)+((3*half)>>4)

def reconstruct(nibble,shift,kind,p1,p2):
    value=(nibble<<shift)>>1 if shift<=12 else (-2048 if nibble<0 else 0)
    value+=predictor(kind,p1,p2)
    value=max(-32768,min(32767,value))
    return ((value*2+32768)&65535)-32768

def decode(data,history=(0,0)):
    if len(data)%9:raise ValueError('BRR block length')
    p1,p2=history;out=[]
    for offset in range(0,len(data),9):
        header=data[offset];shift=header>>4;kind=(header>>2)&3
        for packed in data[offset+1:offset+9]:
            for nibble in (packed>>4,packed&15):
                value=reconstruct(nibble if nibble<8 else nibble-16,shift,kind,p1,p2)
                out.append(value);p2,p1=p1,value
    return out

def encode(pcm,loop_offset,filters=(0,1,2,3)):
    if len(pcm)%16:raise ValueError('BRR input must be block aligned')
    if loop_offset is not None and (loop_offset%16 or not 0<=loop_offset<len(pcm)):
        raise ValueError('invalid BRR loop')
    out=bytearray();p1=p2=0
    for start in range(0,len(pcm),16):
        source=pcm[start:start+16];best=None
        # Filter zero at loop entry removes dependence on the previous loop's
        # final two samples. The first and every subsequent loop decode alike.
        allowed=(0,) if start==0 or start==loop_offset else filters
        for kind in allowed:
            for shift in range(13):
                h1,h2=p1,p2;values=[];error=0;step=1<<shift
                for target in source:
                    pred=predictor(kind,h1,h2)
                    q=max(-8,min(7,round((target-2*pred)/step)))
                    value=reconstruct(q,shift,kind,h1,h2)
                    error+=(target-value)**2
                    if abs(value)>30720:error+=10**12  # avoid Gaussian overflow territory
                    values.append(q);h2,h1=h1,value
                if best is None or error<best[0]:best=(error,shift,kind,values,h1,h2)
        _,shift,kind,values,p1,p2=best
        out.append((shift<<4)|(kind<<2)|(1 if start+16==len(pcm) else 0)|(2 if loop_offset is not None else 0))
        out.extend(((values[i]&15)<<4)|(values[i+1]&15) for i in range(0,16,2))
    return bytes(out),None if loop_offset is None else loop_offset//16*9
