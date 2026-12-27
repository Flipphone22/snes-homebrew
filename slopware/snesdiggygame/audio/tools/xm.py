"""Read original XM 1.04 data without modifying the research tree.

Based on the project's research/audio/audit_xm.py parser and the XM format
reference distributed with MilkyTracker. All pattern channels are retained.
"""
import hashlib, struct
from pathlib import Path

def read_xm(path):
    path=Path(path);b=path.read_bytes()
    def u16(p):return struct.unpack_from('<H',b,p)[0]
    def u32(p):return struct.unpack_from('<I',b,p)[0]
    def name(p,n):return b[p:p+n].split(b'\0')[0].decode('cp437').strip()
    def fail(message):raise ValueError(f'{path}: {message}')
    if b[:17]!=b'Extended Module: ' or u16(58)!=0x104:fail('expected XM 1.04')
    module=dict(source=str(path.resolve()),sha256=hashlib.sha256(b).hexdigest(),
        title=name(17,20),channels=u16(68),restart=u16(66),linear=bool(u16(74)&1),
        speed=u16(76),bpm=u16(78),orders=list(b[80:80+u16(64)]),patterns=[],instruments=[])
    channels=module['channels'];pos=60+u32(60)
    if not 1<=channels<=32:fail('invalid channel count')
    for pat in range(u16(70)):
        rows,size=u16(pos+5),u16(pos+7)
        if not 1<=rows<=256 or b[pos+4]:fail(f'pattern {pat}: invalid rows/packing')
        pos+=u32(pos);end=pos+size;events=[]
        for cell in range(rows*channels):
            event=[0]*5
            if size:
                if pos>=end:fail(f'pattern {pat}: truncated cell {cell}')
                tag=b[pos];pos+=1
                if tag&128:
                    for j in range(5):
                        if tag&(1<<j):
                            if pos>=end:fail(f'pattern {pat}: truncated field {j}')
                            event[j]=b[pos];pos+=1
                else:event=[tag,*b[pos:pos+4]];pos+=4
            events.append(event)
        if pos!=end:fail(f'pattern {pat}: bad packed length')
        module['patterns'].append([events[r*channels:(r+1)*channels] for r in range(rows)])
    for index in range(u16(72)):
        start=pos;header=u32(pos);count=u16(pos+27)
        inst=dict(name=name(pos+4,22),samples=[],note_map=[0]*96)
        if count:
            if header<243:fail(f'instrument {index+1}: short extended header')
            sh=u32(pos+29);inst['note_map']=list(b[pos+33:pos+129])
            for kind,offset,countpos,typepos,control in [('volume',129,225,233,227),('panning',177,226,234,230)]:
                n=b[pos+countpos]
                if n>12:fail(f'instrument {index+1}: too many envelope points')
                inst[kind+'_envelope']=dict(points=[list(struct.unpack_from('<HH',b,pos+offset+i*4)) for i in range(n)],
                    flags=b[pos+typepos],sustain=b[pos+control],loop_start=b[pos+control+1],loop_end=b[pos+control+2])
            inst['vibrato']=dict(zip(('type','sweep','depth','rate'),b[pos+235:pos+239]))
            inst['fadeout']=u16(pos+239)
        pos=start+header;headers=[]
        for j in range(count):
            length,loop_start,loop_length=struct.unpack_from('<III',b,pos);typ=b[pos+14]
            if typ&32:fail(f'instrument {index+1} sample {j}: stereo extension unsupported')
            width=2 if typ&16 else 1
            if length%width or loop_start%width or loop_length%width:fail('unaligned 16-bit sample')
            sample=dict(name=name(pos+18,22),length=length//width,bits=width*8,
                loop_start=loop_start//width,loop_length=loop_length//width,loop_type=typ&3,
                volume=b[pos+12],panning=b[pos+15],finetune=struct.unpack_from('b',b,pos+13)[0],
                relative_note=struct.unpack_from('b',b,pos+16)[0])
            if sample['loop_type'] and loop_start+loop_length>length:fail('loop outside sample')
            headers.append(sample);pos+=sh
        for sample in headers:
            width=sample['bits']//8;length=sample['length'];raw=b[pos:pos+length*width];pos+=len(raw)
            if len(raw)!=length*width:fail('truncated sample')
            accum=0;pcm=[];mod=1<<sample['bits']
            for delta in struct.unpack('<'+('h' if width==2 else 'b')*length,raw):
                accum=(accum+delta)%mod
                pcm.append((accum if accum<mod//2 else accum-mod)*(256 if width==1 else 1))
            sample['pcm']=pcm;inst['samples'].append(sample)
        if count and max(inst['note_map'])>=count:fail(f'instrument {index+1}: invalid note map')
        module['instruments'].append(inst)
    if pos!=len(b):fail(f'trailing or missing bytes ({pos} != {len(b)})')
    # XM permits unsaved empty patterns referenced after the last stored pattern.
    for _ in range(max(module['orders'],default=-1)+1-len(module['patterns'])):
        module['patterns'].append([[[0]*5 for _ in range(channels)] for _ in range(64)])
    return module
