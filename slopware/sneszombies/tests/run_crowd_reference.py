from pathlib import Path
import os,subprocess,json,hashlib
r=Path(__file__).resolve().parents[1];cc='C:/msys64/mingw64/bin/gcc.exe';env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/crowd_reference.c','src/game_ui.c','src/cold.c','src/save.c','-o','build/crowd_reference.exe'],cwd=r,env=env,check=True)
p=subprocess.run([str(r/'build/crowd_reference.exe')],cwd=r,env=env,capture_output=True,text=True);print(p.stdout,p.stderr);assert p.returncode==0,p.returncode
(r/'build/crowd-reference-report.json').write_text(json.dumps({'status':'passed','result':p.stdout.strip(),'sources':{f:hashlib.sha256((r/f).read_bytes()).hexdigest() for f in ['src/game.c','tests/crowd_reference.c','tests/run_crowd_reference.py']}},indent=2))
