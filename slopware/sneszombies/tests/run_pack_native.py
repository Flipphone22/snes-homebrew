from pathlib import Path
import argparse,hashlib,json,os,shutil,subprocess
from run_multicart_perf import ROOT,mapping,lua_symbols,run
ap=argparse.ArgumentParser();ap.add_argument('--collection',action='store_true');args=ap.parse_args()
p=ROOT/('build/pack-native-collection'if args.collection else'build/pack-native');p.mkdir(exist_ok=True);cc='C:/msys64/mingw64/bin/gcc.exe';env=os.environ.copy();env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH'];env['SNES_ZOMBIES_ROOT']=ROOT.as_posix();env['SNES_PACKS_OUT']=p.as_posix()
subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/pack_native.c','src/game_ui.c','src/cold.c','src/save.c','-o',str(p/'reference.exe')],cwd=ROOT,env=env,check=True)
subprocess.run([str(p/'reference.exe'),str(p/'fixtures.bin')],cwd=ROOT,env=env,check=True)
lua_symbols(p/'symbols.lua',mapping(ROOT/'build/optimized/SNESZombies.map'))
rom=ROOT/('build/multicart/SNESCollection.sfc'if args.collection else'build/optimized/SNESZombies.sfc');digest=hashlib.sha256(rom.read_bytes()).hexdigest();shutil.copyfile(rom,p/'SNESZombies-packs.sfc');(p/'result.txt').unlink(missing_ok=True)
run(ROOT/'tests/pack_native.lua',p/'SNESZombies-packs.sfc',env);message=(p/'result.txt').read_text();print(message);assert message.startswith('PASS');assert hashlib.sha256(rom.read_bytes()).hexdigest()==digest
files=['src/game.c','src/game.h','src/packs.h','src/packs.inc','platform/packs.s','platform/crowd.s','platform/collision.s','platform/simulation.s','platform/steer.s','platform/bullets.s','platform/blast.s','platform/shots.s','tests/pack_native.c','tests/pack_native.lua','tests/run_pack_native.py']
(p/'report.json').write_text(json.dumps({'status':'passed','rom_sha256':digest,'result':message.strip(),'sources':{f:hashlib.sha256((ROOT/f).read_bytes()).hexdigest()for f in files}},indent=2)+'\n')
