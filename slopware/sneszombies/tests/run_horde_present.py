"""Exercise real hardware sprite output for the high-population cartridge."""
from pathlib import Path
import argparse,hashlib,json,os,shutil
from run_multicart_perf import ROOT,mapping,lua_symbols,run

ap=argparse.ArgumentParser();ap.add_argument('--collection',action='store_true');args=ap.parse_args()
label='collection'if args.collection else'standalone'
out=ROOT/'build/horde-present'/label;out.mkdir(parents=True,exist_ok=True)
source=ROOT/('build/multicart/SNESCollection.sfc'if args.collection else'build/optimized/SNESZombies.sfc')
digest=hashlib.sha256(source.read_bytes()).hexdigest()
rom=out/'horde.sfc';shutil.copyfile(source,rom)
lua_symbols(out/'symbols.lua',mapping(ROOT/'build/optimized/SNESZombies.map'))
env=os.environ.copy();env['SNES_ZOMBIES_ROOT']=ROOT.as_posix();env['SNES_HORDE_OUT']=out.as_posix()
(out/'result.txt').unlink(missing_ok=True)
run(ROOT/'tests/horde_present.lua',rom,env)
message=(out/'result.txt').read_text();print(message);assert message.rstrip().splitlines()[-1].startswith('PASS')
assert hashlib.sha256(source.read_bytes()).hexdigest()==digest
files=['tests/horde_present.lua','tests/run_horde_present.py','src/game.c','src/packs.inc','src/render.c','platform/packs.s','platform/simulation.s','tools/assets.py','tools/batch.py']
(out/'report.json').write_text(json.dumps({'status':'passed','rom_sha256':digest,'result':message,'sources':{f:hashlib.sha256((ROOT/f).read_bytes()).hexdigest()for f in files}},indent=2)+'\n')
