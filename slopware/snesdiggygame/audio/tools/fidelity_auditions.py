"""Create lossless-reference / old-SPC / current-SPC listening comparisons."""
import argparse,html,json,math,wave
from pathlib import Path
from fidelity_compare import ROOT,BUILD,RATE,reference,read_wav,digest,np

def main():
    p=argparse.ArgumentParser();p.add_argument('--current',type=Path,default=BUILD/'fidelity/final-comparison/comparison.json');p.add_argument('--before',type=Path,default=BUILD/'fidelity/baseline-comparison-v2/comparison.json');args=p.parse_args()
    current={r['track']:r for r in json.loads(args.current.read_text())['tracks'] if 'slot' not in r}
    before={r['track']:r for r in json.loads(args.before.read_text())['tracks'] if 'slot' not in r}
    out=BUILD/'fidelity/auditions';out.mkdir(parents=True,exist_ok=True)
    sections=[];reports=[]
    for selected in json.loads((ROOT.parent/'research/audio/music-selection.json').read_text())['music']:
        track=selected['id'];source,meta=reference(selected);duration=meta['nominal_duration']-.03
        values={'Original XM':source[:round(duration*RATE)]};inputs={}
        for label,row in [('Before',before[track]),('Current',current[track])]:
            path=Path(row['capture']);assert digest(path)==row['capture_sha256']
            pcm=read_wav(path);lag=round(row['metrics']['global_delay_seconds']*RATE)
            if lag>=0:pcm=pcm[lag:]
            else:pcm=np.pad(pcm,((-lag,0),(0,0)))
            gain=10**(row['metrics']['fitted_global_gain_db']/20)
            values[label]=pcm[:len(values['Original XM'])]*gain
            inputs[label]=dict(path=str(path),sha256=digest(path),alignment_frames=lag,gain=gain)
        # One extra safety scale for all three; no limiter and no per-instrument
        # normalization. These files are for A/B, not the native ROM loudness.
        peak=max(float(abs(a).max()) for a in values.values());scale=min(1,.95/peak)
        cells=[];files=[]
        for i,(label,pcm) in enumerate(values.items()):
            path=out/f'{track}-{i}.wav';converted=np.rint(pcm*scale*32767).astype('<i2')
            with wave.open(str(path),'wb') as w:
                w.setnchannels(2);w.setsampwidth(2);w.setframerate(RATE);w.writeframes(converted.tobytes())
            cells.append(f'<div><h3>{label}</h3><audio controls preload="none" src="{path.name}"></audio></div>')
            files.append(dict(label=label,path=str(path),sha256=digest(path)))
        a=before[track]['metrics'];b=current[track]['metrics']
        sections.append(f'<section><h2>{html.escape(track)}</h2><p>Spectral error: {a["spectral_convergence"]:.3f} → {b["spectral_convergence"]:.3f}. Lower is closer.</p><div class="row">'+''.join(cells)+'</div></section>')
        reports.append(dict(track=track,reference=meta,inputs=inputs,common_safety_scale=scale,files=files))
    (out/'index.html').write_text('''<!doctype html><meta charset="utf-8"><title>XM and SNES comparison</title>
<style>body{font:17px system-ui;max-width:1100px;margin:40px auto;padding:0 20px;background:#111827;color:#e5e7eb}h1,h2{color:#fafafa}section{border-top:1px solid #475569;padding:20px 0}.row{display:flex;gap:24px;flex-wrap:wrap}h3{font-size:16px}audio{width:310px}</style>
<h1>XM and SNES comparison</h1><p>Original XM render, previous pre-emphasis ROM, and current ROM. The SPC recordings are aligned and level-matched to the original for this comparison. No limiting or individual instrument gain changes were applied here.</p><p>The original ROM captures retain their native volume in the main audition page. Measurements support the improvements; these recordings have not been listened to by the agent.</p>'''+''.join(sections),encoding='utf-8')
    (out/'report.json').write_text(json.dumps(dict(tracks=reports,listened=False),indent=2)+'\n')
    print(out/'index.html')

if __name__=='__main__':main()
