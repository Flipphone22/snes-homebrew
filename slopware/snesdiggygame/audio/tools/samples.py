"""Shared sample-bank compiler; source PCM is never modified.

Policy keys are one-based instrument : zero-based sample. Downsampling is an
explicit power-of-two choice, with a normalized Blackman-windowed sinc low-pass.
Loop filtering uses the periodic waveform on both sides of its seam. Timing and
tuning are exact only for aligned loop boundaries; reject other boundaries.
"""
import copy, json, math, struct, wave
from pathlib import Path
from brr import prepare, encode, decode

ROOT=Path(__file__).resolve().parents[1]

# Tepples' symmetric Gaussian-compensation FIR, as published by BRRtools.
# https://github.com/Optiroc/BRRtools/blob/master/src/brr_encoder.c
# Normalize its original 0.6 pre-gain to unity DC; apply explicit shared headroom.
_TREBLE=(0.912962,-0.16199,-0.0153283,0.0426783,-0.0372004,0.023436,-0.0105816,0.00250474)
_DC=_TREBLE[0]+2*sum(_TREBLE[1:])
GAUSSIAN_COMPENSATION=tuple(x/_DC for x in _TREBLE)

def sample_settings(policy,track,key):
    return {**policy.get('default',{'downsample':1}),
            **policy.get('tracks',{}).get(track,{}).get(key,{})}

def pre_emphasize(sample,strength=0,preamp=None):
    """Offline symmetric FIR; preserve tuning/length and periodic loop history."""
    if isinstance(strength,bool) or not isinstance(strength,(int,float)) or not math.isfinite(strength) or not 0<=strength<=1:
        raise ValueError('pre_emphasis must be a finite strength from 0 to 1')
    if preamp is not None and (isinstance(preamp,bool) or not isinstance(preamp,(int,float)) or not math.isfinite(preamp) or not 0<preamp<=1):
        raise ValueError('preamp must be a finite gain greater than 0 and at most 1')
    result=copy.deepcopy(sample);source=sample['pcm']
    report=dict(strength=strength,method='15-tap Gaussian compensation, unity DC',
                input_peak=max(map(abs,source),default=0),gain=1.0,attenuation_db=0.0)
    if (not strength and preamp is None) or not source:
        report.update(unscaled_peak=report['input_peak'],output_peak=report['input_peak'])
        return result,report
    looping=bool(sample['loop_type'] and sample['loop_length'])
    if looping and sample['loop_type']!=1:raise ValueError('pre-emphasis requires a forward loop')
    start=sample['loop_start'];length=sample['loop_length']
    end=start+length if looping else len(source)
    if looping and not 0<=start<end<=len(source):raise ValueError('invalid pre-emphasis loop bounds')
    def at(center,index):
        if looping and (center>=start or index>=end):
            index=start+(index-start)%length
        return source[max(0,min(len(source)-1,index))]
    filtered=[]
    for i,value in enumerate(source):
        emphasized=GAUSSIAN_COMPENSATION[0]*value
        for k,weight in enumerate(GAUSSIAN_COMPENSATION[1:],1):
            emphasized+=weight*(at(i,i-k)+at(i,i+k))
        filtered.append(value+strength*(emphasized-value))
    peak=max(map(abs,filtered))
    # A common preamp preserves relative sample levels. Fail on insufficient
    # headroom instead of silently applying a different gain to one instrument.
    # None retains the older per-sample mode for explicit comparisons.
    gain=preamp if preamp is not None else min(1.0,28672/peak) if peak else 1.0
    if peak*gain>28672:raise ValueError('preamp exceeds BRR headroom; reduce the shared preamp')
    result['pcm']=[round(x*gain) for x in filtered]
    report.update(unscaled_peak=peak,gain=gain,attenuation_db=-20*math.log10(gain),
                  output_peak=max(map(abs,result['pcm'])),coefficients_center_out=GAUSSIAN_COMPENSATION,
                  headroom='explicit preamp' if preamp is not None else 'per-sample automatic')
    return result,report

def prepare_sample(sample,setting):
    result,processing=resample(sample,setting['downsample'])
    result,emphasis=pre_emphasize(result,setting.get('pre_emphasis',0),setting.get('preamp'))
    processing['pre_emphasis']=emphasis
    return result,processing

