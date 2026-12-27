from pathlib import Path
import re,subprocess,json,hashlib,os
r=Path(__file__).resolve().parents[1];accepted=Path(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')).read_text();print(accepted,flush=True)
fields={k.strip():v.strip().split('  ')[0]for line in accepted.splitlines()if '=' in line for k,v in [line.split('=',1)]}
def linux(p):s=str(Path(p).resolve()).replace('\\','/');return '/mnt/'+s[0].lower()+s[2:]
clang=linux(Path(fields['toolchain'])/'clang');work=r/'vendor/diggame';out=r/'build/dig-overlay';out.mkdir(exist_ok=True)
sources=['src/mainBankZero.c','src/game_audio.c','audio/host/audio.c','src/game.c','src/render.c','src/lighting.c','src/port/snes.c','shared/port/llvm-mos/lighting.s','shared/port/llvm-mos/startup.s','shared/port/llvm-mos/vectors.s','src/assets/data.s']
sources.append('shared/port/llvm-mos/audio_unpack.s')
cmd=['wsl','-d','Ubuntu','--cd',linux(work),'--',clang,'--config='+linux(r/'toolchains/native-sdk/bin/zombies-legacy.cfg'),'-mcpu=mosw65816','-Os','-flto=full','-fnonreentrant','-fno-stack-protector','-ffunction-sections','-fdata-sections','-Wall','-Wextra','-Isrc','-Iaudio/build','-DAUDIO_ROM_BANK=4','-DAUDIO_ROM_OFFSET=0x8000','-DORE_VALUE_MULTIPLIER=1','-T','shared/port/llvm-mos/multicart.ld','-lzero-bss','-lcopy-data','-lcopy-zp-data','-linit-stack','-lc','-lexit-loop','-Wl,-Map,'+linux(out/'dig.map'),'-o',linux(out/'dig.elf'),*sources]
subprocess.run(cmd,check=True)
files={str((work/s).relative_to(r)).replace('\\','/'):hashlib.sha256((work/s).read_bytes()).hexdigest()for s in sources+['shared/port/llvm-mos/multicart.ld','audio/build/multicart_audio.h']}
(out/'build-report.json').write_text(json.dumps({'accepted':fields,'elf_sha256':hashlib.sha256((out/'dig.elf').read_bytes()).hexdigest(),'sources':files,'command':cmd},indent=2)+'\n');print('Built Diggy WRAM overlay',flush=True)
