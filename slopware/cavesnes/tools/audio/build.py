"""Reproducible build/test/survey entry point; all dependencies/artifacts on G:.

Exit 2 means the complete soundtrack cannot be emitted faithfully. Individual
valid conversions and every rejection are retained in out/audio-faithful.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import subprocess
import sys
import array
import urllib.request
from build_driver import build as build_driver
from survey import survey

ROOT=Path(__file__).resolve().parents[2]
REFERENCE=ROOT.parent/'reference'
PINS={'wla-dx':('https://github.com/vhelin/wla-dx.git','7ae11df1657dafab1f5fa662889d005709fec15e'),
      'game-music-emu':('https://github.com/libgme/game-music-emu.git','f68963b1de0633149b05732113d3c3113c6f63a1')}
REFERENCE_PACKAGES=[
    ('libopenmpt0_0.6.1-1_amd64.deb','universe/libo/libopenmpt','7e2d745b442e2776f8fc563bba20079f0a38fab0ef70ff4c2acdcc96604222a2'),
    ('libmpg123-0_1.29.3-1ubuntu0.1_amd64.deb','main/m/mpg123','a71e502ddd867536a4dbde5dee9d1154faeca369fc9e274e8b98331641a2dd26'),
    ('libvorbisfile3_1.3.7-1build2_amd64.deb','main/libv/libvorbis','e8ccb1bd8dec2c2b9c9a11b4b37ce58356848a6f0fb3e55070bfe563e19212de')]


def run(args, **kwargs):
    subprocess.run(list(map(str,args)),check=True,**kwargs)


def it_reference():
    for filename,pool,digest in REFERENCE_PACKAGES:
        package=REFERENCE/filename
        if not package.exists():
            urllib.request.urlretrieve('https://archive.ubuntu.com/ubuntu/pool/'+pool+'/'+filename,package)
        if hashlib.sha256(package.read_bytes()).hexdigest()!=digest:
            raise SystemExit(str(package)+': reference package fingerprint mismatch')
        run(['dpkg-deb','-x',package,REFERENCE/'openmpt'])
    run([sys.executable,ROOT/'tools/audio/test_it_reference.py'])
    return json.loads((ROOT/'out/audio-it-reference/reference.json').read_text())


def dependency(name):
    url,revision=PINS[name]
    folder=REFERENCE/name
    if not folder.exists():
        run(['git','clone','--no-checkout',url,folder])
        run(['git','-C',folder,'checkout','--detach',revision])
    actual=subprocess.check_output(['git','-C',str(folder),'rev-parse','HEAD'],text=True).strip()
    if actual!=revision:raise SystemExit(f'{folder}: expected {revision}, found {actual}; refusing unpinned tools')
    # Compare source blobs directly. This avoids a whole Windows checkout's
    # index refresh through /mnt/g and accepts harmless checkout CRLF changes.
    tree=subprocess.check_output(['git','-C',str(folder),'ls-tree','-rz',revision])
    records=[]
    for entry in tree.split(b'\0'):
        if not entry:continue
        info,path=entry.split(b'\t',1);name=path.decode()
        if name.split('/')[0] in ('tests','doc','.github'):continue
        if not(name.endswith(('.c','.cpp','.h')) or name.endswith('CMakeLists.txt')):continue
        records.append((info.split()[2].decode(),name))
    blobs=subprocess.check_output(['git','-C',str(folder),'cat-file','--batch'],
                                  input=('\n'.join(oid for oid,name in records)+'\n').encode())
    position=0
    for oid,name in records:
        end=blobs.index(b'\n',position);size=int(blobs[position:end].split()[-1]);position=end+1
        original=blobs[position:position+size];position+=size+1
        actual=(folder/name).read_bytes()
        if actual.replace(b'\r\n',b'\n')!=original.replace(b'\r\n',b'\n'):
            raise SystemExit(f'{folder/name}: tracked dependency edit; reference qualification refused')
    return folder


def smoke_songs(reports,driver):
    output=ROOT/'out/audio-faithful/smoke';output.mkdir(parents=True,exist_ok=True)
    results=[]
    converter=ROOT/'tools/smconv-faithful/smconv'
    for report in reports:
        if report['status']!='converted':continue
        name=report['song'];spc=output/(name+'.spc');state=output/(name+'.ram')
        log=subprocess.run([str(converter),'-o',str(spc),report['source']],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        (output/(name+'.log')).write_bytes(log.stdout)
        if log.returncode:raise SystemExit(f'{name}: standalone SPC conversion disagrees with bank conversion')
        data=bytearray(spc.read_bytes())
        start=0x400+driver['driver_bytes'];end=driver['module_base']
        data[0x100+start:0x100+end]=bytes([0xa5])*(end-start)
        spc.write_bytes(data)
        run([ROOT/'out/audio-driver/spc-runner',spc,state,250]) # eight seconds
        ram=state.read_bytes()
        if ram[start:end]!=bytes([0xa5])*(end-start):raise SystemExit(name+': driver/module guard region corrupted')
        pcm=array.array('h');pcm.frombytes(Path(str(state)+'.pcm').read_bytes())
        if not any(pcm):raise SystemExit(name+': silent eight-second music render')
        if ram[driver['symbols']['STATUS']]&16:raise SystemExit(name+': player rejected generated module')
        results.append(dict(song=name,status='passed',seconds=8,peak=max(map(abs,pcm)),guard_intact=True,
                            source_sha256=report['source_sha256'],bank_sha256=report['bank_sha256']))
        print(name+': eight-second SPC execution passed',flush=True)
    (output/'smoke.json').write_text(json.dumps(dict(driver_sha256=driver['driver_sha256'],songs=results),indent=2)+'\n')
    return results


def main():
    p=argparse.ArgumentParser()
    p.add_argument('--inventory-only',action='store_true',help='write voice inventory without qualifying conversions')
    p.add_argument('--rebuild-tools',action='store_true',help='recompile WLA even when its tools are already present')
    a=p.parse_args()
    if a.inventory_only:
        survey(sorted((ROOT/'res').glob('*.it')),ROOT/'out/audio-inventory',Path('unused'),True)
        return 0
    if sys.platform=='win32':raise SystemExit('Run the full build through WSL Ubuntu; inventory-only also works on Windows')
    tmp=ROOT/'out/audio-driver/tmp';tmp.mkdir(parents=True,exist_ok=True)
    os.environ['TMPDIR']=str(tmp.resolve())
    status=ROOT/'out/audio-faithful/build.json'
    status.parent.mkdir(parents=True,exist_ok=True)
    status.write_text(json.dumps(dict(status='incomplete',format='cavesnes-snesmod-v3'))+'\n')
    wla=dependency('wla-dx');gme=dependency('game-music-emu')
    wla_build=REFERENCE/'wla-build'
    if a.rebuild_tools or not all((wla_build/'binaries'/name).exists() for name in ('wla-spc700','wlalink')):
        run(['cmake','-S',wla,'-B',wla_build,'-DCMAKE_BUILD_TYPE=Release'])
        run(['cmake','--build',wla_build,'--target','wla-spc700','wlalink','-j','8'])
    driver=build_driver(wla_build/'binaries',ROOT/'out/audio-driver')
    run(['make','-C',ROOT/'tools/smconv-faithful','-j','8'])
    run(['g++','-O2','-DBLARGG_LITTLE_ENDIAN=1','-I'+str(gme/'gme'),ROOT/'tools/audio/spc_runner.cpp',
         gme/'gme/Snes_Spc.cpp',gme/'gme/Spc_Cpu.cpp',gme/'gme/Spc_Dsp.cpp','-o',ROOT/'out/audio-driver/spc-runner'])
    run([sys.executable,ROOT/'tools/audio/test_fork.py'])
    reference=it_reference()
    reports=survey(sorted((ROOT/'res').glob('*.it')),ROOT/'out/audio-faithful',ROOT/'tools/smconv-faithful/smconv')
    smoke=smoke_songs(reports,driver)
    from verify_patterns import main as verify_patterns
    verify_patterns()
    rejected=[r['song'] for r in reports if r['status']=='blocked']
    manifest=dict(format='cavesnes-snesmod-v3',driver_sha256=driver['driver_sha256'],dependencies=PINS,
                  tests=json.loads((ROOT/'out/audio-tests/tests.json').read_text()),
                  it_reference=reference,reference_packages=REFERENCE_PACKAGES,
                  converted=len(reports)-len(rejected),blocked=rejected,music_smoke_passes=len(smoke),
                  status='soundtrack-blocked' if rejected else 'soundtrack-converted-and-smoke-tested',
                  converter_sha256=hashlib.sha256((ROOT/'tools/smconv-faithful/smconv').read_bytes()).hexdigest())
    manifest['patterns']=json.loads((ROOT/'out/audio-faithful/patterns.json').read_text())
    (ROOT/'out/audio-faithful/build.json').write_text(json.dumps(manifest,indent=2)+'\n')
    from qualify_report import qualify
    qualify()
    from write_handoff import main as write_handoff
    write_handoff()
    print(json.dumps({k:v for k,v in manifest.items() if k!='patterns'},indent=2))
    return 2 if rejected else 0


if __name__=='__main__':raise SystemExit(main())
