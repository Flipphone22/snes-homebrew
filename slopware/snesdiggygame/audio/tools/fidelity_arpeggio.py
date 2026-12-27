"""Measure My Street voice-sharing alternatives without rebuilding either ROM."""
import json,os,struct,subprocess,sys
from pathlib import Path
from fidelity_compare import ROOT,BUILD,reference,isolate_channels,read_wav,compare,digest
sys.path.insert(0,str(ROOT))
from build import symbols

def main():
    out=BUILD/'fidelity/arpeggio-sweep';out.mkdir(parents=True,exist_ok=True)
    sym=symbols(BUILD/'engine.map');start=sym['native_render_all'];ticks=sym['native_ticks']
    needle=bytes([0xe5,ticks&255,ticks>>8,0x28,1,0xf0,3,0xfa,0x0d,0x0c])
    raw=(BUILD/'my-street.spc').read_bytes();region=raw[256+start:256+start+120]
    assert region.count(needle)==1
    address=256+start+region.index(needle)+4
    selected=next(t for t in json.loads((ROOT.parent/'research/audio/music-selection.json').read_text())['music'] if t['id']=='my-street')
    renderer=ROOT.parent.parent/'snes-Celeste/spc700/spc2wav.exe';env=os.environ.copy();env['PATH']='C:/cygwin64/bin;'+env['PATH']
    rows=[]
    for slot,channels in [(None,None),(3,[4,5]),(4,[6,7])]:
        name='my-street'+('' if slot is None else '-slot'+str(slot))
        source=BUILD/(name+'.spc');original,meta=reference(selected if slot is None else isolate_channels(selected,channels,name))
        for mask in [0,1,2,4,8,255]:
            data=bytearray(source.read_bytes());assert data[address]==1;data[address]=mask
            spc=out/f'{name}-mask{mask}.spc';spc.write_bytes(data);wav=spc.with_suffix('.wav')
            command=[str(renderer),str(spc),str(wav),'220'];subprocess.run(command,env=env,check=True,capture_output=True)
            result=compare(original,read_wav(wav),meta['nominal_duration'])
            row=dict(slot=slot,mask=mask,baseline_sha256=digest(source),spc_sha256=digest(spc),wav_sha256=digest(wav),command=command,metrics=result)
            rows.append(row);print(slot,mask,result['spectral_convergence'],result['active_log_spectral_mae_db'],flush=True)
    (out/'report.json').write_text(json.dumps(dict(engine_sha256=digest(BUILD/'engine.spc'),patch_file_offset=address,patch_ram_address=address-256,renderer_sha256=digest(renderer),cases=rows,listened=False,scope='Only the existing tick-selection mask is patched. Masks 1/2/4/8 alternate every 1/2/4/8 tracker ticks; 0 prefers A; 255 mostly prefers B. Silent-member fallback remains active.'),indent=2)+'\n')

if __name__=='__main__':main()
