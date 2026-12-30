"""Compile the no-argument bridge probe with the current accepted compiler."""
from pathlib import Path
import argparse,hashlib,json,os,re,subprocess,sys
from package_exhirom import make_rom
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'out/audio-game-native'
def wsl(path):
    path=path.strip().replace('\\','/')
    assert path[1:3]==':/'
    return Path('/mnt/'+path[0].lower()+'/'+path[3:])
def main():
    global OUT
    parser=argparse.ArgumentParser();parser.add_argument('--audio-only',action='store_true');parser.add_argument('--ui',action='store_true');parser.add_argument('--echo-settling',action='store_true');parser.add_argument('--resident-word',action='store_true');parser.add_argument('--resident-audio',action='store_true');parser.add_argument('--toolchain-descriptor',type=Path)
    parser.add_argument('--output',type=Path,help='Separate probe output under this checkout out directory')
    parser.add_argument('--audio-directory',help='Explicit resident package directory name under out')
    args=parser.parse_args()
    assert sum([args.ui,args.echo_settling,args.resident_word])<=1
    audio=ROOT/('out/audio-game-resident'if args.resident_word or args.resident_audio else'out/audio-game')
    if args.audio_directory:
        assert args.resident_audio and re.fullmatch(r'[A-Za-z0-9_-]+',args.audio_directory)
        audio=ROOT/'out'/args.audio_directory
    assert not(audio/'pending-assets.json').exists(),'audio build is incomplete; rebuild assets first'
    package=json.loads((audio/'assets.json').read_text())
    for name,digest in package['artifacts'].items():
        assert hashlib.sha256((audio/name).read_bytes()).hexdigest()==digest,('stale audio artifact',name)
    program=ROOT/'audio/game'/('sound_test.c' if args.ui else 'native_probe.c')
    if args.ui:OUT=ROOT/'out/audio-game-ui'
    if args.echo_settling:OUT=ROOT/('out/audio-echo-probe-resident' if args.resident_audio else 'out/audio-echo-probe');program=ROOT/'audio/game/echo_probe.c'
    if args.resident_word:OUT=ROOT/'out/audio-resident-word-probe';program=ROOT/'audio/game/resident_word_probe.c'
    if args.output:
        OUT=args.output.resolve()
        assert (ROOT/'out').resolve() in OUT.parents,'probe output must stay under this checkout out directory'
    accepted=args.toolchain_descriptor.resolve() if args.toolchain_descriptor else ROOT.parent/'compiler-work/CURRENT-ACCEPTED.txt';text=accepted.read_text()
    field=lambda key:re.search(r'^'+key+r'\s*=\s*(.*?)\s*(?:\(|$)',text,re.M)[1]
    tool=wsl(field('toolchain'));sdk=wsl(field('snes_sdk_prefix'))
    pins=json.loads((tool.parent/'tool-pins.json').read_text())
    for name in ['clang','ld.lld']:
        path=tool/name;digest=hashlib.sha256()
        with path.open('rb') as f:
            for block in iter(lambda:f.read(1024*1024),b''):digest.update(block)
        assert digest.hexdigest()==pins[str(path)],'accepted tool pin changed: '+name
    OUT.mkdir(exist_ok=True);temporary=OUT/'tmp';temporary.mkdir(exist_ok=True)
    env=dict(os.environ,TMPDIR=str(temporary))
    library=sdk/'mos-platform/native65816-snes/lib'
    script=(library/'link.ld').read_text()
    for file in library.glob('*.ld'):
        if file.name!='link.ld':(OUT/file.name).write_bytes(file.read_bytes())
    # The current SDK supplies data placement and CRT initialization rules.
    # Only add this game's audio reservations; never reuse an older SDK map.
    script=script.replace('  mos_dp_free_high (!a) : ORIGIN = 0x60, LENGTH = 0xa0',
        '  mos_dp_free_mid (!a) : ORIGIN = 0x60, LENGTH = 0x20\n  mos_dp_free_high (!a) : ORIGIN = 0x9a, LENGTH = 0x66')
    script=script.replace('  boot (rx)', '  gameaudio_entries (r) : ORIGIN = 0x410000, LENGTH = 0x8000\n  gameaudio_code (rx) : ORIGIN = 0xc08000, LENGTH = 0x8000\n  gameaudio_near (r) : ORIGIN = 0x418000, LENGTH = 0x8000\n  gameaudio_pool (r) : ORIGIN = 0x420000, LENGTH = 0x3b0000\n  gameaudio_pages (r) : ORIGIN = 0x7d0000, LENGTH = 0x10000\n  boot (rx)')
    script=script.replace('  .bootstrap : {', '  .gameaudio_entries : { KEEP(*(.gameaudio.entries)) } > gameaudio_entries\n  .gameaudio_code : { KEEP(*(.gameaudio.code)) } > gameaudio_code\n  .gameaudio_near : { KEEP(*(.gameaudio.near)) } > gameaudio_near\n  .gameaudio_pool : { KEEP(*(.gameaudio.pool)) } > gameaudio_pool\n  .gameaudio_pages : { KEEP(*(.gameaudio.pages)) } > gameaudio_pages\n  .bootstrap : {')
    if package.get('bonus_tracks'):
        # Disjoint reservation from ordinary compiler code/data. LLD enforces
        # both capacities; neither side can silently grow into the other.
        assert script.count('ORIGIN = 0xc10000, LENGTH = 0x3effff')==1
        script=script.replace('ORIGIN = 0xc10000, LENGTH = 0x3effff','ORIGIN = 0xc10000, LENGTH = 0x370000')
        script=script.replace('  boot (rx)','  gameaudio_bonus (r) : ORIGIN = 0xf80000, LENGTH = 0x7ffff\n  boot (rx)')
        script=script.replace('  .bootstrap : {','  .gameaudio_bonus : { KEEP(*(.gameaudio.bonus)) } > gameaudio_bonus\n  .bootstrap : {')
    safe=package.get('safe_audio_layout')
    if safe:
        script=re.sub(r'  gameaudio_(pool|pages) \(r\) :[^\n]*\n','',script)
        script=re.sub(r'  \.gameaudio_(pool|pages) :[^\n]*\n','',script)
        for name,capacity in [('entries',safe['entries_capacity']),('code',safe['code_capacity']),('near',safe['code_capacity'])]:
            script=re.sub(r'(gameaudio_'+name+r' \(r[x]?\) : ORIGIN = 0x[0-9a-f]+, LENGTH = )0x[0-9a-f]+',lambda m:m[1]+hex(capacity),script)
        script=script.replace('ORIGIN = 0xc10000, LENGTH = 0x370000','ORIGIN = 0xc10000, LENGTH = '+hex(safe['native_rom_end']-0xc10000))
        script=re.sub(r'__mos_native_rom_kb_window_start = .*?;', '__mos_native_rom_kb_window_start = '+hex(safe['kb_window'])+';',script)
        script=re.sub(r'__mos_native_rom_kb_window_capacity = .*?;', '__mos_native_rom_kb_window_capacity = '+hex(safe['kb_capacity'])+';',script)
        for r in safe['regions']:
            name='gameaudio_'+r['name']
            script=script.replace('  boot (rx)','  '+name+' (r) : ORIGIN = '+hex(r['base'])+', LENGTH = '+hex(r['capacity'])+'\n  boot (rx)')
            script=script.replace('  .bootstrap : {','  .'+name+' : { KEEP(*(.gameaudio.'+r['name']+')) } > '+name+'\n  .bootstrap : {')
    (OUT/'link.ld').write_text(script)
    sys.path.insert(0,str(ROOT/'tools/native'))
    from native_startup import initialize_low_globals
    initialize_low_globals(OUT,toolchain_descriptor=accepted)
    flags=['--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-Os','-fno-vectorize','-fno-slp-vectorize']
    commands=[]
    def run(args,name):
        args=list(map(str,args));p=subprocess.run(args,cwd=OUT,env=env,capture_output=True)
        (OUT/(name+'.log')).write_bytes(p.stdout+p.stderr)
        commands.append(dict(command=args,exit_code=p.returncode));assert p.returncode==0,(name,(p.stdout+p.stderr).decode()[-8000:])
    headers=[ROOT/'audio/game/audio_game.h',ROOT/'audio/game/sfx_cache.h',ROOT/'audio/game/resident_loader.inc',audio/'effect_sizes.h']
    if args.resident_audio or args.resident_word:headers.append(audio/'resident_plan.h')
    if args.echo_settling:
        assets=json.loads((audio/'assets.json').read_text())
        tracks={r['name']:i for i,r in enumerate(assets['songs'])}
        effect=min(assets['effects'],key=lambda row:row['size'])['id']
        header=OUT/'echo_probe_tracks.h'
        header.write_text('#define ECHO_GRAVITY '+str(tracks['Gravity'])+'\n#define ECHO_SAFETY '+str(tracks['Safety'])+'\n#define ECHO_GRASSTOWN '+str(tracks['OntoGrasstown'])+'\n#define ECHO_EFFECT '+str(effect)+'\n')
        headers.append(header)
    if args.ui:
        assets=json.loads((audio/'assets.json').read_text())
        font=(ROOT/'out/audio-harness/font.bin').read_bytes();assert len(font)==1016
        ui_header=audio/'ui_assets.h'
        ui_header.write_text('static const uint8_t cs_ui_font[1016]={'+','.join(map(str,font))+'};\n'+
            'static const char *const cs_song_names[CS_AUDIO_SONG_COUNT]={'+','.join(json.dumps(r['name']) for r in assets['songs'])+'};\n')
        headers.append(ui_header)
    inputs=headers+[program,ROOT/'audio/game/sfx_cache.c']
    input_hashes={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in inputs}
    audio_digest=hashlib.sha256((audio/'assets.json').read_bytes()).hexdigest()
    if args.audio_only:
        old=json.loads((OUT/'build.json').read_text());assert old['accepted']==text
        if old.get('c_input_hashes'):assert old['c_input_hashes']==input_hashes,'C inputs changed; rebuild probe'
        else:
            for obj,source in [('probe.o',inputs[-2]),('cache.o',inputs[-1])]:
                assert (OUT/obj).stat().st_mtime>=max(p.stat().st_mtime for p in headers+[source]),'C inputs changed; rebuild probe'
    else:
        run([tool/'clang',*flags,'-I'+str(OUT),'-I'+str(ROOT/'audio/game'),'-I'+str(audio),'-c',program,'-o',OUT/'probe.o'],'compile-probe')
        run([tool/'clang',*flags,'-I'+str(ROOT/'audio/game'),'-I'+str(audio),'-c',ROOT/'audio/game/sfx_cache.c','-o',OUT/'cache.o'],'compile-cache')
    run([tool/'clang',*flags,'-c',audio/'audio.S','-o',OUT/'audio.o'],'compile-audio')
    run([tool/'clang',*flags,'--ld-path='+str(tool/'ld.lld'),OUT/'probe.o',OUT/'audio.o',OUT/'cache.o','-Wl,-Map='+str(OUT/'probe.map'),'-o',OUT/'probe.elf'],'link')
    elf=(OUT/'probe.elf').read_bytes();rom,layout=make_rom(elf);(OUT/'probe.sfc').write_bytes(rom)
    if args.ui:(OUT/'cave-story-sound-test.sfc').write_bytes(rom)
    report=dict(status='built-not-execution-validated',accepted=text,accepted_unchanged=accepted.read_text()==text,c_input_hashes=input_hashes,
                toolchain_descriptor=str(accepted),toolchain_class='explicit-evaluation' if args.toolchain_descriptor else 'worker-accepted',
                commands=commands,rom_sha256=hashlib.sha256(rom).hexdigest(),elf_sha256=hashlib.sha256(elf).hexdigest(),audio_manifest_sha256=audio_digest,layout=layout,native_dbr=layout['native_dbr'])
    assert audio_digest==hashlib.sha256((audio/'assets.json').read_bytes()).hexdigest(),'audio package changed during build'
    assert all(hashlib.sha256(Path(p).read_bytes()).hexdigest()==v for p,v in input_hashes.items()),'C inputs changed during build'
    (OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');assert report['accepted_unchanged']
    print('Native ABI audio probe built:',OUT/'probe.sfc',flush=True)
if __name__=='__main__':main()
