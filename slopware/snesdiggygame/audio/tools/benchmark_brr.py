"""Measure predictive BRR against the current encoder, preserving bank lengths."""
import argparse,json,math,time
from pathlib import Path
import brr,brr_quality
from samples import prepare_sample,sample_settings
from xm import read_xm

ROOT=Path(__file__).resolve().parents[1]
def snr(pcm,decoded):
    error=sum((x-y)**2 for x,y in zip(pcm,decoded));power=sum(x*x for x in pcm)
    return 10*math.log10(power/error) if error and power else None

def main():
    p=argparse.ArgumentParser();p.add_argument('--name',default='predictive-brr');p.add_argument('--gain-policy',choices=['per-sample','per-track','global'],default='per-sample');p.add_argument('--strength',type=float);p.add_argument('--preamp',type=float);args=p.parse_args()
    start=time.monotonic();research=ROOT.parent/'research/audio';out=ROOT/'build/fidelity'/args.name;out.mkdir(parents=True,exist_ok=True)
    policy=json.loads((ROOT/'sample-policy.json').read_text());rows=[]
    if args.strength is not None:policy['default']['pre_emphasis']=args.strength
    if args.preamp is not None:assert 0<args.preamp<=1 and args.gain_policy=='global'
    prepared={}
    for selected in json.loads((research/'music-selection.json').read_text())['music']:
        module=read_xm(research/selected['source']);samples=[]
        for i,ins in enumerate(module['instruments'],1):
            for j,s in enumerate(ins['samples']):
                sample,processing=prepare_sample(s,sample_settings(policy,selected['id'],f'{i}:{j}'))
                samples.append((i,j,sample,processing['pre_emphasis']['gain']))
        prepared[selected['id']]=samples
    common=min(s[3] for samples in prepared.values() for s in samples)
    if args.preamp is not None:common=args.preamp
    for track,samples in prepared.items():
        bank=bytearray();track_gain=min(s[3] for s in samples)
        for i,j,sample,gain in samples:
                target=gain if args.gain_policy=='per-sample' else track_gain if args.gain_policy=='per-track' else common
                sample=dict(sample,pcm=[round(x*target/gain) for x in sample['pcm']])
                assert max(map(abs,sample['pcm']),default=0)<=28672,'preamp exceeds safe peak'
                pcm,loop,_=brr.prepare(sample);old,_=brr.encode_filter_zero(pcm,loop);new,loop_byte=brr_quality.encode(pcm,loop)
                assert len(old)==len(new)
                decoded=brr_quality.decode(new)
                if loop is not None:
                    again=brr_quality.decode(new[loop_byte:],(decoded[-1],decoded[-2]))
                    assert again==decoded[loop:],'BRR loop history mismatch'
                row=dict(track=track,instrument=i,sample=j,bytes=len(new),gain=target,baseline_snr=snr(pcm,brr.decode(old)),predictive_snr=snr(pcm,decoded),filters=sorted({(new[k]>>2)&3 for k in range(0,len(new),9)}))
                rows.append(row);bank.extend(new);print(json.dumps(row),flush=True)
        (out/(track+'.brr')).write_bytes(bank)
    (out/'report.json').write_text(json.dumps(dict(gain_policy=args.gain_policy,samples=rows,elapsed_seconds=time.monotonic()-start),indent=2)+'\n')

if __name__=='__main__':main()
