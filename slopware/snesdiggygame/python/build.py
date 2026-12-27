"""Reproducible llvm-mos SNES/SPC700 build. Python 3.10+ and Pillow required."""
from pathlib import Path
import argparse, hashlib, json, os, struct, subprocess, sys

ROOT=Path(__file__).resolve().parents[1]

def run(args, cwd=ROOT):
    subprocess.run([str(a) for a in args],cwd=cwd,check=True)

def compiler(sdk,name):
    ext='.bat' if os.name=='nt' else ''
    path=sdk/'bin'/(name+ext)
    if not path.exists(): raise SystemExit('Compiler not found: '+str(path))
    return path

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--sdk',type=Path,default=Path(os.environ.get('LLVM_MOS_PATH','C:/llvm-mos' if os.name=='nt' else '/opt/llvm-mos')))
    ap.add_argument('--skip-assets',action='store_true')
    ap.add_argument('--variant',choices=('all','regular','ore50x'),default='all')
    args=ap.parse_args();build=ROOT/'build';build.mkdir(exist_ok=True)
    sdk=args.sdk.resolve()
    if not args.skip_assets:run([sys.executable,ROOT/'python/build_assets.py'])
    run([sys.executable,ROOT/'audio/build.py','--sdk',sdk,'--engine-only'])
    sources=['src/mainBankZero.c','src/game_audio.c','audio/host/audio.c','src/game.c','src/render.c','src/lighting.c','src/port/snes.c',
        'shared/port/llvm-mos/lighting.s',
        'shared/port/llvm-mos/startup.s','shared/port/llvm-mos/vectors.s','src/assets/data.s']
    variants=[('regular','SNESDiggyGame',1),('ore50x','SNESDiggyGame-50xOre',50)]
    for variant,stem,multiplier in variants:
        if args.variant not in ('all',variant):continue
        run([compiler(sdk,'mos-common-clang'),'-mcpu=mosw65816','-Os','-flto','-fnonreentrant',
        '-fno-stack-protector','-fdata-sections','-ffunction-sections','-Wall','-Wextra','-Isrc','-Iaudio/build','-DAUDIO_ROM_BANK=4','-DAUDIO_ROM_OFFSET=0x8000',
        '-DORE_VALUE_MULTIPLIER='+str(multiplier),
        '-T','shared/port/llvm-mos/linker.ld','-L'+str(sdk/'mos-platform/common/lib'),
        '-lzero-bss','-lcopy-data','-lcopy-zp-data','-linit-stack','-lc','-lexit-loop',
        '-Wl,-Map,build/'+stem+'.map','-o','build/'+stem+'.sfc',*sources])
        path=build/(stem+'.sfc');rom=bytearray(path.read_bytes())
        assert len(rom)==256*1024, len(rom)
        # draw_view uses an explicit long load into this banked lookup.
        import re
        header=(ROOT/'src/assets/graphics.h').read_text()
        table=list(map(int,re.findall(r'\d+',header.split('= {')[1].split('}')[0])))
        assert rom[0x10000:0x10200]==struct.pack('<256H',*table), 'Banked tile lookup placement'
        terrain=list(map(int,re.findall(r'\d+',header.split('= {')[2].split('}')[0])))
        assert rom[0x10200:0x10a00]==struct.pack('<1024H',*terrain), 'Regional tile lookup placement'
        payload=(ROOT/'audio/build/payload.bin').read_bytes()
        assert rom[0x20000:0x20000+len(payload)]==payload, 'Audio payload ROM placement'
        rom[0x7fc0:0x7fd5]=('SNES DIGGY GAME 50X' if multiplier==50 else 'SNES DIGGY GAME').ljust(21).encode('ascii')
        rom[0x7fdc:0x7fe0]=b'\xff\xff\0\0'
        checksum=sum(rom)&65535
        struct.pack_into('<HH',rom,0x7fdc,checksum^65535,checksum)
        path.write_bytes(rom)
        run([sys.executable,ROOT/'scripts/verify_rom.py',path])
        def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
        sections={}
        for line in (build/(stem+'.map')).read_text().splitlines():
            parts=line.split()
            if len(parts)==5 and parts[-1] in ('.text','.rodata','.data','.graphics',
                    '.tile_lookup','.terrain_lookup','.audio_lo','.audio_hi','.lighting','.header'):
                sections[parts[-1]]=int(parts[2],16)
        code_used=sum(sections[name] for name in ('.text','.rodata','.data'))
        report=dict(variant=variant,rom_sha256=digest(path),rom_bytes=len(rom),checksum=f'{checksum:04X}',
            space=dict(sections=sections,used_bytes=sum(sections.values()),
                free_bytes=len(rom)-sum(sections.values()),code_bank_free_bytes=0x7fc0-code_used),
            engine_sha256=digest(ROOT/'audio/build/engine.spc'),payload_sha256=hashlib.sha256(payload).hexdigest(),
            payload_file_offset=0x20000,payload_bytes=len(payload),
            sources={s:digest(ROOT/s) for s in [*sources,'src/game.h','src/game_audio.h','src/port/snes.h',
                'shared/port/llvm-mos/linker.ld','audio/host/audio.h','audio/protocol.h','audio/build/payload.h',
                'python/build.py','python/build_assets.py','python/cc0_art.py','scripts/verify_rom.py',
                'src/assets/graphics.h','src/assets/graphics.bin','src/assets/lighting.h','src/assets/lighting.bin']},
            engine_build=json.loads((ROOT/'audio/build/engine-build-report.json').read_text()))
        (build/(stem+'-build.json')).write_text(json.dumps(report,indent=2)+'\n')
        print('Built',path,flush=True)

if __name__=='__main__':main()
