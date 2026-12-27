"""Full-loop resident song execution and actual SPC captures."""
import argparse, array, json, math, os, re, subprocess, sys, uuid, wave
from pathlib import Path
from build import ROOT, BUILD, build, symbols, digest

def main():
    p=argparse.ArgumentParser();p.add_argument('--no-build',action='store_true')
    p.add_argument('--host',choices=('llvm-mos','vbcc'),default='llvm-mos')
    tracks=['my-street','ognomo-7basement','devhell1','devhell2']
    p.add_argument('--tracks',nargs='+',choices=tracks,default=tracks[::-1])
    args=p.parse_args()
    if not args.no_build:
        build(Path(os.environ.get('LLVM_MOS_PATH','C:/llvm-mos')))
        if args.host=='vbcc':
            from build_vbcc import build_vbcc
            build_vbcc(Path(os.environ.get('VBCC','C:/vbcc65816/vbcc65816/vbcc65816_win/vbcc')))
    run_id=uuid.uuid4().hex;out=BUILD/'native-runs'/run_id;out.mkdir(parents=True)
    for name,file in [('symbols','testrom.map'),('spc-symbols','engine.map')]:
        s=symbols(BUILD/file)
        if args.host=='vbcc' and name=='symbols':
            s={m[2]:int(m[1],16) for m in re.finditer(r'0x([0-9a-f]+) _(\w+): global reloc', (BUILD/'vbcc.map').read_text())}
        (out/(name+'.lua')).write_text('return {'+','.join(f'{k}={v}' for k,v in s.items())+'}\n')
    env=os.environ.copy();env['DEEP_AUDIO_OUTPUT']=out.as_posix();env['DEEP_AUDIO_RUN']=run_id
    env['DEEP_AUDIO_TRACKS']=','.join(str(tracks.index(t)) for t in args.tracks)
    mesen=Path(env.get('MESEN_PATH',__import__('os').environ.get('MESEN','Mesen.exe')))
    rom=BUILD/('audio-lab-vbcc.sfc' if args.host=='vbcc' else 'audio-lab.sfc')
    payload=(BUILD/'payload.bin').read_bytes()
    assert rom.read_bytes()[0xff80:0xff80+len(payload)]==payload,'Host ROM has stale SPC payload; rebuild'
    cmd=[str(mesen),'--testRunner','--doNotSaveSettings','--timeout=360',
         '--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/native.lua'),str(rom)]
    provenance={'run':run_id,'host':args.host,'tracks':args.tracks,'command':cmd,'rom_sha256':digest(rom),'mesen_sha256':digest(mesen),'captures':[]}
    (out/'provenance.json').write_text(json.dumps(provenance,indent=2))
    result=subprocess.run(cmd,env=env,timeout=390,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
    text=(out/'result.txt').read_text();print(text,flush=True)
    assert text=='run='+run_id+'\nPASS requested resident songs cross complete loop boundaries',out
    assert result.returncode==0
    subprocess.run([sys.executable,ROOT/'tests/reference_check.py',out],check=True)
    env['PATH']='C:/cygwin64/bin;'+env['PATH']
    renderer=Path(env.get('SPC_RENDERER_PATH',str(ROOT.parent.parent/'snes-Celeste/spc700/spc2wav.exe')))
    captures=[]
    for track in args.tracks:
        seconds={'devhell2':25,'devhell1':50,'ognomo-7basement':35,'my-street':220}[track]
        captures.append((track,seconds,None))
        captures.extend((track,seconds,slot) for slot in range(6))
        captures.append((track,seconds,'muted'))
    for track,seconds,solo in captures:
        name=track+('' if solo is None else '-muted' if solo=='muted' else '-slot'+str(solo))
        wav=out/(name+'.wav');spc=BUILD/(name+'.spc')
        cmd=[str(renderer),str(spc),str(wav),str(seconds)]
        subprocess.run(cmd,env=env,check=True,timeout=40)
        with wave.open(str(wav),'rb') as f:
            assert f.getnframes()==seconds*32000 and f.getnchannels()==2 and f.getsampwidth()==2
            samples=array.array('h',f.readframes(f.getnframes()))
        peak=max(abs(x) for x in samples);rms=math.sqrt(sum(x*x for x in samples)/len(samples))
        silent=solo=='muted' or (track=='devhell2' and solo==5)
        if silent:assert peak==0 and rms==0,(name,'expected silence',peak,rms)
        else:assert 50<peak<32767 and rms>1,(name,peak,rms)
        provenance['captures'].append({'track':track,'command':cmd,'spc_sha256':digest(spc),'wav_sha256':digest(wav),
            'solo_slot':solo,'expected_silence':silent,
            'renderer_sha256':digest(renderer),'peak':peak,'rms':rms,'listened':False})
    (out/'provenance.json').write_text(json.dumps(provenance,indent=2))
    (BUILD/'latest-native-run.txt').write_text(str(out)+'\n')
    (BUILD/('latest-native-run-'+args.host+'.txt')).write_text(str(out)+'\n')
    print('PASS full-loop actual SPC captures:',out)

if __name__=='__main__':main()