def resample(sample, factor=1):
    if type(factor) is not int or factor not in (1,2,4,8):
        raise ValueError('downsample must be 1, 2, 4 or 8')
    result=copy.deepcopy(sample)
    if factor==1 or not sample['pcm']:
        return result, {'factor':1,'semitones':0,'method':'original PCM'}
    looping=bool(sample['loop_type'] and sample['loop_length'])
    if looping and sample['loop_type']!=1:
        raise ValueError('resampling requires a forward loop')
    start=sample['loop_start'];length=sample['loop_length'];source=sample['pcm']
    if looping and (start%factor or length%factor):
        raise ValueError('loop boundaries must be divisible by downsample factor; no silent rounding')
    radius=24*factor;cutoff=0.45/factor
    weights=[]
    for offset in range(-radius,radius+1):
        sinc=2*cutoff if offset==0 else math.sin(2*math.pi*cutoff*offset)/(math.pi*offset)
        window=0.42+0.5*math.cos(math.pi*offset/radius)+0.08*math.cos(2*math.pi*offset/radius)
        weights.append(sinc*window)
    total=sum(weights);weights=[x/total for x in weights]
    end=start+length if looping else len(source)
    output=[]
    for center in range(0,end,factor):
        value=0.0
        for offset,weight in zip(range(-radius,radius+1),weights):
            index=center+offset
            if looping and (center>=start or index>=end):
                index=start+(index-start)%length
            value+=(source[index] if 0<=index<len(source) else 0)*weight
        output.append(max(-32768,min(32767,round(value))))
    semitones=-12*int(math.log2(factor))
    result.update(pcm=output,length=len(output),bits=16,
        relative_note=sample['relative_note']+semitones,
        loop_start=start//factor if looping else 0,
        loop_length=length//factor if looping else 0)
    return result, {'factor':factor,'semitones':semitones,
        'method':'normalized Blackman-windowed sinc, periodic loop boundary',
        'filter_radius_input_frames':radius,'cutoff_cycles_per_input_frame':cutoff,
        'source_frames':len(source),'output_frames':len(output)}

def compile_bank(module, track, out, policy=None, auditions=True):
    if policy is None:policy=json.loads((ROOT/'sample-policy.json').read_text())
    if policy.get('schema_version')!=1:raise ValueError('unknown sample policy schema')
    overrides=policy.get('tracks',{}).get(track,{})
    valid={f'{i}:{j}' for i,ins in enumerate(module['instruments'],1) for j,_ in enumerate(ins['samples'])}
    if overrides.keys()-valid:raise ValueError('sample policy names missing samples: '+str(overrides.keys()-valid))
    out=Path(out);out.mkdir(parents=True,exist_ok=True)
    bank=bytearray();reports=[];instruments=copy.deepcopy(module['instruments'])
    for ins,instrument in enumerate(instruments,1):
        for index,original in enumerate(instrument['samples']):
            setting=sample_settings(policy,track,f'{ins}:{index}')
            sample,processing=prepare_sample(original,setting)
            pcm,loop,report=prepare(sample);brr,loop_byte=encode(pcm,loop);decoded=decode(brr)
            report.update(instrument=ins,sample=index,start=len(bank),bytes=len(brr),
                loop=None if loop_byte is None else len(bank)+loop_byte,
                processing=processing,policy=setting,
                source_relative_note=original['relative_note'],relative_note=sample['relative_note'],
                max_error=max((abs(a-b) for a,b in zip(pcm,decoded)),default=0))
            reports.append(report);bank.extend(brr)
            if decoded and auditions:
                with wave.open(str(out/f'sample-{ins}-{index}-decoded-brr.wav'),'wb') as w:
                    w.setnchannels(1);w.setsampwidth(2)
                    w.setframerate(round(8363*2**(sample['relative_note']/12+sample['finetune']/1536)))
                    audition=decoded if loop is None else decoded[:loop]+decoded[loop:]*32
                    w.writeframes(struct.pack('<'+'h'*len(audition),*audition))
            del sample['pcm'];instrument['samples'][index]=sample
    (out/'samples.brr').write_bytes(bank)
    (out/'instruments.json').write_text(json.dumps(instruments,indent=2)+'\n')
    return reports, len(bank)
