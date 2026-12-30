"""Execute the assembled fork in an independent SPC core and compare fixtures.

The reference offset/keymap fixtures express the expected musical result as
ordinary notes/samples; they do not call the implementation being tested.
"""
from pathlib import Path
import array
import json
import math
import struct
import subprocess
import hashlib
import csv

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'out/audio-tests'
CONVERTER=ROOT/'tools/smconv-faithful/smconv'
BASE=json.loads((ROOT/'out/audio-driver/driver.json').read_text())['module_base']


def write_it(path, pcm, *, effects=None, mix=128, mapping=None, channel=1, stereo=False, instrument=1, fadeout=0, muted=False, reverse_events=False, extra_note=False, tempo=125, second_pcm=None, sample_map=None, right_pcm=None, sample_pan=0):
    effects=effects or [(60,0,0)]
    header=bytearray(192)
    header[:4]=b'IMPM'
    sample_data=[pcm]+([second_pcm] if second_pcm is not None else [])
    struct.pack_into('<4H',header,32,2,1,len(sample_data),1)
    struct.pack_into('<4H',header,40,0x5133,0x214,0x2d,0)
    header[48:54]=bytes([128,mix,6,tempo,128,0])
    header[64:128]=bytes([32]*64)
    if muted:header[64+channel-1]=160
    header[128:192]=bytes([64]*64)
    ins=bytearray(550);ins[:4]=b'IMPI';ins[24]=128;ins[25]=128
    struct.pack_into('<H',ins,20,fadeout)
    for n in range(120): ins[64+2*n:66+2*n]=bytes([(mapping(n) if mapping else n),sample_map(n) if sample_map else 1])
    pattern=bytearray()
    for effect in effects:
        note,cmd,param=effect[:3];event_ins=effect[3] if len(effect)>3 else instrument
        mask=4|8|(1 if note is not None else 0)|(2 if event_ins is not None else 0)
        payload=([note] if note is not None else [])+([event_ins] if event_ins is not None else [])+[64,cmd,param]
        events=[bytes([128+channel,mask]+payload)]
        if extra_note:events.append(bytes([130,15,67,1,64,0,0]))
        pattern+=b''.join(reversed(events) if reverse_events else events)+bytes([0])
    rows=64
    pattern+=bytes(rows-len(effects))
    packed=struct.pack('<4H',len(pattern),rows,0,0)+pattern
    offset=192+2+4*(2+len(sample_data))
    ins_ptr=offset;sample_ptr=ins_ptr+len(ins);pattern_ptr=sample_ptr+80*len(sample_data);data_ptr=pattern_ptr+len(packed)
    sample_headers=bytearray();payload=bytearray();sample_ptrs=[]
    for i,pcm_data in enumerate(sample_data):
        is_stereo=stereo and i==0
        sample=bytearray(80);sample[:4]=b'IMPS';sample[17:20]=bytes([64,0x13 | (4 if is_stereo else 0),64])
        sample[46]=1;sample[47]=128+sample_pan
        struct.pack_into('<4I',sample,48,len(pcm_data),len(pcm_data)-1024,len(pcm_data),10000)
        struct.pack_into('<I',sample,72,data_ptr+len(payload))
        data=struct.pack('<'+'h'*len(pcm_data),*pcm_data)
        payload+=data
        if is_stereo:payload+=struct.pack('<'+'h'*len(pcm_data),*(right_pcm if right_pcm is not None else pcm_data))
        sample_headers+=sample;sample_ptrs.append(sample_ptr+80*i)
    table=struct.pack('<'+'I'*(len(sample_data)+2),ins_ptr,*sample_ptrs,pattern_ptr)
    path.write_bytes(header+bytes([0,255])+table+ins+sample_headers+packed+payload)


