from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess
from run_multicart_perf import ROOT,mapping,lua_symbols,run

ap=argparse.ArgumentParser();ap.add_argument('--collection',action='store_true');args=ap.parse_args()
label='collection'if args.collection else'standalone';out=ROOT/'build/horde-growth'/label;out.mkdir(parents=True,exist_ok=True)
env=os.environ.copy();env['PATH']='C:/msys64/mingw64/bin'+os.pathsep+env['PATH'];env['SNES_ZOMBIES_ROOT']=ROOT.as_posix();env['SNES_HORDE_OUT']=out.as_posix()
subprocess.run(['C:/msys64/mingw64/bin/gcc.exe','-std=c11','-O1','-fpack-struct=1','-Isrc','tests/horde_growth.c','src/game_ui.c','src/cold.c','src/save.c','-o',str(out/'reference.exe')],cwd=ROOT,env=env,check=True)
subprocess.run([str(out/'reference.exe'),str(out/'fixtures.bin')],cwd=ROOT,env=env,check=True)
symbols=mapping(ROOT/'build/optimized/SNESZombies.map');lua_symbols(out/'symbols.lua',symbols)
source=ROOT/('build/multicart/SNESCollection.sfc'if args.collection else'build/optimized/SNESZombies.sfc');digest=hashlib.sha256(source.read_bytes()).hexdigest()
rom=out/'horde.sfc';shutil.copyfile(source,rom);(out/'result.txt').unlink(missing_ok=True)
run(ROOT/'tests/horde_growth.lua',rom,env);message=(out/'result.txt').read_text();print(message);assert message.startswith('PASS')
assert hashlib.sha256(source.read_bytes()).hexdigest()==digest
clocks=int(re.search(r'master_clocks=(\d+)',message)[1]);presents=int(re.search(r'presentations=(\d+)',message)[1]);peak=int(re.search(r'peak=(\d+)',message)[1])
files=['tests/horde_growth.c','tests/horde_growth.lua','tests/run_horde_growth.py','tests/horde_rules.c','src/game.c','src/packs.inc','platform/packs.s','platform/simulation.s','platform/crowd.s']
(out/'report.json').write_text(json.dumps({'status':'passed','rom_sha256':digest,'result':message.strip(),'peak_bodies':peak,'updates':1800,'updates_per_second':1800*60*357366/clocks,'presentations_per_second':presents*60*357366/clocks,'fixture_sha256':hashlib.sha256((out/'fixtures.bin').read_bytes()).hexdigest(),'sources':{f:hashlib.sha256((ROOT/f).read_bytes()).hexdigest()for f in files}},indent=2)+'\n')
