"""Run the real game ROM with audio assertions and capture its host command trace."""
import argparse, hashlib, json, os, re, subprocess, sys, uuid
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def symbols(p):
    return {m[2]:int(m[1],16) for m in re.finditer(
        r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)(?: = .*)?\s*$',p.read_text(),re.M)}
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--mesen',default=os.environ.get('MESEN_PATH',__import__('os').environ.get('MESEN','Mesen.exe')))
    ap.add_argument('--variant',choices=('regular','ore50x'),default='regular')
    args=ap.parse_args();run=uuid.uuid4().hex
    out=ROOT/'build/game-audio-runs'/run;out.mkdir(parents=True)
    stem='SNESDiggyGame-50xOre' if args.variant=='ore50x' else 'SNESDiggyGame'
    rom=ROOT/'build'/(stem+'.sfc');spc=ROOT/'audio/build/engine.spc'
    payload=(ROOT/'audio/build/payload.bin').read_bytes()
    assert rom.read_bytes()[0x20000:0x20000+len(payload)]==payload
    for name,path in [('symbols',ROOT/'build'/(stem+'.map')),('spc-symbols',ROOT/'audio/build/engine.map')]:
        values=symbols(path)
        (out/(name+'.lua')).write_text('return {'+','.join(f'{k}={v}' for k,v in values.items())+'}\n')
    # Derive packed Game offsets from its C declaration, not duplicated constants.
    source=out/'offsets.c'
    fields=('x','y','vy','fall_y','depth','state','drill','jet_booster','dirty','dead_timer','stations','return_station','pause_item','core_recovered')
    source.write_text('#include <stdio.h>\n#include <stddef.h>\n#include "game.h"\nint main(void){puts("return {");'+
        ''.join(f'printf("{f}=%u,",(unsigned)offsetof(Game,{f}));' for f in fields)+'puts("}");}\n')
    cc=Path(os.environ.get('HOST_CC','C:/msys64/mingw64/bin/gcc.exe'))
    env=os.environ.copy();env['PATH']=str(cc.parent)+os.pathsep+env['PATH']
    exe=out/'offsets.exe'
    subprocess.run([str(cc),'-I'+str(ROOT/'src'),str(source),'-o',str(exe)],check=True,env=env)
    (out/'offsets.lua').write_text(subprocess.check_output([str(exe)],env=env,text=True))
    (out/'capture.spc').write_bytes(spc.read_bytes())
    script=ROOT/'scripts/game_audio.lua'
    cmd=[args.mesen,'--testRunner','--doNotSaveSettings','--timeout=120',
         '--debug.scriptWindow.allowIoOsAccess=true',str(script),str(rom)]
    env.update(DEEP_AUDIO_OUTPUT=out.as_posix(),DEEP_AUDIO_RUN=run)
    provenance=dict(run=run,variant=args.variant,command=cmd,rom_sha256=digest(rom),
        engine_sha256=digest(spc),test_sha256=digest(script),mesen_sha256=digest(Path(args.mesen)))
    (out/'provenance.json').write_text(json.dumps(provenance,indent=2)+'\n')
    result=subprocess.run(cmd,env=env,timeout=150,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
    message=(out/'result.txt').read_text();print(message,flush=True)
    assert result.returncode==0 and message.endswith('PASS gameplay audio integration'),out
    subprocess.run([sys.executable,str(ROOT/'audio/tools/render_context.py'),str(out)],check=True)
    (ROOT/'build'/('latest-game-audio-'+args.variant+'.txt')).write_text(str(out)+'\n')
    print('PASS gameplay audio execution:',out)
if __name__=='__main__':main()
