"""Build the reusable audio payload and, optionally, its laboratory ROM."""
import argparse, hashlib, json, os, re, struct, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent
BUILD=ROOT/'build'

def run(cmd, **kw):
    print(' '.join(str(x) for x in cmd),flush=True)
    return subprocess.run([str(x) for x in cmd],cwd=BUILD,check=True,**kw)

def symbols(path):
    result={}
    for line in path.read_text().splitlines():
        m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)(?: = .*)?\s*$',line)
        if m:result[m[2]]=int(m[1],16)
    return result

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def build(sdk, engine_only=False):
    BUILD.mkdir(exist_ok=True)
    run([sys.executable,ROOT/'tools/native_data.py'])
    cc=sdk/'bin/mos-sim-spc700-clang.bat'
    provenance={'sdk':str(sdk),'version':run([cc,'--version'],capture_output=True,text=True).stdout,
        'files':{},'commands':[]}
    provenance['engine_sources']={str(p):digest(p) for p in sorted((ROOT/'engine').glob('*')) if p.is_file()}
    provenance['engine_sources'][str(ROOT/'protocol.h')]=digest(ROOT/'protocol.h')
    provenance['engine_sources'][str(BUILD/'native_data.h')]=digest(BUILD/'native_data.h')
    provenance['engine_sources'][str(BUILD/'sfx_data.h')]=digest(BUILD/'sfx_data.h')
    provenance['arrangement_sources']={str(p):digest(p) for p in sorted((ROOT/'arrangements').glob('*.json'))}
    provenance['conversion_sources']={str(p):digest(p) for p in [ROOT/'sample-policy.json',*[ROOT/'tools'/name for name in ('xm.py','samples.py','brr.py','convert.py','arrange.py','events.py','native_data.py','overlap_policy.py','role_audit.py','sfx_data.py')]]}
    for p in [cc,sdk/'bin/mos-clang.exe',sdk/'bin/ld.lld.exe',sdk/'bin/mos-sim-spc700.cfg',
              *sorted((sdk/'mos-platform/sim-spc700').rglob('*'))]:
        if p.is_file():provenance['files'][str(p)]=digest(p)
    for name,extra in [('engine',[])]:
        sources=['main.c','start.s','envelope.s','vibrato.s','mix.s','pitch.s','channel.s','output.s','context.s']
        cmd=[cc,'-Os','-mlto-zp=208',*extra,'-o',name+'.spc',*[ROOT/'engine'/p for p in sources],
             '-I'+str(BUILD),'-T',ROOT/'engine/link.ld','-L'+str(ROOT/'engine'),'-Wl,-Map,'+name+'.map','-save-temps']
        provenance['commands'].append([str(x) for x in cmd]);run(cmd)
        raw=(BUILD/(name+'.spc')).read_bytes()
        assert len(raw)==65920,len(raw)
        assert raw[0x1016c]==0x20,'Snapshot must disable echo before SPC entry'
        run([sdk/'bin/llvm-objdump.exe','-d',BUILD/(name+'.spc.elf')],stdout=(BUILD/(name+'.asm')).open('w'))
    provenance['snapshots']=[]
    raw=(BUILD/'engine.spc').read_bytes();sym=symbols(BUILD/'engine.map')
    addresses={k:sym['snapshot_'+k] for k in ('mode','mute')}
    for address in addresses.values():
        assert (0x200<=address<0xf600 or 0x20<=address<sym['__zp_bss_start']) and raw[256+address]==0
        assert not sym['__bss_start']<=address<sym['__bss_end']
    for name,mode in [('diagnostic',1),('devhell2',2),('devhell1',3),('ognomo-7basement',4),('my-street',5)]:
        variants=[('',0)]
        if name!='diagnostic':variants += [(f'-slot{v}',63^(1<<v)) for v in range(6)]+[('-muted',63)]
        for suffix,mask in variants:
            variant=bytearray(raw);variant[256+addresses['mode']]=mode;variant[256+addresses['mute']]=mask
            path=BUILD/(name+suffix+'.spc');path.write_bytes(variant)
            changed={i for i,(a,b) in enumerate(zip(raw,variant)) if a!=b}
            expected={256+addresses['mode']}|({256+addresses['mute']} if mask else set())
            assert changed==expected,'Snapshot must use byte-identical engine code and data outside configuration'
            provenance['snapshots'].append({'file':path.name,'sha256':digest(path),
                'source':'engine.spc','mode':mode,'mute_mask':mask,'spc_config_addresses':addresses})
        (BUILD/(name+'.map')).write_bytes((BUILD/'engine.map').read_bytes())
        # These old per-variant code artifacts are obsolete: snapshots now share
        # the one engine ELF/assembly, with only configuration bytes changed.
        for suffix in ('.spc.elf','.asm'):(BUILD/(name+suffix)).unlink(missing_ok=True)
    sym=symbols(BUILD/'engine.map');raw=(BUILD/'engine.spc').read_bytes()
    entry=struct.unpack_from('<H',raw,0x25)[0];end=sym['__payload_end']
    assert entry==sym['_start'] and 0x200<=entry<end<=0xf600
    ram=raw[256:65792]
    # Include all BSS, even trailing zeros. Never infer initialized extent from nonzero bytes.
    payload=ram[0x20:0xf0]+ram[0x200:end]
    (BUILD/'payload.h').write_text(f'#define SPC_ENTRY {entry}u\n#define SPC_PAYLOAD_SIZE {end-0x200}u\n')
    (BUILD/'payload.bin').write_bytes(payload)
    # Place the payload across the $01:FFFF -> $02:8000 boundary on purpose.
    (BUILD/'payload.s').write_text('.section .payload,"a",@progbits\n.incbin "payload.bin"\n')
    provenance['payload']={'entry':entry,'end_including_bss':end,'bytes':len(payload),'sha256':digest(BUILD/'payload.bin')}
    (BUILD/('engine-build-report.json' if engine_only else 'build-report.json')).write_text(json.dumps(provenance,indent=2)+'\n')
    if not engine_only:build_host(sdk)

