"""Measure the shipped BRR bytes against prepared PCM; no listening claim."""
import hashlib,json,math,struct,wave
from pathlib import Path
from brr import prepare,encode,decode
from samples import resample,prepare_sample,sample_settings
from xm import read_xm

ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'build'
RESEARCH=ROOT.parent/'research/audio'

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def metrics(source,actual):
    assert len(source)==len(actual)
    error=sum((a-b)**2 for a,b in zip(source,actual))
    signal=sum(a*a for a in source)
    return dict(frames=len(source),max_error=max((abs(a-b) for a,b in zip(source,actual)),default=0),
        error_rms=math.sqrt(error/max(1,len(source))),
        snr_db=10*math.log10(signal/error) if signal and error else None,
        lossless=error==0,source_peak=max(map(abs,source),default=0),decoded_peak=max(map(abs,actual),default=0))

def audition(path,pcm,loop,rate):
    # Sample-only comparison at a common nominal tracker note. This deliberately
    # excludes the DSP Gaussian filter, song effects and envelopes.
    if loop is not None:
        cycle=pcm[loop:];pcm=pcm[:loop]+cycle*max(1,math.ceil((rate*3-loop)/len(cycle)))
    with wave.open(str(path),'wb') as f:
        f.setnchannels(1);f.setsampwidth(2);f.setframerate(rate)
        f.writeframes(struct.pack('<'+'h'*len(pcm),*pcm))

def audit():
    policy=json.loads((ROOT/'sample-policy.json').read_text())
    out=BUILD/'sample-audit';out.mkdir(exist_ok=True)
    tracks=[]
    for selected in json.loads((RESEARCH/'music-selection.json').read_text())['music']:
        track=selected['id'];module=read_xm(RESEARCH/selected['source'])
        assert module['sha256']==selected['sha256']
        shipped=BUILD/'converted'/track/'samples.brr';bank=shipped.read_bytes();offset=0;rows=[]
        dest=out/track;dest.mkdir(exist_ok=True)
        for i,ins in enumerate(module['instruments'],1):
            for j,original in enumerate(ins['samples']):
                setting=sample_settings(policy,track,f'{i}:{j}')
                sample,processing=prepare_sample(original,setting)
                pcm,loop,_=prepare(sample);data,loop_byte=encode(pcm,loop);actual=decode(data)
                assert bank[offset:offset+len(data)]==data,(track,i,j,'current BRR differs')
                if data:assert data[-9]&1 and all(not(data[k]&1) for k in range(0,len(data)-9,9))
                else:assert not pcm and loop is None
                row=dict(instrument=i,sample=j,bytes=len(data),bank_offset=offset,
                    brr_sha256=hashlib.sha256(data).hexdigest(),processing=processing,
                    quantization=metrics(pcm,actual),loop_frame=loop,loop_byte=loop_byte)
                if loop is not None:
                    assert loop%16==0 and loop_byte==loop//16*9 and all(data[k]&2 for k in range(0,len(data),9))
                    assert decode(data[loop_byte:],(actual[-1],actual[-2]))==actual[loop:],'predictor loop history changes the waveform'
                    source_jump=pcm[loop]-pcm[-1];decoded_jump=actual[loop]-actual[-1]
                    # A loop may contain a source discontinuity. Report both,
                    # rather than attributing every seam to BRR conversion.
                    row['loop']=dict(prepared_jump=source_jump,decoded_jump=decoded_jump,
                        added_jump=decoded_jump-source_jump,cycle_frames=len(pcm)-loop,
                        quantization=metrics(pcm[loop:],actual[loop:]))
                    factor=processing['factor'];assert sample['loop_length']*factor==original['loop_length']
                    assert sample['relative_note']-original['relative_note']==-12*int(math.log2(factor))
                else:assert all(not(data[k]&2) for k in range(0,len(data),9))
                rate=round(8363*2**(sample['relative_note']/12+sample['finetune']/1536))
                original_pcm,original_loop,_=prepare(original)
                original_rate=round(8363*2**(original['relative_note']/12+original['finetune']/1536))
                resampled,_=resample(original,setting['downsample'])
                resampled_pcm,resampled_loop,_=prepare(resampled)
                files={}
                for label,values,seam,hz in [('source',original_pcm,original_loop,original_rate),('resampled',resampled_pcm,resampled_loop,rate),('prepared',pcm,loop,rate),('decoded-brr',actual,loop,rate)]:
                    path=dest/f'{i}-{j}-{label}.wav';audition(path,values,seam,hz)
                    files[label]=dict(path=str(path),sha256=digest(path),sample_rate=hz)
                row['sample_only_auditions']=files;rows.append(row);offset+=len(data)
        assert offset==len(bank)
        tracks.append(dict(track=track,source_sha256=module['sha256'],bank_sha256=digest(shipped),bytes=offset,samples=rows))
    report=dict(schema=1,sample_policy_sha256=digest(ROOT/'sample-policy.json'),tracks=tracks,
        listened=False,scope='Predictive BRR quantization and loop continuity against prepared PCM after resampling and pre-emphasis. Resampling, pre-emphasis strength and headroom attenuation are reported separately, not hidden inside quantization SNR. Sample-only WAVs are offline PCM/BRR decoding, not SPC captures; use native-run captures for actual DSP playback.')
    path=out/'report.json';path.write_text(json.dumps(report,indent=2)+'\n')
    print('PASS current BRR identity, loop alignment and tuning:',path,flush=True)
    for track in tracks:
        noisy=[s['quantization']['snr_db'] for s in track['samples'] if s['quantization']['snr_db'] is not None]
        print(track['track'],len(track['samples']),'samples, minimum quantization SNR',round(min(noisy),2) if noisy else 'lossless')
    return report

if __name__=='__main__':audit()
