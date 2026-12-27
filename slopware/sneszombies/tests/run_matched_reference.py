from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build';cc='C:/msys64/mingw64/bin/gcc.exe'
env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/matched_reference.c','src/game_ui.c','src/cold.c','src/save.c','-o',str(out/'matched_reference.exe')],cwd=ROOT,env=env,check=True)
subprocess.run([str(out/'matched_reference.exe'),str(out/'matched-initial.bin'),str(out/'matched-host.bin'),str(out/'matched-renders.bin')],cwd=ROOT,env=env,check=True)
a=(out/'matched-host.bin').read_bytes();b=(out/'matched-states.bin').read_bytes();assert len(a)==len(b)==3786*2
for i,(x,y)in enumerate(zip(a,b)):assert x==y,f'case {i//3786} Game offset {i%3786}: portable {x}, native {y}'
message='PASS both 480-update co-op combat benchmarks match portable rules on every final Game byte';print(message)
(out/'matched-reference-report.json').write_text(json.dumps({'status':'passed','rom_sha256':hashlib.sha256((out/'optimized/SNESZombies.sfc').read_bytes()).hexdigest(),'result':message,'state_sha256':hashlib.sha256(b).hexdigest(),'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest()for p in ['src/game.c','tests/matched_reference.c','tests/run_matched_reference.py','tests/matched_perf.lua','build/matched-initial.bin','build/matched-states.bin','build/matched-renders.bin']}},indent=2)+'\n')