def build_host(sdk):
    """Rebuild only the SNES host against the verified existing SPC image."""
    provenance=json.loads((BUILD/'build-report.json').read_text())
    raw=(BUILD/'engine.spc').read_bytes();sym=symbols(BUILD/'engine.map')
    payload=(BUILD/'payload.bin').read_bytes();end=sym['__payload_end']
    assert payload==raw[256+0x20:256+0xf0]+raw[256+0x200:256+end], 'Stale SPC upload payload'
    assert digest(BUILD/'payload.bin')==provenance['payload']['sha256']
    host=sdk/'bin/mos-common-clang.bat'
    cmd=[host,'-mcpu=mosw65816','-Os','-flto','-fnonreentrant','-fno-stack-protector',
         '-ffunction-sections','-fdata-sections','-Wall','-Wextra','-DAUDIO_TEST_HOOKS=1','-I'+str(BUILD),
         '-T',ROOT/'testrom/link.ld','-L'+str(sdk/'mos-platform/common/lib'),
         '-lzero-bss','-lcopy-data','-lcopy-zp-data','-linit-stack','-lc','-lexit-loop',
         '-Wl,-Map,testrom.map','-o','audio-lab.sfc',ROOT/'testrom/main.c',ROOT/'host/audio.c',
         ROOT/'testrom/start.s',ROOT/'testrom/vectors.s','payload.s']
    provenance['commands']=[c for c in provenance['commands'] if '-mcpu=mosw65816' not in c]
    provenance['commands'].append([str(x) for x in cmd]);run(cmd)
    rom=bytearray((BUILD/'audio-lab.sfc').read_bytes());assert len(rom)==131072
    rom[0x7fdc:0x7fe0]=b'\xff\xff\0\0';checksum=sum(rom)&65535
    struct.pack_into('<HH',rom,0x7fdc,checksum^65535,checksum)
    (BUILD/'audio-lab.sfc').write_bytes(rom)
    assert rom[0xff80:0xff80+len(payload)]==payload
    provenance['host_sources']={str(ROOT/p):digest(ROOT/p) for p in ('testrom/main.c','testrom/load.inc','host/audio.c','host/audio.h','protocol.h','testrom/start.s','testrom/vectors.s','testrom/link.ld')}
    provenance['rom_sha256']=digest(BUILD/'audio-lab.sfc')
    (BUILD/'build-report.json').write_text(json.dumps(provenance,indent=2)+'\n')
    print('Built',BUILD/'audio-lab.sfc')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sdk',type=Path,default=Path(os.environ.get('LLVM_MOS_PATH','C:/llvm-mos')))
    p.add_argument('--host',choices=('llvm-mos','vbcc'),default='llvm-mos')
    p.add_argument('--host-only',action='store_true',help='Keep the existing SPC engine/data and rebuild only host ROMs')
    p.add_argument('--engine-only',action='store_true',help='Build the reusable SPC payload without a laboratory ROM')
    args=p.parse_args()
    if args.host_only:build_host(args.sdk.resolve())
    else:build(args.sdk.resolve(),engine_only=args.engine_only)
    if args.host=='vbcc' and not args.engine_only:
        from build_vbcc import build_vbcc
        build_vbcc(Path(os.environ.get('VBCC','C:/vbcc65816/vbcc65816/vbcc65816_win/vbcc')))
