"""Compare actual SPC captures with lossless desktop XM renders, without listening claims."""
import argparse,hashlib,json,math,os,re,struct,subprocess,wave
from pathlib import Path
# Small vector correlations are slower with a large BLAS worker pool.
os.environ.setdefault('OPENBLAS_NUM_THREADS','1')
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'build'
RESEARCH=ROOT.parent/'research/audio'
FFMPEG=Path('C:/Program Files/ImageMagick-7.0.10-Q16-HDRI/ffmpeg.exe')
RATE=32000
HOP=256

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def isolate_channels(selected,channels,label):
    """Remove other channels' note/instrument triggers; retain all global FX."""
    source=RESEARCH/selected['source'];data=bytearray(source.read_bytes())
    count=struct.unpack_from('<H',data,68)[0];patterns=struct.unpack_from('<H',data,70)[0]
    pos=60+struct.unpack_from('<I',data,60)[0]
    for _ in range(patterns):
        header=struct.unpack_from('<I',data,pos)[0];rows,size=struct.unpack_from('<HH',data,pos+5)
        pos+=header;end=pos+size
        if size:
            for cell in range(rows*count):
                tag=data[pos];pos+=1;positions=[]
                if tag&128:
                    for field in range(5):
                        if tag&(1<<field):positions.append((field,pos));pos+=1
                else:positions=[(0,pos-1)]+[(i,pos+i-1) for i in range(1,5)];pos+=4
                if cell%count+1 not in channels:
                    for field,address in positions:
                        if field<2:data[address]=0
        assert pos==end
    out=BUILD/'fidelity/source-192k';out.mkdir(parents=True,exist_ok=True)
    path=out/(label+'.xm');path.write_bytes(data)
    return dict(selected,id=label,source=str(path.resolve()),sha256=digest(path))

def reference(selected):
    out=BUILD/'fidelity/source-192k';out.mkdir(parents=True,exist_ok=True)
    source=RESEARCH/selected['source'];assert digest(source)==selected['sha256']
    pcm=out/(selected['id']+'.f32');meta=pcm.with_suffix('.json')
    if not meta.exists() or json.loads(meta.read_text())['source_sha256']!=digest(source):
        # OpenMPT quantizes tracker ticks to whole renderer frames. At 32 kHz,
        # BPM 120 drifts ~0.2 s over My Street. Render at 192 kHz before SRC;
        # this BPM is then exact and the other tracks have < one 8-ms analysis
        # frame of cumulative quantization over their first complete loop.
        cmd=[str(FFMPEG),'-hide_banner','-nostdin','-y','-f','libopenmpt','-sample_rate','192000','-i',str(source),'-t','230','-ar',str(RATE),'-ac','2','-f','f32le',str(pcm)]
        run=subprocess.run(cmd,capture_output=True,text=True,check=True,timeout=60)
        match=re.search(r'Duration: (\d+):(\d+):(\d+\.\d+)',run.stderr)
        duration=sum(float(v)*scale for v,scale in zip(match.groups(),[3600,60,1])) if match else None
        report=dict(command=cmd,ffmpeg_sha256=digest(FFMPEG),source_sha256=digest(source),pcm_sha256=digest(pcm),nominal_duration=duration,renderer='FFmpeg libopenmpt, default mixer/interpolation at 192000 Hz, resampled to stereo float32 at 32000 Hz')
        meta.write_text(json.dumps(report,indent=2)+'\n');pcm.with_suffix('.log').write_text(run.stderr)
    report=json.loads(meta.read_text());assert digest(pcm)==report['pcm_sha256']
    return np.fromfile(pcm,dtype='<f4').reshape(-1,2),report

def read_wav(path):
    with wave.open(str(path),'rb') as w:
        assert (w.getframerate(),w.getnchannels(),w.getsampwidth())==(RATE,2,2)
        return np.frombuffer(w.readframes(w.getnframes()),dtype='<i2').reshape(-1,2).astype(np.float32)/32768

