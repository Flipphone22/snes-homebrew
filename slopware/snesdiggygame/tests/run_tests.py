from pathlib import Path
import hashlib,json,os,shutil,subprocess,sys
root=Path(__file__).resolve().parents[1]
cc=os.environ.get('HOST_CC') or shutil.which('gcc') or ('C:/msys64/mingw64/bin/gcc.exe' if os.name=='nt' else 'cc')
os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
out=root/'build';out.mkdir(exist_ok=True)
receipt=out/'host-validation.json'
if receipt.exists():receipt.unlink()
for multiplier in (1,50):
    exe=out/('game_test_%dx'%multiplier+('.exe' if os.name=='nt' else ''))
    subprocess.run([cc,'-std=c11','-O2','-Wall','-Wextra','-Wno-misleading-indentation',
                    '-DORE_VALUE_MULTIPLIER='+str(multiplier),'-Isrc','src/game.c','tests/game_test.c','-o',str(exe)],cwd=root,check=True)
    subprocess.run([str(exe)],cwd=root,check=True)
exe=out/('game_audio_test'+('.exe' if os.name=='nt' else ''))
subprocess.run([cc,'-std=c11','-O2','-Wall','-Wextra','-Isrc','src/game_audio.c','tests/game_audio_test.c','-o',str(exe)],cwd=root,check=True)
subprocess.run([str(exe)],cwd=root,check=True)
subprocess.run([sys.executable,str(root/'tests/assets_test.py')],cwd=root,check=True)
subprocess.run([sys.executable,str(root/'tests/lighting_test.py')],cwd=root,check=True)
subprocess.run([sys.executable,str(root/'scripts/verify_independence.py')],cwd=root,check=True)
subprocess.run([sys.executable,str(root/'tests/release_test.py')],cwd=root,check=True)
sources={}
for folder in ('src','tests','python','scripts','shared','audio/host'):
    for path in sorted((root/folder).rglob('*')):
        if path.is_file() and '__pycache__' not in path.parts:
            sources[path.relative_to(root).as_posix()]=hashlib.sha256(path.read_bytes()).hexdigest()
receipt.write_text(json.dumps(dict(status='passed',sources=sources),indent=2)+'\n')
