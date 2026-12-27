from pathlib import Path
import os,subprocess
r=Path(__file__).resolve().parents[1];cc='C:/msys64/mingw64/bin/gcc.exe';env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/pack_model.c','src/game_ui.c','src/cold.c','src/save.c','-o','build/pack-model.exe'],cwd=r,env=env,check=True)
subprocess.run([str(r/'build/pack-model.exe')],cwd=r,env=env,check=True)
