"""Render each new effect through the actual SPC700/DSP, and a listening reel."""
import array
import hashlib
import json
import math
import subprocess
import wave
from pathlib import Path
from sfx_data import NAMES

ROOT=Path(__file__).resolve().parents[1]


def main():
    out=ROOT/'build/sfx-previews';out.mkdir(exist_ok=True)
    engine=ROOT/'build/engine.spc'
    renderer=ROOT/'build/renderer/spc-host-render.exe'
    reports=[];reel=array.array('h')
    for effect,name in enumerate(NAMES):
        token=0;events=['half_cycle,port,value']
        def command(seconds,op,a=0,b=0):
            nonlocal token
            token+=1;t=round(seconds*2048000)
            for port,value in ((2,a),(3,b),(1,op),(0,token)):
                events.append(f'{t},{port},{value}');t+=64
        command(.02,16,0);command(.04,8,64)
        if effect in (8,9):
            command(.1,15,1 if effect==8 else 2);command(1.1,15,0)
        else:command(.1,5,effect,8)
        ports=out/(name+'.csv');ports.write_text('\n'.join(events)+'\n')
        target=out/(name+'.wav')
        result=json.loads(subprocess.check_output([str(renderer),str(engine),str(ports),str(target),'1.5'],text=True))
        assert result['commands']==result['acknowledged'] and result['final_status']==0,result
        with wave.open(str(target),'rb') as f:
            assert (f.getframerate(),f.getnchannels(),f.getsampwidth())==(32000,2,2)
            pcm=array.array('h',f.readframes(f.getnframes()))
        peak=max(map(abs,pcm));rms=math.sqrt(sum(v*v for v in pcm)/len(pcm))
        assert 100<peak<32767 and rms>10,(name,peak,rms)
        assert max(map(abs,pcm[-6400:]))<64,(name,'effect did not release')
        reports.append(dict(id=effect,name=name,file=target.name,peak=peak,rms=rms,
                            reel_start_seconds=len(reel)/64000,engine_reply=result))
        reel.extend(pcm)
    with wave.open(str(out/'all-sfx.wav'),'wb') as f:
        f.setparams((2,2,32000,0,'NONE','not compressed'));f.writeframes(reel.tobytes())
    cards=''.join(f'<section><h2>{r["id"]}: {r["name"].replace("-", " ")}</h2>'
                  f'<audio controls preload="none" src="{r["file"]}"></audio></section>' for r in reports)
    (out/'index.html').write_text('<!doctype html><html lang="en"><meta charset="utf-8">'
        '<meta name="viewport" content="width=device-width, initial-scale=1">'
        '<title>SNES Diggy Game sounds</title><style>body{font:17px system-ui;background:#18242c;'
        'color:#eef3ed;max-width:700px;margin:40px auto;padding:20px}h2{font-size:18px}'
        'section{margin:24px 0}audio{width:100%}a{color:#ffe07a}</style>'
        '<h1>SNES Diggy Game sounds</h1><p>Each sound at its in-game level. '
        'The drill and jet previews run for one second, then release.</p>'
        '<p><a href="all-sfx.wav">Play the complete listening reel</a></p>'+cards+'</html>',encoding='utf-8')
    (out/'report.json').write_text(json.dumps(dict(
        engine_sha256=hashlib.sha256(engine.read_bytes()).hexdigest(),
        provenance='Actual SPC700/DSP execution, host commands supplied by this script; no preview normalization',
        human_listening_approved=False,effects=reports),indent=2)+'\n')
    print('PASS all 13 actual SPC sound previews: non-silent, unclipped, released;',out/'all-sfx.wav')


if __name__=='__main__':main()
