from pathlib import Path
import hashlib,json,os,re,subprocess
r=Path(__file__).resolve().parents[1];cc='C:/msys64/mingw64/bin/gcc.exe'
env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/horde_rules.c','src/game_ui.c','src/cold.c','src/save.c','-o','build/horde_rules.exe'],cwd=r,env=env,check=True)
p=subprocess.run([str(r/'build/horde_rules.exe')],cwd=r,env=env,capture_output=True,text=True,check=True)
print(p.stdout);peak=int(re.search(r'reaches (\d+) real bodies',p.stdout)[1]);assert peak>96
files=['tests/horde_rules.c','tests/run_horde_rules.py','src/game.c','src/game.h','src/packs.inc','src/cold.c','src/game_ui.c']
(r/'build/horde-rules-report.json').write_text(json.dumps({'status':'passed','natural_peak_bodies':peak,'result':p.stdout.strip(),'sources':{f:hashlib.sha256((r/f).read_bytes()).hexdigest()for f in files}},indent=2)+'\n')
