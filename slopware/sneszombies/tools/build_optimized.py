"""Rebuild the established 8-bit ABI engine with the accepted compiler."""
from pathlib import Path
from no_sram import adapt
import argparse,hashlib,json,re,struct,subprocess
ROOT=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser();ap.add_argument('--without-axis',action='store_true');args=ap.parse_args()
OUT=ROOT/('build/no-axis'if args.without_axis else'build/optimized');OUT.mkdir(exist_ok=True)
accepted=Path(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')).read_text();print(accepted,flush=True)
fields={k.strip():v.strip().split('  ')[0]for line in accepted.splitlines()if '=' in line for k,v in [line.split('=',1)]}
def linux(p):
 s=str(Path(p).resolve()).replace('\\','/');return '/mnt/'+s[0].lower()+s[2:]
sources=list(json.loads((ROOT/'build/native-base/build-report.json').read_text())['sources'])
sources=[p for p in sources if p.endswith(('.c','.s'))]
for generator in ['tools/pack_assets.py','tools/batch.py']:
 subprocess.run([__import__('sys').executable,str(ROOT/generator)],cwd=ROOT,check=True)
sources+=['platform/packs.s','build/pack-selectors.s']

if args.without_axis:
 s=(ROOT/'platform/simulation.s').read_text().replace(' jsr .Lsim_targets\n','')
 a=s.index(' lda !target_axis\n .byte 0xc9,255,255\n beq .Lsim_targets_general');b=s.index('.Lsim_targets_general:\n',a)+len('.Lsim_targets_general:\n')
 s=s[:a]+s[b:];(OUT/'simulation.s').write_text(s);sources[sources.index('platform/simulation.s')]='build/no-axis/simulation.s'
cmd=['wsl','-d','Ubuntu','--cd',linux(ROOT),'--',linux(Path(fields['toolchain'])/'clang'),
 '--config='+linux(ROOT/'toolchains/native-sdk/bin/zombies-legacy.cfg'),'-mcpu=mosw65816',
 '-Os','-flto=full','-fnonreentrant','-fno-stack-protector','-ffunction-sections','-fdata-sections',
 '-Wall','-Wextra','-DSNES=1','-Isrc','-Ibuild','-T','platform/link.ld',
 '-lzero-bss','-lcopy-data','-lcopy-zp-data','-linit-stack','-lc','-lexit-loop',
 '-Wl,-Map,'+linux(OUT/'SNESZombies.map'),'-o',linux(OUT/'SNESZombies.sfc'),*sources]
subprocess.run(cmd,check=True)
raw=(OUT/'SNESZombies.sfc').read_bytes();assert len(raw)==524288
raw,sram_gate=adapt(raw,OUT/'SNESZombies.map',OUT/'optional-sram',fields)
rom=bytearray(raw)
rom[0x7fdc:0x7fe0]=b'\xff\xff\0\0';checksum=sum(rom)&65535;struct.pack_into('<HH',rom,0x7fdc,checksum^65535,checksum);(OUT/'SNESZombies.sfc').write_bytes(rom)
(OUT/'build-report.json').write_text(json.dumps({'rom': 'SNESZombies.sfc','bytes':len(rom),'sha256':hashlib.sha256(rom).hexdigest(),'accepted':fields,'command':cmd,'optional_sram':sram_gate,'sources':{p:hashlib.sha256((ROOT/p).read_bytes()).hexdigest()for p in sources+['platform/link.ld','src/game.h','src/packs.h','src/packs.inc','src/optional_sram.c','tools/no_sram.py','tools/batch.py','tools/pack_assets.py','tools/build_optimized.py']}},indent=2)+'\n')
print('Built',OUT/'SNESZombies.sfc')