def convert(name, *, reject=False, blocks=64, trace_ticks=False):
    source=OUT/(name+'.it');spc=OUT/(name+'.spc')
    if spc.exists():spc.unlink()
    p=subprocess.run([str(CONVERTER),'-V','-o',str(spc),str(source)],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    (OUT/(name+'.log')).write_bytes(p.stdout)
    if reject:
        assert p.returncode!=0 and not spc.exists(),(name,p.returncode,p.stdout.decode())
        return
    assert p.returncode==0,(name,p.stdout.decode())
    assert spc.stat().st_size==0x10200,(name,spc.stat().st_size)
    state=OUT/(name+'.ram')
    args=[str(ROOT/'out/audio-driver/spc-runner'),str(spc),str(state),str(blocks)]
    if trace_ticks:args.append(str(json.loads((ROOT/'out/audio-driver/driver.json').read_text())['symbols']['ForkTickCounterLow']))
    subprocess.run(args,check=True)
    pcm=array.array('h');pcm.frombytes(Path(str(state)+'.pcm').read_bytes())
    return pcm,state.read_bytes()


def same_waveform_windows(actual, reference):
    # Different lossless token paths can shift a DSP key-on by a few sample
    # clocks. Require exact waveforms in steady windows with <=0.5 ms shift.
    for begin,end in [(2048,4096),(12000,14000),(32000,36000)]:
        if not any(actual[begin:end]==reference[begin+shift:end+shift] for shift in range(-32,33,2)):
            return False
    return True


def helper_tests():
    manifest=json.loads((ROOT/'out/audio-driver/driver.json').read_text())
    syms=manifest['symbols'];driver=(ROOT/'out/audio-driver/driver.bin').read_bytes()
    ram=bytearray(65536);ram[0x400:0x400+len(driver)]=driver
    code=bytearray()
    def byte(addr,value):
        nonlocal code
        code+=bytes([0xe8,value&255,0xc5,addr&255,addr>>8])
    def word(addr,value):byte(addr,value);byte(addr+1,value>>8)
    def call(name):
        nonlocal code
        addr=syms[name];code+=bytes([0x3f,addr&255,addr>>8])
    def save(addr,dest):
        nonlocal code
        code+=bytes([0xe5,addr&255,addr>>8,0xc5,dest&255,dest>>8])
    cases=[]
    frequencies=[7895,7941,7985,8046,8107,8169,8232,8280,8363,8413,8463,8529,8581,8651,8723,8757]
    code+=bytes([0xcd,0]) # X=voice 0
    for i,frequency in enumerate(frequencies):
        byte(syms['mod_tick'],0);byte(syms['ch_param'],0x20+i);call('SCommand_FineTune')
        save(syms['ch_tune_l'],0x6000+2*i);save(syms['ch_tune_h'],0x6001+2*i)
        cases.append((0x6000+2*i,round(math.log2(frequency/8363)*768)))
    # Finetune is tick-zero only.
    byte(syms['mod_tick'],1);byte(syms['ch_param'],0x20);call('SCommand_FineTune')
    save(syms['ch_tune_l'],0x6020);save(syms['ch_tune_h'],0x6021)
    cases.append((0x6020,cases[-1][1]))
    # A source correction must survive replacement of the original C5 speed.
    word(syms['m5'],0x5000);word(0x5006,100)
    word(syms['t_pitch'],3840);byte(syms['ch_alias_l'],7);byte(syms['ch_alias_h'],0)
    call('ForkBasePitch');save(syms['t_pitch'],0x6022);save(syms['t_pitch']+1,0x6023)
    cases.append((0x6022,3840+cases[-1][1]-100+7))
    # Effect memory: O00 must resolve to the previously requested O0C.
    byte(syms['ch_command'],15);byte(syms['ch_param'],12);call('Channel_ProcessCommandMemory')
    byte(syms['ch_param'],0);call('Channel_ProcessCommandMemory');save(syms['ch_param'],0x6024)
    word(syms['p_instr'],0x5000);word(0x5000,256)
    byte(syms['ch_flags'],32);byte(syms['ch_fadeout'],255);byte(syms['ch_fadeout_low'],255)
    call('ForkApplyFade')
    save(syms['ch_fadeout_low'],0x6026);save(syms['ch_fadeout'],0x6027)
    cases.append((0x6026,-257)) # 0xFEFF, signed read below
    byte(syms['ch_flags'],0);call('ForkApplyFade')
    save(syms['ch_fadeout_low'],0x6028);save(syms['ch_fadeout'],0x6029)
    cases.append((0x6028,-257))
    byte(syms['ch_flags'],32);byte(syms['ch_fadeout'],0);byte(syms['ch_fadeout_low'],128)
    call('ForkApplyFade')
    save(syms['ch_fadeout_low'],0x602a);save(syms['ch_fadeout'],0x602b)
    cases.append((0x602a,0))
    # Resident SFX must only select voices guaranteed free by the module.
    sfx_cases=[]
    for index,mask in enumerate([0x40,0x80,0xc0,0]):
        byte(BASE+0x26c,mask);byte(syms['sfx_mask'],0)
        word(syms['m0'],0x08f8);call('SFX_Play')
        word(syms['m0'],0x08f8);call('SFX_Play')
        save(syms['sfx_mask'],0x6040+index)
        sfx_cases.append((0x6040+index,mask))
    save(syms['STATUS'],0x6044)
    # Long envelope: 64 -> 0 over 1000 ticks, with exact remainder stepping.
    # A TCALL stub keeps this an isolated effect test, not a host protocol test.
    ram[0xffde:0xffe0]=struct.pack('<H',0x4ff0);ram[0x4ff0]=0x6f
    ram[0x5107:0x510b]=bytes([16,255,255,255])
    ram[0x510b:0x5113]=struct.pack('<BHhHB',64,1000,-16,384,1)
    ram[0x5113:0x511b]=bytes(8)
    word(syms['p_instr'],0x5100);byte(syms['ch_flags'],16)
    for name in ['ch_env_node','ch_env_tick','ForkEnvTickHigh','ForkEnvErrorLow','ForkEnvErrorHigh']:
        byte(syms[name],0)
    for i in range(513):call('Channel_ProcessEnvelope')
    save(syms['ch_env_y_l'],0x6060);save(syms['ch_env_y_h'],0x6061)
    cases.append((0x6060,64*256-(64*256*512)//1000))
    save(syms['ch_env_tick'],0x6062);save(syms['ForkEnvTickHigh'],0x6063)
    cases.append((0x6062,513))
    # Remainder arithmetic must retain the seventeenth carry bit.
    byte(syms['ForkEnvErrorLow'],60000&255);byte(syms['ForkEnvErrorHigh'],60000>>8)
    word(syms['m3'],10000);word(syms['m4'],65535);word(syms['m2'],0);byte(syms['m6'],0)
    call('ForkEnvelopeRemainder')
    save(syms['ForkEnvErrorLow'],0x6064);save(syms['ForkEnvErrorHigh'],0x6065)
    save(syms['m2'],0x6066);save(syms['m2']+1,0x6067)
    cases.append((0x6064,4465));cases.append((0x6066,1))
    # No zero-reserve bank may run with an unbudgeted streaming allocation.
    byte(BASE+0x269,0x43);byte(BASE+0x26a,0x33)
    byte(syms['stream_size'],39);byte(syms['STATUS'],0);call('Module_Start')
    save(syms['STATUS'],0x6068)
    byte(0x60fe,0xa5)
    ram[0x3000:0x3000+len(code)+2]=code+bytes([0x2f,0xfe])
    header=bytearray(256);header[:35]=b'SNES-SPC700 Sound File Data v0.30\x1a\x1a'
    header[35:39]=bytes([26,30,0,48]);header[43]=239
    header[0x100-1]=0
    dsp=bytearray(256);dsp[0x6c]=0x60 # no echo writes into synthetic direct-page state
    path=OUT/'helpers.spc';path.write_bytes(header+ram+dsp)
    dest=OUT/'helpers.ram'
    subprocess.run([str(ROOT/'out/audio-driver/spc-runner'),str(path),str(dest),'16'],check=True)
    result=dest.read_bytes()
    assert result[0x60fe]==0xa5,'SPC helper execution did not reach the completion marker'
    for addr,expected in cases:assert struct.unpack_from('<h',result,addr)[0]==expected,(hex(addr),expected,struct.unpack_from('<h',result,addr)[0])
    assert result[0x6024]==12,'O00 effect memory lost'
    for addr,expected in sfx_cases:assert result[addr]==expected,('SFX overwrote a music voice',addr,result[addr],expected)
    assert result[0x6044]&16,'no-free-voice request was not explicitly refused'
    assert result[0x6068]&16,'unbudgeted streamed BRR region was not refused'
    return len(cases)+1+len(sfx_cases)+2


def timer_tests():
    manifest=json.loads((ROOT/'out/audio-driver/driver.json').read_text())
    syms=manifest['symbols'];driver=(ROOT/'out/audio-driver/driver.bin').read_bytes()
    ram=bytearray(65536);ram[0x400:0x400+len(driver)]=driver
    def call(name):return bytes([0x3f,syms[name]&255,syms[name]>>8])
    def read(name):return bytes([0xe5,syms[name]&255,syms[name]>>8])
    code=bytearray([0xcd,80]);outer=len(code)
    code+=bytes([0x7d])+call('Module_ChangeTempo') # A=X, BPM 80..255
    code+=read('ForkTempoFloor')+bytes([0xd5,0,0x60])
    code+=read('ForkTempoRemainder')+bytes([0xd5,0,0x61])
    code+=bytes([0x8d,255]);inner=len(code)
    code+=call('ForkNextTimer')+bytes([0xdc,0xd0,0])
    code[-1]=(inner-len(code))&255
    code+=read('ForkTempoError')+bytes([0xd5,0,0x62,0x3d,0xd0,0])
    code[-1]=(outer-len(code))&255
    code+=bytes([0xe8,0xa5,0xc5,0xfe,0x63,0x2f,0xfe])
    ram[0x8000:0x8000+len(code)]=code
    header=bytearray(256);header[:35]=b'SNES-SPC700 Sound File Data v0.30\x1a\x1a'
    header[35:39]=bytes([26,30,0,128]);header[43]=239
    dsp=bytearray(256);dsp[0x6c]=0x60
    source=OUT/'timer-kernel.spc';dest=OUT/'timer-kernel.ram'
    source.write_bytes(header+ram+dsp)
    subprocess.run([str(ROOT/'out/audio-driver/spc-runner'),str(source),str(dest),'256'],check=True)
    result=dest.read_bytes();assert result[0x63fe]==0xa5,'timer sweep did not complete'
    for bpm in range(80,256):
        floor,remainder=divmod(20000,bpm)
        assert result[0x6000+bpm]==floor,(bpm,'floor')
        assert result[0x6100+bpm]==remainder,(bpm,'remainder')
        assert result[0x6200+bpm]==(remainder*255)%bpm,(bpm,'fractional period accumulator')
    return 176*3+1


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    pcm=[round(18000*math.sin(i*math.tau/32)) for i in range(4096)]
    tests=helper_tests()
    tests+=timer_tests()
    for name,kw in [('base',{}),('fine',{'effects':[(60,19,0x28)]}),
                    ('offset',{'effects':[(60,15,12)]}),('offset-reference',{}),
                    ('map',{'mapping':lambda n:min(119,n+12)}),('map-reference',{'effects':[(72,0,0)]}),
                    ('mix-half',{'mix':64}),('muted',{'muted':True}),
                    ('fade-held',{'fadeout':8}),('fade-off',{'fadeout':8,'effects':[(60,0,0),(255,0,0)]}),
                    ('ordered',{'extra_note':True}),('unordered',{'extra_note':True,'reverse_events':True})]:
        offset_pcm=[round(18000*math.sin(i*math.tau/(16 if i<3072 else 32))) for i in range(4096)]
        source_pcm=offset_pcm[3072:] if name=='offset-reference' else offset_pcm if name=='offset' else pcm
        write_it(OUT/(name+'.it'),source_pcm,**kw)
    rendered={name:convert(name) for name in ['base','fine','offset','offset-reference','map','map-reference','mix-half','muted','fade-held','fade-off','ordered','unordered']}
    assert max(map(abs,rendered['base'][0]))>100,'baseline audio is silent'
    actual=rendered['offset'][0];reference=rendered['offset-reference'][0]
    actual_start=next(i for i,v in enumerate(actual) if v)
    reference_start=next(i for i,v in enumerate(reference) if v)
    latency=(actual_start-reference_start)//2
    assert 0<=latency<=16,('offset command dispatch latency in samples',latency)
    length=min(len(actual)-actual_start,len(reference)-reference_start)
    assert actual[actual_start:actual_start+length]==reference[reference_start:reference_start+length], 'O0C waveform differs from explicitly trimmed PCM'
    assert rendered['map'][0]==rendered['map-reference'][0],'keyboard transposition differs from explicit note'
    assert rendered['ordered'][0]==rendered['unordered'][0],'IT event ordering changes music'
    second=[round(16000*math.sin(i*math.tau/64)) for i in range(4096)]
    # Offset tails belong only to samples that can receive the command.
    # O00 must still work after selecting a different sample through a keymap.
    write_it(OUT/'offset-unused.it',pcm,second_pcm=second,effects=[(60,15,12)])
    convert('offset-unused')
    snapshot=(OUT/'offset-unused.spc').read_bytes()[0x100:0x10100]
    def offset_count(sample):
        address=snapshot[BASE+0x1e8+sample]+256*snapshot[BASE+0x228+sample]
        return snapshot[address+9]
    assert [offset_count(i) for i in range(2)]==[1,0], 'unused sample acquired an offset tail'
    for name,parameter in [('offset-memory-map',0),('offset-explicit-map',12)]:
        write_it(OUT/(name+'.it'),pcm,second_pcm=second,
                 sample_map=lambda n:2 if n<60 else 1,
                 effects=[(60,15,12),(48,15,parameter)])
    assert same_waveform_windows(convert('offset-memory-map')[0],convert('offset-explicit-map')[0]), 'O00 lost sample-offset memory across a keymap sample change'
    snapshot=(OUT/'offset-memory-map.spc').read_bytes()[0x100:0x10100]
    assert [offset_count(i) for i in range(2)]==[1,1], 'O00 failed to retain a required offset tail'
    tests+=3
    write_it(OUT/'multisample.it',pcm,second_pcm=second,sample_map=lambda n:2 if n<60 else 1,effects=[(48,0,0)])
    write_it(OUT/'multisample-reference.it',pcm,second_pcm=second,sample_map=lambda n:2,effects=[(48,0,0)])
    assert convert('multisample')[0]==convert('multisample-reference')[0],'keyboard sample selection differs from an explicit sample mapping'
    def frequency(audio):
        left=audio[16000:48000:2]
        crossings=[i for i in range(1,len(left)) if left[i-1]<=0<left[i]]
        return (len(crossings)-1)*32000/(crossings[-1]-crossings[0])
    ratio=frequency(rendered['fine'][0])/frequency(rendered['base'][0])
    assert abs(ratio-8363/10000)<0.004,('S28 frequency ratio',ratio)
    rms=lambda x:math.sqrt(sum(v*v for v in x)/len(x))
    gain=rms(rendered['mix-half'][0])/rms(rendered['base'][0])
    assert 0.45<gain<0.55,('mix gain',gain)
    assert not any(rendered['muted'][0]),'muted IT channel became audible'
    assert rendered['fade-held'][0]==rendered['base'][0],'held note incorrectly fades out'
    fade_gain=rms(rendered['fade-off'][0][-4096:])/rms(rendered['base'][0][-4096:])
    assert 0.55<fade_gain<0.7,('IT fadeout timing',fade_gain)
    write_it(OUT/'tempo-reference.it',pcm,tempo=117)
    convert('tempo-reference',blocks=250,trace_ticks=True)
    trace=list(csv.DictReader((OUT/'tempo-reference.ram.ticks.csv').open()))
    first=next(x for x in trace if int(x['ticks'])>0 and int(x['samples'])>2048)
    last=trace[-1]
    predicted=int(first['ticks'])+(int(last['samples'])-int(first['samples']))/32000*117/2.5
    assert abs(int(last['ticks'])-predicted)<2,('real-time tempo drift',last,predicted)
    # An old or corrupt bank must be refused by the player, not misinterpreted.
    malformed=bytearray((OUT/'base.spc').read_bytes());malformed[0x100+BASE+0x269]=0
    (OUT/'bad-abi.spc').write_bytes(malformed)
    subprocess.run([str(ROOT/'out/audio-driver/spc-runner'),str(OUT/'bad-abi.spc'),str(OUT/'bad-abi.ram'),'4'],check=True)
    syms=json.loads((ROOT/'out/audio-driver/driver.json').read_text())['symbols']
    assert (OUT/'bad-abi.ram').read_bytes()[syms['STATUS']]&16,'player did not reject incompatible module format'
    tests+=12
    for name,kw in [('bad-effect',{'effects':[(60,18,0x33)]}),('nine',{'channel':9}),('unsupported-tempo',{'tempo':79})]:
        write_it(OUT/(name+'.it'),pcm,**kw);convert(name,reject=True);tests+=1
    write_it(OUT/'stereo.it',pcm,stereo=True,right_pcm=second,sample_pan=32)
    stereo_pcm,ram=convert('stereo')
    left=stereo_pcm[::2];right=stereo_pcm[1::2]
    assert any(left) and any(right) and left!=right,'stereo plane was discarded or duplicated'
    assert ram[BASE+0x26d]==2 and not(ram[BASE+0x26c]&2),'stereo companion is advertised as free'
    def mono_frequency(values):
        crossings=[i for i in range(8000,16000) if values[i-1]<=0<values[i]]
        return (len(crossings)-1)*32000/(crossings[-1]-crossings[0])
    assert abs(mono_frequency(left)/mono_frequency(right)-2)<0.01,'stereo playback changed one plane pitch'
    write_it(OUT/'stereo-to-mono.it',pcm,stereo=True,right_pcm=second,second_pcm=pcm,sample_pan=32,
             sample_map=lambda n:1 if n>=60 else 2,effects=[(60,0,0),(48,0,0)])
    transition=convert('stereo-to-mono')[0]
    assert (OUT/'stereo-to-mono.ram.dsp').read_bytes()[0x17]==0,'old stereo companion leaked after switching to mono'
    assert abs(mono_frequency(transition[::2])/mono_frequency(transition[1::2])-1)<0.01,'mono transition changed one output pitch'
    for pan in [0,32,64]:
        name='identical-stereo-'+str(pan)
        write_it(OUT/(name+'.it'),pcm,stereo=True,sample_pan=pan)
        folded,ram=convert(name)
        meta=ram[BASE+0x1e8]+256*ram[BASE+0x228]
        assert ram[meta+8]==254 and ram[BASE+0x26a]==0x34,'identical planes require explicit folded C4 metadata'
        assert ram[BASE+0x26d]==0 and ram[BASE+0x26c]&2,'identical planes unnecessarily reserve a companion'
        reference=bytearray((OUT/(name+'.spc')).read_bytes())
        reference[256+meta+8]=reference[256+meta+4]
        reference[256+BASE+0x26a]=0x33
        reference[256+BASE+0x26d]=2;reference[256+BASE+0x26e]=1
        reference[256+BASE+0x26c]&=~2
        path=OUT/(name+'-two-voices.spc');path.write_bytes(reference)
        state=path.with_suffix('.ram')
        subprocess.run([str(ROOT/'out/audio-driver/spc-runner'),str(path),str(state),'64'],check=True)
        expected=array.array('h');expected.frombytes(Path(str(state)+'.pcm').read_bytes())
        assert same_waveform_windows(folded,expected),('folded stereo changed waveform/gain/pan',pan)
        tests+=3
    write_it(OUT/'missing-instrument.it',pcm,effects=[(60,0,0,1),(72,0,0,11),(74,0,0,None),(60,0,0,1)])
    write_it(OUT/'missing-reference.it',pcm,effects=[(60,0,0,1),(None,0,0,None),(None,0,0,None),(60,0,0,1)])
    missing=convert('missing-instrument')[0];expected=convert('missing-reference')[0]
    assert same_waveform_windows(missing,expected),'missing instrument did not preserve the old sounding voice and suppress following notes'
    tests+=6
    write_it(OUT/'zero-instrument.it',pcm,effects=[(60,0,0,1),(72,0,0,0)])
    write_it(OUT/'zero-instrument-reference.it',pcm,effects=[(60,0,0,1),(72,0,0,None)])
    assert same_waveform_windows(convert('zero-instrument')[0],convert('zero-instrument-reference')[0]),'explicit instrument 0 lost the previous instrument'
    tests+=1
    report=dict(assertions=tests,status='passed',core='Game_Music_Emu Snes_Spc',
                fine_tune_ratio=ratio,mix_half_ratio=gain,
                offset_waveform_exact_after_dispatch=True,offset_dispatch_delay_samples=latency,
                keymap_pcm_exact=True,fade_release_gain=fade_gain,muted_channel_silent=True,invalid_module_refused=True)
    report['tempo_sweep_bpm_range']=[80,255]
    report['tempo_elapsed_tick_error']=int(last['ticks'])-predicted
    report['driver_sha256']=json.loads((ROOT/'out/audio-driver/driver.json').read_text())['driver_sha256']
    report['converter_sha256']=hashlib.sha256(CONVERTER.read_bytes()).hexdigest()
    (OUT/'tests.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
