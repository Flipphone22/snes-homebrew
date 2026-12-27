from pathlib import Path
import argparse,hashlib,json,os,re,subprocess
root=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser();ap.add_argument('--mesen',required=True)
ap.add_argument('--variant',choices=('regular','ore50x'),default='regular');args=ap.parse_args()
stem='SNESDiggyGame-50xOre' if args.variant=='ore50x' else 'SNESDiggyGame'
out=root/'build'/('mesen-50xOre' if args.variant=='ore50x' else '.')
out.mkdir(parents=True,exist_ok=True)
symbols={}
for line in (root/'build'/(stem+'.map')).read_text().splitlines():
    m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
    if m:symbols[m[2]]=int(m[1],16)
for s in ('g','frame_count','boot_stage','audio_ready'):assert s in symbols,s
for name,value in re.findall(r'#define (LIGHT_MAP_\w+) (\d+)u', (root/'src/assets/lighting.h').read_text()):
    symbols[name.lower()]=int(value)
(out/'symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
env=os.environ.copy();env['DIGGY_ROOT']=str(root).replace('\\','/')
env['DIGGY_OUTPUT']=str(out).replace('\\','/')
env['DIGGY_ORE_MULTIPLIER']='50' if args.variant=='ore50x' else '1'
result=out/'mesen_result.txt'
receipt=out/'mesen-validation.json'
if receipt.exists():receipt.unlink()
if result.exists():result.unlink()
cmd=[args.mesen,'--testRunner','--doNotSaveSettings','--timeout=120',
     '--debug.scriptWindow.allowIoOsAccess=true',str(root/'scripts/mesen_smoke.lua'),str(root/'build'/(stem+'.sfc'))]
proc=subprocess.run(cmd,env=env,timeout=150,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
if not result.exists():raise SystemExit('Mesen did not write a result (exit %s)'%proc.returncode)
text=result.read_text();print(text)
if not text.rstrip().endswith('PASS Mesen ROM smoke test'):raise SystemExit(1)
from PIL import Image
# The final fixture puts all 18 ore types in this unlit rectangle. Verify the
# rendered pixels, not just the light-mask values, are completely black.
with Image.open(out/'lighting_dark_ore.png') as shot:
    assert shot.convert('RGB').crop((0,78,48,174)).getbbox() is None, 'Ore leaked through full darkness'
print('PASS all 18 ore types render completely black outside the light')
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
receipt.write_text(json.dumps(dict(status='passed',variant=args.variant,
    rom_sha256=sha(root/'build'/(stem+'.sfc')),
    sources={name:sha(root/name) for name in ('scripts/run_mesen.py','scripts/mesen_smoke.lua')},
    result_sha256=sha(result),dark_ore_sha256=sha(out/'lighting_dark_ore.png')),
    indent=2)+'\n')
