from pathlib import Path
import os,subprocess,json,hashlib
ROOT=Path(__file__).resolve().parents[1]
cc=os.environ.get('HOST_CC','C:/msys64/mingw64/bin/gcc.exe' if os.name=='nt' else 'cc')
if os.name=='nt':
    import ctypes
    ctypes.windll.kernel32.SetErrorMode(0x0001|0x0002)
    os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
subprocess.run([cc,'-std=c11','-O1','-g','-Wall','-Wextra','-Wno-misleading-indentation','-fpack-struct=1','-Isrc','src/game.c','src/game_ui.c','src/cold.c','src/save.c','tests/game_test.c','-o','build/game_test.exe'],cwd=ROOT,check=True)
result=subprocess.run([str(ROOT/'build/game_test.exe'),str(ROOT/'build/offsets.lua')],cwd=ROOT,capture_output=True,text=True)
print(result.stdout,end='')
if result.returncode:
    print(result.stderr,end='');raise SystemExit(result.returncode)
(ROOT/'build/native-report.json').write_text(json.dumps({'status':'passed','result':result.stdout.strip(),'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest() for p in ['src/game.c','src/game.h','src/game_ui.c','src/cold.c','src/cold.h','src/save.c','assets/maps.h','assets/progression.h','assets/upgrade_rules.json','tests/game_test.c']}},indent=2)+'\n')
