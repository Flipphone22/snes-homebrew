"""Build a headerless NTSC LoROM with the installed llvm-mos toolchain."""
from pathlib import Path
import argparse,hashlib,json,os,re,struct,subprocess,sys
from check_branches import check as check_branches
ROOT=Path(__file__).resolve().parents[1]
def run(cmd):subprocess.run([str(v) for v in cmd],cwd=ROOT,check=True)
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--sdk',type=Path,default=Path(os.environ.get('LLVM_MOS_PATH','C:/llvm-mos')));args=ap.parse_args();sdk=args.sdk
    (ROOT/'build').mkdir(exist_ok=True)
    run([sys.executable,ROOT/'tools/batch.py'])
    run([sys.executable,ROOT/'tools/bullet_bins.py'])
    run([sys.executable,ROOT/'tools/movement.py'])
    run([sys.executable,ROOT/'tools/crowd.py'])
    check_branches(sdk)
    run([sys.executable,ROOT/'tools/assets.py'])
    run([sys.executable,ROOT/'tools/maps.py'])
    run([sys.executable,ROOT/'tools/stamps.py'])
    run([sys.executable,ROOT/'tools/progression.py'])
    run([sys.executable,ROOT/'tools/audio.py','--sdk',sdk])
    cc=sdk/'bin'/('mos-common-clang.bat' if os.name=='nt' else 'mos-common-clang')
    sources=['src/main.c','src/game.c','src/game_ui.c','src/cold.c','src/save.c','src/render.c','src/snes.c','src/audio.c','platform/startup.s','platform/vectors.s','platform/present.s','platform/graphics.s','platform/collision.s','platform/enemies.s','platform/objects.s','platform/ui.s','platform/world.s','platform/clusters.s','platform/flow.s','platform/steer.s','platform/movement.s','platform/simulation.s','platform/crowd.s','platform/bullets.s','platform/blast.s','platform/shots.s','platform/hits.s','platform/idle.s','platform/hud.s','platform/score.s','platform/grid.s','platform/overlay.s','platform/data.s','build/audio.s','build/stamps.s','build/enemy-batch.s','build/bullet-bins.s','build/vectors-move.s','build/crowd-bounds.s']
    run([cc,'-mcpu=mosw65816','-Os','-flto','-fnonreentrant','-fno-stack-protector','-ffunction-sections','-fdata-sections','-Wall','-Wextra','-DSNES=1','-Isrc','-Ibuild','-T','platform/link.ld','-L'+str(sdk/'mos-platform/common/lib'),'-lzero-bss','-lcopy-data','-lcopy-zp-data','-linit-stack','-lc','-lexit-loop','-Wl,-Map,build/SNESZombies.map','-o','build/SNESZombies.pending.sfc',*sources])
    path=ROOT/'build/SNESZombies.sfc';rom=bytearray((ROOT/'build/SNESZombies.pending.sfc').read_bytes());assert len(rom)==524288,len(rom)
    rom[0x7fdc:0x7fe0]=b'\xff\xff\0\0';checksum=sum(rom)&65535;struct.pack_into('<HH',rom,0x7fdc,checksum^65535,checksum);path.write_bytes(rom)
    graphics=(ROOT/'assets/graphics.bin').read_bytes();assert rom[0x8000:0x8000+len(graphics)]==graphics
    shifts=(ROOT/'assets/zombie-shifts.bin').read_bytes();assert rom[0x18000:0x18000+len(shifts)]==shifts
    maps=(ROOT/'assets/maps.bin').read_bytes();assert rom[0x1a400:0x1a400+len(maps)]==maps
    payload=(ROOT/'build/audio.bin').read_bytes();assert rom[0x10000:0x10000+len(payload)]==payload
    symbols={}
    for line in (ROOT/'build/SNESZombies.map').read_text().splitlines():
        match=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
        if match:symbols[match[2]]=int(match[1],16)
    (ROOT/'build/symbols.lua').write_text('return {'+','.join('%s=%d'%v for v in symbols.items())+'}\n')
    report={'rom':path.name,'bytes':len(rom),'sha256':hashlib.sha256(rom).hexdigest(),'checksum':hex(checksum),'sources':{s:hashlib.sha256((ROOT/s).read_bytes()).hexdigest() for s in sources+['platform/link.ld','src/game.h','src/cold.h','src/snes.h','tools/build.py','tools/check_branches.py','tools/stamps.py','tools/batch.py','tools/bullet_bins.py','tools/movement.py','tools/crowd.py','platform/enemy_batch.template','tools/assets.py','tools/maps.py','tools/progression.py','tools/audio.py','assets/upgrade_rules.json','assets/maps.bin','assets/zombie-shifts.bin']}}
    (ROOT/'build/build-report.json').write_text(json.dumps(report,indent=2)+'\n');print('Built',path)
if __name__=='__main__':main()
