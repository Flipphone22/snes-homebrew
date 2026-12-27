from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build';cc='C:/msys64/mingw64/bin/gcc.exe'
env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/feel_reference.c','src/game_ui.c','src/cold.c','src/save.c','-o',str(out/'feel_reference.exe')],cwd=ROOT,env=env,check=True)
r=subprocess.run([str(out/'feel_reference.exe')],cwd=ROOT,env=env,text=True,capture_output=True);print(r.stdout,r.stderr);assert r.returncode==0
(out/'feel-reference-report.json').write_text(json.dumps({'status':'passed','result':r.stdout.strip(),'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest()for p in ['src/game.c','tests/feel_reference.c','tests/run_feel_reference.py']}},indent=2)+'\n')
