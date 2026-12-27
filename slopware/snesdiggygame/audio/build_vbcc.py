"""vbcc host option; consumes precisely the same linked llvm-mos SPC payload."""
import argparse, json, os, re, struct, subprocess
from pathlib import Path
from build import ROOT, BUILD, digest

def build_vbcc(vbcc):
    env=os.environ.copy();env['VBCC']=str(vbcc);env['PATH']=str(vbcc/'bin')+';'+env['PATH']
    config=BUILD/'vbcc-config'
    config.write_text((vbcc/'config/snes-mini').read_text().replace('-ld=vlink -m ', '-ld=vlink -m -Mvbcc.map '))
    cmd=[str(vbcc/'bin/vc.exe'),'+'+str(config),'-v','-O2','-DAUDIO_TEST_HOOKS=1','-I'+str(BUILD),
         str(ROOT/'testrom/main.c'),str(ROOT/'host/audio.c'),'-o','audio-lab-vbcc.sfc']
    log=subprocess.run(cmd,cwd=BUILD,env=env,capture_output=True,text=True)
    (BUILD/'vbcc-build.log').write_text(log.stdout+log.stderr)
    if log.returncode:raise RuntimeError(log.stdout+log.stderr)
    rom=bytearray((BUILD/'audio-lab-vbcc.sfc').read_bytes());assert len(rom)==32768,len(rom)
    rom.extend(bytes(131072-len(rom)))
    payload=(BUILD/'payload.bin').read_bytes();rom[0xff80:0xff80+len(payload)]=payload
    rom[0x7fc0:0x7fd5]=b'DEEP CORE AUDIO VBCC '.ljust(21)
    rom[0x7fd7]=7;rom[0x7fdc:0x7fe0]=b'\xff\xff\0\0'
    checksum=sum(rom)&65535;struct.pack_into('<HH',rom,0x7fdc,checksum^65535,checksum)
    (BUILD/'audio-lab-vbcc.sfc').write_bytes(rom)
    report={'compiler':str(vbcc),'command':cmd,'payload_sha256':digest(BUILD/'payload.bin'),
            'rom_sha256':digest(BUILD/'audio-lab-vbcc.sfc'),'files':{}}
    for p in [vbcc/'config/snes-mini',*sorted((vbcc/'bin').glob('*.exe')),
              vbcc/'targets/65816-snes/lib/startup-mini.o',vbcc/'targets/65816-snes/lib/libvcs.a']:
        report['files'][str(p)]=digest(p)
    (BUILD/'vbcc-report.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Built',BUILD/'audio-lab-vbcc.sfc')

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--vbcc',type=Path,default=Path(os.environ.get('VBCC','C:/vbcc65816/vbcc65816/vbcc65816_win/vbcc')))
    build_vbcc(p.parse_args().vbcc.resolve())