def bands(audio):
    size=2048;window=np.hanning(size).astype(np.float32)
    frames=np.lib.stride_tricks.sliding_window_view(audio,size,axis=0)[::HOP]
    edges=np.unique(np.round(np.geomspace(2,size//2,49)).astype(int))
    result=[]
    for start in range(0,len(frames),256):
        spectrum=np.abs(np.fft.rfft(frames[start:start+256]*window,axis=-1))**2
        result.append(np.stack([spectrum[:,:,a:b].sum(axis=-1) for a,b in zip(edges,edges[1:])],axis=-1))
    return np.sqrt(np.concatenate(result)),edges*RATE/size

def align(reference,actual):
    # One global offset only. Do not time-warp away wrong tempo or note timing.
    a=np.sqrt((reference**2).sum(axis=(1,2)));b=np.sqrt((actual**2).sum(axis=(1,2)))
    choices=[]
    for lag in range(-125,126):
        aa=a[max(0,-lag):];bb=b[max(0,lag):];n=min(len(aa),len(bb));aa=aa[:n];bb=bb[:n]
        aa=aa-aa.mean();bb=bb-bb.mean()
        score=float(aa@bb/(np.linalg.norm(aa)*np.linalg.norm(bb)+1e-30))
        choices.append((score,lag))
    score,lag=max(choices)
    reference=reference[max(0,-lag):];actual=actual[max(0,lag):];n=min(len(reference),len(actual))
    return reference[:n],actual[:n],lag,score

def compare(original,actual,nominal_duration=None):
    if nominal_duration:original=original[:round((nominal_duration-.03)*RATE)]
    ref,freq=bands(original);spc,_=bands(actual)
    ref,spc,lag,corr=align(ref,spc)
    gain=float((ref*spc).sum()/(spc*spc).sum())
    fitted=spc*gain;floor=float(ref.max())*1e-3
    active=ref>floor
    db=20*np.log10(np.maximum(fitted,floor)/np.maximum(ref,floor))
    groups={}
    for name,lo,hi in [('bass',30,250),('mid',250,2000),('treble',2000,8000),('high',8000,16000)]:
        mask=(freq[:-1]>=lo)&(freq[:-1]<hi)
        groups[name]=float(10*np.log10(((fitted[:,:,mask]**2).sum()+1e-20)/((ref[:,:,mask]**2).sum()+1e-20)))
    # Count spurious energy too: the active-band metric alone ignores noise
    # where the reference is quiet. This is an error diagnostic, not an SNR.
    quiet=~active
    excess=float(np.maximum(fitted[quiet]**2-ref[quiet]**2,0).sum())
    excess_db=10*math.log10(max(excess,1e-30)/float((ref**2).sum()))
    stereo=(ref[:,0,:]>floor)&(ref[:,1,:]>floor)
    pan_error=20*np.log10(np.maximum(fitted[:,0,:],floor)/np.maximum(fitted[:,1,:],floor))-20*np.log10(np.maximum(ref[:,0,:],floor)/np.maximum(ref[:,1,:],floor))
    return dict(compared_seconds=len(ref)*HOP/RATE,global_delay_seconds=lag*HOP/RATE,envelope_correlation=corr,
        fitted_global_gain_db=20*math.log10(gain),spectral_convergence=float(np.linalg.norm(fitted-ref)/np.linalg.norm(ref)),
        active_log_spectral_mae_db=float(np.mean(np.abs(db[active]))),band_energy_difference_db=groups,
        quiet_band_excess_relative_to_reference_db=excess_db,
        stereo_balance_mae_db=float(np.mean(np.abs(pan_error[stereo]))),
        source_rms=float(np.sqrt(np.mean(original**2))),spc_rms=float(np.sqrt(np.mean(actual**2))),
        source_peak=float(np.abs(original).max()),spc_peak=float(np.abs(actual).max()))

def main():
    p=argparse.ArgumentParser();p.add_argument('--captures',type=Path);p.add_argument('--name',default='baseline-preemphasis');p.add_argument('--solos',action='store_true');args=p.parse_args()
    if args.captures is None:args.captures=Path((BUILD/'latest-native-run-llvm-mos.txt').read_text().strip())
    args.captures=args.captures.resolve()
    out=BUILD/'fidelity'/args.name;out.mkdir(parents=True,exist_ok=True)
    rows=[]
    for selected in json.loads((RESEARCH/'music-selection.json').read_text())['music']:
        original,provenance=reference(selected);wav=args.captures/(selected['id']+'.wav');actual=read_wav(wav)
        result=compare(original,actual,provenance['nominal_duration'])
        rows.append(dict(track=selected['id'],reference=provenance,capture=str(wav),capture_sha256=digest(wav),metrics=result))
        print(selected['id'],json.dumps(result),flush=True)
        if args.solos:
            config=json.loads((ROOT/'arrangements'/(selected['id']+'.json')).read_text())
            for slot,mapping in enumerate(config['slots']):
                if mapping is None:continue
                channels=[mapping] if isinstance(mapping,int) else mapping['sources']
                name=selected['id']+'-slot'+str(slot)
                isolated=isolate_channels(selected,channels,name)
                original,provenance=reference(isolated);wav=args.captures/(name+'.wav')
                result=compare(original,read_wav(wav),provenance['nominal_duration'])
                rows.append(dict(track=selected['id'],slot=slot,source_channels=channels,reference=provenance,capture=str(wav),capture_sha256=digest(wav),metrics=result))
                print(name,json.dumps(result),flush=True)
    report=dict(tracks=rows,listened=False,scope='Full original XM vs actual SPC capture. One global time offset and gain fit only; no per-part normalization or time warping. Spectral/envelope measurements are diagnostic, not a perceptual listening verdict.')
    (out/'comparison.json').write_text(json.dumps(report,indent=2)+'\n')

if __name__=='__main__':main()
