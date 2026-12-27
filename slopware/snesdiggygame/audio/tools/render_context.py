"""Capture an actual SPC engine replaying an isolated Mesen host-port trace."""
import argparse,array,json,math,subprocess,wave
from pathlib import Path
from build_renderer import ROOT,BUILD,build_renderer,digest

def render_context(out):
    exe=BUILD/'spc-host-render.exe';report_path=BUILD/'build-report.json'
    source=ROOT/'tools/host_render.cpp'
    if not exe.exists() or not report_path.exists():build_renderer()
    build=json.loads(report_path.read_text())
    if build['renderer_sha256']!=digest(exe) or build['files'].get(str(source))!=digest(source):
        build_renderer();build=json.loads(report_path.read_text())
    capture=json.loads((out/'port-capture.json').read_text())
    assert capture['port_writes']>0 and capture['ready_half_cycle']>0
    seconds=math.ceil(capture['duration_half_cycles']/2048000)+1
    wav=out/'transition.wav';spc=out/'capture.spc';ports=out/'host-ports.csv'
    cmd=[str(exe),str(spc),str(ports),str(wav),str(seconds)]
    replay=json.loads(subprocess.check_output(cmd,text=True,timeout=60))
    assert replay['commands']>0 and replay['commands']==replay['acknowledged']
    assert replay['final_status']==0
    with wave.open(str(wav),'rb') as f:
        assert (f.getframerate(),f.getnchannels(),f.getsampwidth(),f.getnframes())==(32000,2,2,seconds*32000)
        pcm=array.array('h',f.readframes(f.getnframes()))
    peak=max(abs(v) for v in pcm);rms=math.sqrt(sum(v*v for v in pcm)/len(pcm))
    assert 50<peak<32767 and rms>1,(peak,rms)
    report=dict(command=cmd,replay=replay,spc_sha256=digest(spc),ports_sha256=digest(ports),
        wav_sha256=digest(wav),peak=peak,rms=rms,renderer=build,
        provenance='Actual SPC700/S-DSP execution with recorded SNES CPU port writes; no source-XM synthesis',
        time_quantization='Port writes rounded down to native 32000 Hz sample boundaries; error below 32 SPC clocks',
        listened=False)
    (out/'transition-capture.json').write_text(json.dumps(report,indent=2)+'\n')
    print('PASS actual SPC host-command capture:',wav,flush=True)
    return report

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('out',type=Path)
    render_context(p.parse_args().out.resolve())
