from pathlib import Path
import hashlib,json,os,subprocess
r=Path(__file__).resolve().parents[1];cc='C:/msys64/mingw64/bin/gcc.exe';env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/laundry_rules.c','src/game_ui.c','src/cold.c','src/save.c','-o','build/laundry_rules.exe'],cwd=r,env=env,check=True)
p=subprocess.run([str(r/'build/laundry_rules.exe')],cwd=r,env=env,capture_output=True,text=True);print(p.stdout,p.stderr);assert p.returncode==0,p.returncode
(r/'build/laundry-rules-report.json').write_text(json.dumps({'status':'passed','result':p.stdout.strip(),'sources':{f:hashlib.sha256((r/f).read_bytes()).hexdigest()for f in ['src/game.c','src/game.h','src/game_ui.c','src/cold.c','src/cold.h','tests/laundry_rules.c','tests/run_laundry_rules.py']}},indent=2)+'\n')
