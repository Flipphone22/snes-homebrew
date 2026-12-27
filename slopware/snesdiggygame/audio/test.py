"""Build, run an isolated full-SNES smoke test, and render actual SPC audio."""
import argparse, array, hashlib, json, math, os, re, subprocess, sys, uuid, wave
from pathlib import Path
from build import ROOT, BUILD, build, symbols, digest

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--sdk',type=Path,default=Path(os.environ.get('LLVM_MOS_PATH','C:/llvm-mos')))
    p.add_argument('--mesen',type=Path,default=Path(os.environ.get('MESEN_PATH',__import__('os').environ.get('MESEN','Mesen.exe'))))
    p.add_argument('--renderer',type=Path,default=Path(os.environ.get('SPC_RENDERER_PATH',str(ROOT.parent.parent/'snes-Celeste/spc700/spc2wav.exe'))))
    p.add_argument('--no-build',action='store_true')
    p.add_argument('--host',choices=('llvm-mos','vbcc'),default='llvm-mos')
    p.add_argument('--diagnostic-only',action='store_true',help='Fast protocol fixture loop; skip full native songs and conversion checks')
    p.add_argument('--extended',action='store_true',help='Also hold six depth mixes across complete source loops in all six directions; long run')
    p.add_argument('--held-jobs',type=int,choices=range(1,7),default=1,help='Concurrent independent cases in the extended held matrix')
    args=p.parse_args()
    assert not(args.diagnostic_only and args.extended)
    # All child suites use the same explicit tool overrides as the smoke run.
    os.environ['MESEN_PATH']=str(args.mesen.resolve())
    os.environ['SPC_RENDERER_PATH']=str(args.renderer.resolve())
    if not args.no_build:
        build(args.sdk.resolve())
        if args.host=='vbcc':
            from build_vbcc import build_vbcc
            build_vbcc(Path(os.environ.get('VBCC','C:/vbcc65816/vbcc65816/vbcc65816_win/vbcc')))
    run_id=uuid.uuid4().hex;out=BUILD/'runs'/run_id;out.mkdir(parents=True)
    s=symbols(BUILD/'testrom.map')
    rom=BUILD/'audio-lab.sfc'
    if args.host=='vbcc':
        s={m[2]:int(m[1],16) for m in re.finditer(r'0x([0-9a-f]+) _(\w+): global reloc', (BUILD/'vbcc.map').read_text())}
        rom=BUILD/'audio-lab-vbcc.sfc'
    for key in ('debug','audio_ready','audio_completed','audio_status','audio_timeouts','audio_overflow','audio_queued'):assert key in s,key
    (out/'symbols.lua').write_text('return {'+','.join(f'{k}={v}' for k,v in s.items())+'}\n')
    spc_symbols=symbols(BUILD/'engine.map')
    (out/'spc-symbols.lua').write_text('return {'+','.join(f'{k}={v}' for k,v in spc_symbols.items())+'}\n')
    env=os.environ.copy();env['DEEP_AUDIO_OUTPUT']=out.as_posix();env['DEEP_AUDIO_RUN']=run_id
    cmd=[str(args.mesen),'--testRunner','--doNotSaveSettings','--timeout=60',
         '--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/smoke.lua'),str(rom)]
    (out/'provenance.json').write_text(json.dumps({'run_id':run_id,'command':cmd,
        'host':args.host,'rom_sha256':digest(rom),'engine_sha256':digest(BUILD/'engine.spc'),
        'mesen_sha256':digest(args.mesen)},indent=2))
    # subprocess owns just this launched process; timeout never touches another Mesen.
    proc=subprocess.run(cmd,env=env,timeout=75,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
    result=out/'result.txt'
    if not result.exists():raise RuntimeError(f'Mesen exited {proc.returncode} without fresh result: {out}')
    text=result.read_text();print(text,flush=True)
    assert text.startswith('run='+run_id+'\n') and text.endswith('PASS standalone diagnostic smoke suite'),out
    assert proc.returncode==0,proc.returncode
    wav=out/'diagnostic.wav'
    env['PATH']='C:/cygwin64/bin;'+env['PATH']
    render=[str(args.renderer),str(BUILD/'diagnostic.spc'),str(wav),'8']
    subprocess.run(render,env=env,check=True,timeout=30)
    with wave.open(str(wav),'rb') as f:
        assert (f.getnchannels(),f.getsampwidth(),f.getframerate(),f.getnframes())==(2,2,32000,256000)
        samples=array.array('h',f.readframes(f.getnframes()))
    peak=max(abs(x) for x in samples);rms=math.sqrt(sum(x*x for x in samples)/len(samples))
    assert peak>100 and rms>20,'SPC capture is silent'
    assert peak<32767,'SPC diagnostic clips'
    (out/'capture.json').write_text(json.dumps({'command':render,'renderer_sha256':digest(args.renderer),
        'spc_sha256':digest(BUILD/'diagnostic.spc'),'wav_sha256':digest(wav),'peak':peak,'rms':rms,
        'provenance':'Actual SPC700/S-DSP emulation via blargg snes_spc; synthetic diagnostic, not soundtrack',
        'listened':False},indent=2))
    (BUILD/'latest-run.txt').write_text(str(out)+'\n')
    (BUILD/('latest-run-'+args.host+'.txt')).write_text(str(out)+'\n')
    print('PASS actual SPC diagnostic capture:',wav,'peak',peak,'RMS',rms)
    if not args.diagnostic_only:
        subprocess.run([sys.executable,ROOT/'tests/conversion_test.py'],check=True)
        subprocess.run([sys.executable,ROOT/'tests/brr_dsp_test.py'],check=True)
        subprocess.run([sys.executable,ROOT/'native_test.py','--no-build','--host',args.host],check=True)
        subprocess.run([sys.executable,ROOT/'context_test.py','--all-pairs','--host',args.host],check=True)
        subprocess.run([sys.executable,ROOT/'depth_test.py','--all-pairs','--host',args.host],check=True)
        subprocess.run([sys.executable,ROOT/'depth_test.py','--controls','--host',args.host],check=True)
        subprocess.run([sys.executable,ROOT/'depth_test.py','--status','--host',args.host],check=True)
        subprocess.run([sys.executable,ROOT/'depth_test.py','--sfx','--host',args.host],check=True)
        subprocess.run([sys.executable,ROOT/'depth_test.py','--load','--host',args.host],check=True)
        subprocess.run([sys.executable,ROOT/'tools/sample_audit.py'],check=True)
        subprocess.run([sys.executable,ROOT/'tools/artifact_audit.py'],check=True)
        if args.extended:subprocess.run([sys.executable,ROOT/'held_test.py','--all-pairs','--host',args.host,'--jobs',str(args.held_jobs)],check=True)
        subprocess.run([sys.executable,ROOT/'tools/regression_report.py','--host',args.host,*(['--with-held'] if args.extended else [])],check=True)

if __name__=='__main__':main()
