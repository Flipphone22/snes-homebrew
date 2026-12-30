"""Build the native game with isolated source overlays and the new audio core.

The compiler worker can continue benchmarking the original source checkout.
No legacy soundbanks or legacy audio ABI blob are linked into this build.
"""
from pathlib import Path
import argparse,concurrent.futures,hashlib,json,os,re,shutil,subprocess,sys
from package_exhirom import make_rom
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'out/audio-game-full'
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def wsl(p):p=p.strip().replace('\\','/');return Path('/mnt/'+p[0].lower()+'/'+p[3:])

def main():
    global OUT
    parser=argparse.ArgumentParser();parser.add_argument('--link-only',action='store_true')
    parser.add_argument('--tidy-assembly',action='store_true',help='Rewrite the compiled program with port/native/tidy_assembly.py before it is assembled')
    parser.add_argument('--toolchain-descriptor',type=Path)
    parser.add_argument('--abi-probe',type=Path,help='Matching native probe directory; defaults to out/audio-game-native')
    parser.add_argument('--asm-hotspots',action='store_true',help='Use optional, measured renderer assembly primitives; C remains the default')
    parser.add_argument('--asm-gameplay',action='store_true',help='Assembly entity/collision/scene-edit hot paths with the C renderer primitives (no --asm-hotspots source overlay)')
    parser.add_argument('--output',type=Path,help='Separate development output under this checkout out directory')
    parser.add_argument('--resident-audio',action='store_true')
    parser.add_argument('--audio-directory',help='Explicit resident package directory name under out')
    parser.add_argument('--rom-bytes',type=int,choices=[0x600000,0x800000],help='Strict output size; mapped-source builds default to 6 MiB')
    parser.add_argument('--pack-stage-tiles',action='store_true',help='Evaluate load-time stage tileset packing; sprite uploads remain raw')
    parser.add_argument('--pack-credit-text',action='store_true',help='Evaluate fixed-cost credits text fragments; sprite uploads remain raw')
    parser.add_argument('--english-credit-tables',action='store_true',help='Pack only reachable credit tables for the explicit English build; requires --pack-credit-text')
    parser.add_argument('--pack-core-data',action='store_true',help='Evaluate fixed-access Core data packing; requires explicit output and boss timing checks')
    parser.add_argument('--lto-audio',action='store_true',help='Evaluate audio cache with whole-program LTO; requires explicit output and game qualification')
    parser.add_argument('--optimization',choices=['Os','Oz','O2'],default='Os',help='Game C optimization; explicit output required for optimization comparisons')
    parser.add_argument('--backend-options',type=Path,help='JSON array of MOS backend options for an explicit compiler comparison')
    args=parser.parse_args()
    if args.asm_gameplay and (args.asm_hotspots or not args.output):parser.error('--asm-gameplay requires --output and excludes --asm-hotspots')
    if args.pack_stage_tiles and not args.output:parser.error('--pack-stage-tiles requires --output')
    if args.pack_credit_text and not args.output:parser.error('--pack-credit-text requires --output')
    if args.english_credit_tables and not args.pack_credit_text:parser.error('--english-credit-tables requires --pack-credit-text')
    if args.pack_core_data and not args.output:parser.error('--pack-core-data requires --output')
    if args.lto_audio and not args.output:parser.error('--lto-audio requires --output')
    if args.optimization!='Os' and not args.output:parser.error('--optimization '+args.optimization+' requires --output')
    backend_options=[];backend_pin=None
    if args.backend_options:
        if not args.output:parser.error('--backend-options requires --output')
        backend_options=json.loads(args.backend_options.read_text())
        assert isinstance(backend_options,list) and all(isinstance(v,str) and re.fullmatch(r'-mos-[a-z0-9-]+=(true|false|[0-9]+)',v) for v in backend_options),'expected explicit MOS backend options'
        backend_pin=sha(args.backend_options)
    audio=ROOT/('out/audio-game-resident'if args.resident_audio else'out/audio-game')
    if args.audio_directory:
        assert args.resident_audio and re.fullmatch(r'[A-Za-z0-9_-]+',args.audio_directory)
        audio=ROOT/'out'/args.audio_directory
    if args.asm_hotspots:OUT=ROOT/'out/audio-game-full-asm'
    if args.output:
        OUT=args.output.resolve();assert (ROOT/'out').resolve() in OUT.parents,'output must stay under this checkout out directory'
    OUT.mkdir(exist_ok=True);objects=OUT/'objects';objects.mkdir(exist_ok=True)
    previous=json.loads((OUT/'build.json').read_text()) if args.link_only else None
    old_overlays={p.name:sha(p) for p in (OUT/'overlay').glob('*')if p.suffix in ['.c','.h']} if args.link_only else None
    sys.path.insert(0,str(ROOT/'tools/native'))
    from convert_dialogue_assets import generate as generate_dialogue
    generate_dialogue()
    from convert_inventory_assets import generate as generate_inventory
    generate_inventory()
    from convert_background_assets import generate as generate_backgrounds
    generate_backgrounds()
    from convert_current_assets import generate as generate_currents
    generate_currents()
    from convert_breakable_assets import generate as generate_breakables
    generate_breakables()
    from convert_water_assets import generate as generate_water
    generate_water()
    from convert_sprite_assets import generate as generate_sprites
    generate_sprites()
    from audit_npc_bindings import audit as audit_npcs
    audit_npcs()
    from convert_sheet_routes import generate as generate_routes
    generate_routes()
    from convert_core_background import generate as generate_core
    generate_core()
    from convert_frontend_assets import generate as generate_frontend
    generate_frontend()
    from convert_credits_assets import generate as generate_credits
    generate_credits()
    from audit_stage_assets import audit
    audit(OUT/'stage-assets.json')
    from audit_video_assets import audit as audit_video
    audit_video(OUT/'video-assets.json')
    overlay=OUT/'overlay';overlay.mkdir(exist_ok=True);temporary=OUT/'tmp';temporary.mkdir(exist_ok=True)
    accepted_path=args.toolchain_descriptor.resolve() if args.toolchain_descriptor else ROOT.parent/'compiler-work/CURRENT-ACCEPTED.txt';accepted=accepted_path.read_text()
    field=lambda key:re.search(r'^'+key+r'\s*=\s*(.*?)\s*(?:\(|$)',accepted,re.M)[1]
    tools=wsl(field('toolchain'));sdk=wsl(field('snes_sdk_prefix'))
    probe=args.abi_probe.resolve() if args.abi_probe else ROOT/'out/audio-game-native'
    probe_report=json.loads((probe/'build.json').read_text())
    assert probe_report['accepted']==accepted,'rebuild the native ABI probe with the selected compiler'
    assert probe_report['audio_manifest_sha256']==sha(audio/'assets.json'),'native ABI probe uses different audio assets'
    probe_inputs={str(p):sha(p) for p in [probe/'build.json',*probe.glob('*.ld')]}
    for path in probe.glob('*.ld'):shutil.copyfile(path,OUT/path.name)
    linker=OUT/'link.ld';text=linker.read_text()
    old='.vectors : { KEEP(*(.vectors.native65816)) } > vectors'
    assert text.count(old)==1
    text=text.replace(old,'.vectors : { KEEP(*(.vectors.cavestory)) } > vectors\n  /DISCARD/ : { *(.vectors.native65816) }')
    # ExHiROM bank40 below F000 is ordinary ROM; boot/header/vectors own
    # F000..FFFF. Keep credits map tables in this previously unused window.
    assert text.count('MEMORY {')==1 and text.count('  .rodata :')==1
    audio_layout=json.loads((audio/'assets.json').read_text()).get('safe_audio_layout')
    credits_end=audio_layout['credits_end'] if audio_layout else 0x40f000
    text=text.replace('MEMORY {','MEMORY {\n  credits_maps (r) : ORIGIN = 0x400000, LENGTH = '+hex(credits_end-0x400000),1)
    # The sound stream's tables and the HDMA shadow (audio/game/scanline_stream.inc).
    text+='\nASSERT(ADDR(.mos.native.bank0.frames) + SIZEOF(.mos.native.bank0.frames) <= 0x0e00, "native frames reach the sound stream tables")\n'
    # Bank 0 shows the first 8 KiB of RAM. Between the static frames, the stream's
    # tables ($0E00-$187F) and the stack (some 70 bytes below $2000) there is room
    # for the sprite tables that cs_direct_publish reaches with D and S.
    assert text.count('  .mos.dbr.bss (NOLOAD) :')==1
    text=text.replace('  .mos.dbr.bss (NOLOAD) :','  .low_oam 0x7e0be0 (NOLOAD) : { *(.lowram.oam) }\n  .low_scene 0x7e1880 (NOLOAD) : { *(.lowram.scene) }\n  .mos.dbr.bss (NOLOAD) :',1)
    text+='\nASSERT(ADDR(.mos.native.bank0.frames) + SIZEOF(.mos.native.bank0.frames) <= 0x0be0, "native frames reach the OAM buffer")\n'
    text+='\nASSERT(SIZEOF(.low_oam) <= 0x220, "OAM buffer reaches the sound stream tables")\n'
    text+='\nASSERT(SIZEOF(.low_scene) <= 0x580, "staged objects reach the stack")\n'
    text=text.replace('  .rodata :','  .credits_maps : { *(.credits.maps) } > credits_maps\n  .rodata :',1)
    text+='\nASSERT(ADDR(.credits_maps)+SIZEOF(.credits_maps)<='+hex(credits_end)+',"credits exceed reserved ROM window")\n'
    linker.write_text(text)
    from native_startup import initialize_low_globals,inspect_startup
    initialize_low_globals(OUT,toolchain_descriptor=accepted_path)
    manifest=json.loads((audio/'assets.json').read_text())
    mapped_sources=bool(manifest.get('audio_source_map'))
    assert not(audio/'pending-assets.json').exists(),'audio build is incomplete; rebuild assets first'
    for name,digest in manifest['artifacts'].items():
        assert sha(audio/name)==digest,('stale audio artifact',name)
    audio_digest=sha(audio/'assets.json')
    # Binary hashes alone cannot detect an edited SPC generator paired with
    # yesterday's valid opaque audio package.
    if args.resident_audio:
        for pins in [manifest['apu'].get('source_inputs',{}),manifest.get('cpu_source_inputs',{})]:
            assert pins,'rebuild resident audio: audio source provenance is missing'
            for name,digest in pins.items():
                assert sha(ROOT/name)==digest,('stale audio package; rebuild resident audio',name)
    rows={r['name']:i for i,r in enumerate(manifest['songs'])}
    game=(ROOT/'src/game.c').read_text();begin=game.index('inline void play_music_track(uint8_t id) {');end=game.index('\nvoid play_music_track2',begin)
    cases=re.findall(r'^\s*case (\w+):\s*spcSetBank\(&soundbank_(\w+)\); break;',game[begin:end],re.M)
    assert len(cases)==41
    if manifest.get('bonus_tracks'):
        extras=[('MOD_PIER_WALK','PierWalk'),('MOD_PEOPLE_OF_THE_ROOT','PeopleOfTheRoot'),('MOD_WIND_FORTRESS','WindFortress')]
        assert all(name in rows for _,name in extras)
        cases+=extras
    body=['void play_music_track(MusicId id) {','  switch(id) {']
    for enum,name in cases:body.append(f'    case {enum}: CS_AUDIO_MAILBOX.song_index={rows[name]}; break;')
    body+=['    default: CS_AUDIO_MAILBOX.song_index=255; cs_sfx_song(); return;','  }','  cs_sfx_song();','}']
    game=game[:begin]+'\n'.join(body)+game[end:]
    game='#include "audio_game.h"\n#include "sfx_cache.h"\n'+game
    assert game.count('spcProcess();')==2  # main tick and coherent Core-frame wait
    game=game.replace('spcProcess();','cs_audio_service(); cs_sfx_service();')
    old='REG_NMITIMEN = 0x01; /* automatic joypad sampling, no interrupts */'
    assert game.count(old)==1
    game=game.replace(old,'cs_audio_irq_enable(); /* bounded audio VIRQ, automatic joypad sampling */')
    # Each gameplay update starts by bounding its audio checkpoints (sfx_cache.c).
    old='        cs_fade_update();\n        cs_flash_update();\n'
    assert game.count(old)==1
    game=game.replace(old,'        cs_sfx_frame();\n'+old)
    (overlay/'game.c').write_text(game)
    # The beam-edge wait must stay short: background audio has its own IRQ.
    # Pumping transfers/cache work here can consume the entire new VBlank.
    vdp=(ROOT/'src/vdp.c').read_text()
    (overlay/'vdp.c').write_text(vdp)
    entities='#include "sfx_cache.h"\n'+(ROOT/'src/entity.c').read_text()
    start=entities.index('void entities_update(uint8_t draw) {')
    at=entities.index('while(e) {',start)+len('while(e) {')
    entities=entities[:at]+'\n        cs_sfx_poll();'+entities[at:]
    (overlay/'entity.c').write_text(entities)
    main_source=(ROOT/'src/main.c').read_text()
    main_source='#include "audio_game.h"\n#include "sfx_cache.h"\n'+main_source
    assert main_source.count('    spcBoot();')==1
    main_source=main_source.replace('    spcBoot();','    cs_audio_boot(); cs_sfx_reset();')
    main_source=main_source.replace('    spcAllocateSoundRegion(39);','    /* Cache space comes from each song; no fixed streamed-RAM reservation. */')
    (overlay/'main.c').write_text(main_source)
    (overlay/'audio_data.c').write_text('/* Music routing is provided by the isolated game.c overlay. */\n')
    # Native audio now lives in src/audio.c beside the legacy implementation.
    (overlay/'audio.c').unlink(missing_ok=True)
    sources=sorted((ROOT/'src').rglob('*.c'))+[ROOT/'shared/src/initsnes.c',ROOT/'port/native/format.c',ROOT/'audio/game/sfx_cache.c']
    assembly_variant=None
    if args.asm_hotspots:
        from scene_hotspots import overlay as scene_overlay,cache_overlay
        assembly_variant=scene_overlay(ROOT/'src/native_sprite_scene.c',overlay/'native_sprite_scene.c')
        assembly_variant['cache']=cache_overlay(ROOT/'src/native_obj_cache.c',overlay/'native_obj_cache.c')
    else:
        (overlay/'native_sprite_scene.c').unlink(missing_ok=True)
        (overlay/'native_obj_cache.c').unlink(missing_ok=True)
    packed_stage_tiles=None
    if args.pack_stage_tiles:
        from pack_stage_tiles import generate as pack_stage_tiles
        packed_stage_tiles=pack_stage_tiles(overlay)
    else:
        (overlay/'tileset.c').unlink(missing_ok=True)
    packed_credit_text=None
    if args.pack_credit_text:
        from pack_credit_text import generate as pack_credit_text
        packed_credit_text=pack_credit_text(overlay,english_only=args.english_credit_tables)
    else:
        (overlay/'native_credits.c').unlink(missing_ok=True)
        (overlay/'native_credits_data.c').unlink(missing_ok=True)
    packed_core_data=None
    if args.pack_core_data:
        from pack_core_data import generate as pack_core_data
        packed_core_data=pack_core_data(overlay)
    else:
        for name in ['native_core.c','native_core_rows.c','native_core_data.c','native_core_data.h']:
            (overlay/name).unlink(missing_ok=True)
    flags=['--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-'+args.optimization,'-flto=full','-ffunction-sections','-fdata-sections',
           '-fno-vectorize','-fno-slp-vectorize','-fno-builtin','-funsigned-char','-DCS_NATIVE65816=1','-DCS_POLLING=1',
           '-include',str(ROOT/'port/native/compat.h'),'-I'+str(ROOT/'port/native/include'),'-I'+str(ROOT/'shared/src'),
           '-I'+str(ROOT/'src'),'-I'+str(ROOT),'-I'+str(ROOT/'audio/game'),'-I'+str(audio),
           '-Werror=implicit-function-declaration','-Werror=excess-initializers','-Wno-incompatible-pointer-types']
    original_hashes={str(p):sha(p) for p in sources};commands=[]
    headers=list((ROOT/'src').rglob('*.h'))+list((ROOT/'shared/src').rglob('*.h'))+list((ROOT/'audio/game').rglob('*.h'))+list((ROOT/'port/native').rglob('*.h'))+list(audio.glob('*.h'))+list(overlay.glob('*.h'))+[ROOT/'audio/game/resident_loader.inc']
    header_hashes={str(p):sha(p)for p in headers}
    overlay_hashes={str(p):sha(p)for p in overlay.glob('*')if p.suffix in ['.c','.h']}
    if manifest.get('bonus_tracks'):flags.append('-DCS_NATIVE_BONUS_MUSIC=1')
    if args.asm_hotspots or args.asm_gameplay:flags.append('-DCS_NATIVE_ASM_HOTSPOTS=1')
    if args.pack_stage_tiles:flags.append('-DCS_NATIVE_PACKED_STAGE_TILES=1')
    if args.link_only:
        assert previous['accepted']==accepted and previous['root_source_hashes']==original_hashes,'recompile changed inputs/toolchain'
        assert previous['audio_manifest_sha256']==sha(audio/'assets.json'),'recompile changed audio inputs'
        assert old_overlays=={p.name:sha(p) for p in overlay.glob('*')if p.suffix in ['.c','.h']},'recompile changed overlays'
        assert previous['c_header_hashes']==header_hashes,'recompile changed headers'
        previous_commands={c['object']:c for c in previous['commands']}
    def compile(path):
        key=str(path.relative_to(ROOT)).replace('/','_');source=overlay/path.name if path.parent==ROOT/'src' and (overlay/path.name).exists() else path
        obj=objects/(key+'.o');env=dict(os.environ,TMPDIR=str(temporary))
        # The credits file contains only immutable resource tables. Keep those
        # out of the LTO pointer-table enumeration. The historical audio cache
        # boundary remains default; evaluate its removal explicitly with the
        # same checked pipeline and matching SDK ABI.
        separate_objects=[ROOT/'src/native_credits_data.c']
        if not args.lto_audio:separate_objects.append(ROOT/'audio/game/sfx_cache.c')
        source_flags=[f for f in flags if f!='-flto=full']+['-fno-lto'] if path in separate_objects else flags
        command=list(map(str,[tools/'clang',*source_flags,*[arg for option in backend_options for arg in ['-mllvm',option]],'-c',source,'-o',obj]))
        if args.link_only:
            old=previous_commands[str(obj)]
            assert old['command']==command and old['exit_code']==0 and obj.exists(),'object/options mismatch'
            return dict(old,reused_object=True)
        proc=subprocess.run(command,cwd=ROOT,env=env,capture_output=True);(objects/(key+'.log')).write_bytes(proc.stdout+proc.stderr)
        return dict(command=command,exit_code=proc.returncode,object=str(obj),source=str(source))
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as executor:commands=list(executor.map(compile,sources))
    report=dict(status='compiled-not-linked',accepted=accepted,commands=commands,root_source_hashes=original_hashes,c_header_hashes=header_hashes,
                abi_probe=dict(directory=str(probe),inputs=probe_inputs),
                toolchain_descriptor=str(accepted_path),toolchain_class='explicit-evaluation' if args.toolchain_descriptor else 'worker-accepted',
                audio_manifest_sha256=sha(audio/'assets.json'),audio_directory=audio.name,audio_lto=args.lto_audio)
    report['assembly_hotspots']=assembly_variant
    report['packed_stage_tiles']=packed_stage_tiles
    report['packed_credit_text']=packed_credit_text
    report['packed_core_data']=packed_core_data
    report['generated_overlay_inputs']=overlay_hashes
    report['backend_options']=dict(options=backend_options,file=str(args.backend_options)if args.backend_options else None,sha256=backend_pin)
    (OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n')
    bad=[r for r in commands if r['exit_code']]
    assert not bad,[(r['source'],r['exit_code']) for r in bad]
    env=dict(os.environ,TMPDIR=str(temporary))
    def run(command,name):
        command=list(map(str,command));p=subprocess.run(command,cwd=OUT,env=env,capture_output=True)
        (OUT/(name+'.log')).write_bytes(p.stdout+p.stderr)
        assert p.returncode==0,(name,(p.stdout+p.stderr).decode()[-8000:])
    run([tools/'clang','--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-c',audio/'audio.S','-o',OUT/'audio.o'],'assemble-audio')
    run([tools/'clang','--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-c',OUT/'startup_zero.S','-o',OUT/'startup_zero.o'],'assemble-startup-zero')
    run([tools/'clang','--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-c',ROOT/'audio/game/irq_vectors.S','-o',OUT/'irq_vectors.o'],'assemble-audio-irq-vectors')
    extra_objects=[]
    if args.asm_gameplay:
        # Same assembly objects; the renderer primitives in scene_hotspots.S are
        # linked for the routines that call them, but no C source is overlaid.
        report['assembly_hotspots']=dict(flag='--asm-gameplay',scope='Entity loop, actor submission, scene edits, floor check in assembly; renderer primitives stay C.')
    if args.asm_hotspots or args.asm_gameplay:
        run([tools/'clang','--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-c',ROOT/'port/native/scene_hotspots.S','-o',OUT/'scene_hotspots.o'],'assemble-scene-hotspots')
        extra_objects.append(OUT/'scene_hotspots.o')
        # Entity loop and ordinary actor submission; the C stays the reference.
        run([tools/'clang','--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-c',ROOT/'port/native/entity_hotspots.S','-o',OUT/'entity_hotspots.o'],'assemble-entity-hotspots')
        extra_objects.append(OUT/'entity_hotspots.o')
        report['assembly_hotspots']['entity_assembly_sha256']=sha(ROOT/'port/native/entity_hotspots.S')
        # Grounded floor check; C handles out-of-range positions.
        run([tools/'clang','--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-c',ROOT/'port/native/direct_hotspots.S','-o',OUT/'direct_hotspots.o'],'assemble-direct-hotspots')
        extra_objects.append(OUT/'direct_hotspots.o')
        report['assembly_hotspots']['direct_assembly_sha256']=sha(ROOT/'port/native/direct_hotspots.S')
        run([tools/'clang','--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-c',ROOT/'port/native/collide_hotspots.S','-o',OUT/'collide_hotspots.o'],'assemble-collide-hotspots')
        extra_objects.append(OUT/'collide_hotspots.o')
        report['assembly_hotspots']['collide_assembly_sha256']=sha(ROOT/'port/native/collide_hotspots.S')
    # The read-only playable harness observes these exported state/diagnostic
    # variables. LTO may otherwise replace them with SSA/function arguments.
    # Export the observation ABI without making gameplay state volatile.
    observation=['cs_native_sprite_phase','cs_native_sprite_ui_ready','cs_native_sprite_row_head','cs_native_sprite_row_count','cs_native_sprite_commit_total','cs_fade_count']
    observation+=['cs_audio_idle_poll','cfg_msg_blip','textMode','joystate','cs_frontend_active','cs_frontend_page','cs_frontend_cursor','cs_frontend_mode','cs_frontend_pending','cs_frontend_commits','cfg_music_mute','cfg_sfx_mute','music','old_music','sram_file']
    observation+=['cs_core_mode','cs_core_visible','cs_core_font_borrowed','cs_core_commits','cs_core_fallbacks','cs_core_cache_failures','cs_core_waits','cs_core_last_error','cs_core_visible_pose','cs_core_visible_variant','cs_core_visible_x','cs_core_visible_y','cs_core_pixels','cs_core_row_data','cs_core_row_offsets','cs_core_row_banks','cs_core_row_templates','cs_core_map_groups','cs_core_map_words','cs_core_poses','cs_console_font2','cs_fade_tiles']
    observation+=['cs_core_map_word','cs_core_visible_tint']
    observation+=['cs_native_sprite_reused','cs_native_sprite_reuse_moved']
    observation+=['cs_native_sprite_animation_reused']
    observation+=['cs_native_sprite_hud_reused','cs_native_sprite_hud_parts_reused']
    observation+=['cs_credits_active','cs_credits_error','cs_credits_ticks','cs_credits_commits','cs_credits_text_commits','cs_credits_images','cs_credits_vm_pc','cs_credits_back']
    observation+=['controlsLocked','cs_video_hdma_channels']  # live frontend/video probe state
    if args.resident_audio:observation+=['cs_resident_stats','cs_sfx_resident_ready']
    # Function order (tools/native/pack_text_order.py): bank edges among the smallest functions.
    order_flags=[]
    if (ROOT/'port/native/text-order.txt').exists():
        (OUT/'text-order.txt').write_bytes(''.join(name+chr(10) for name in (ROOT/'port/native/text-order.txt').read_text().split()).encode())
        order_flags=['-Wl,--symbol-ordering-file='+str(OUT/'text-order.txt'),'-Wl,--no-warn-symbol-ordering']
    compiled=[r['object'] for r in commands]
    def link_command(objects,output):
        return [tools/'clang',*flags,*['-Wl,--mllvm='+option for option in backend_options],'--ld-path='+str(tools/'ld.lld'),*order_flags,*objects,OUT/'audio.o',OUT/'startup_zero.o',OUT/'irq_vectors.o',*extra_objects,*['-Wl,--undefined='+name for name in observation],
         *['-Wl,--undefined='+name for name in ['cs_sfx_stats', 'tscState', 'gameFrozen', 'cs_native_sprite_active', 'skip_flags', 'selectedItem', 'cs_fade_mode', 'cs_dialog_active', 'cs_flash_active', 'cs_flash_count', 'cs_flash_pending', 'cs_flash_visible', 'cs_flash_presented_count', 'cs_flash_starts', 'cs_flash_commits', 'cs_core_waits', 'cs_core_visible_pose', 'cs_core_visible_variant', 'cs_core_visible_x', 'cs_core_visible_y']],*output]
    def link():
        output=['-Wl,-Map='+str(OUT/'game.map'),'-o',OUT/'game.elf']
        if not args.tidy_assembly:
            run(link_command(compiled,output),'link');return
        # Whole-program assembly, tidied, then assembled and linked as one object.
        native=[o for o in compiled if Path(o).read_bytes()[:4]==b'\x7fELF']
        run(link_command(compiled,['-Wl,--lto-emit-asm','-o',OUT/'program.s']),'emit-assembly')
        sys.path.insert(0,str(ROOT/'port/native'))
        from tidy_assembly import tidy
        text,report['tidy_assembly']=tidy((OUT/'program.s.lto.s').read_text())
        (OUT/'program-tidy.s').write_text(text)
        report['tidy_assembly']['source_sha256']=sha(ROOT/'port/native/tidy_assembly.py')
        run([tools/'clang','--config='+str(sdk/'bin/mos-native65816-snes.cfg'),'-c',OUT/'program-tidy.s','-o',OUT/'program.o'],'assemble-program')
        run(link_command([OUT/'program.o',*native],output),'link')
    try:link()
    except AssertionError as failure:
        # The checked-in order was packed from another build's sizes; when this
        # build's bank-edge padding no longer fits the ROM, pack its own sizes
        # (the failed link still wrote the map) and link once more.
        if 'will not fit' not in str(failure) or not (OUT/'game.map').exists():raise
        sys.path.insert(0,str(ROOT/'tools/native'))
        from pack_text_order import order as packed_order
        names,summary=packed_order(OUT/'game.map')
        (OUT/'link-first.log').write_bytes((OUT/'link.log').read_bytes())
        (OUT/'text-order.txt').write_bytes(''.join(name+chr(10) for name in names).encode())
        order_flags=['-Wl,--symbol-ordering-file='+str(OUT/'text-order.txt'),'-Wl,--no-warn-symbol-ordering']
        report['text_order']=dict(source='own link map after the first link did not fit',summary=summary)
        print('relink with own function order:',summary,flush=True);link()
    if args.english_credit_tables:
        sys.path.insert(0,str(ROOT/'port/native'))
        from elf_symbols import symbols as linked_symbols
        assert 'cfg_language' not in linked_symbols(OUT/'game.elf'),'English-only credit tables require a constant-folded build language'
    rom_bytes=args.rom_bytes or (0x600000 if mapped_sources else 0x800000)
    rom,layout=make_rom((OUT/'game.elf').read_bytes(),rom_bytes=rom_bytes);(OUT/'game.sfc').write_bytes(rom)
    from make_pal_rom import make_pal
    pal=make_pal(OUT/'game.sfc',OUT/'game-pal.sfc')
    if args.asm_hotspots:
        shutil.copyfile(OUT/'game.sfc',OUT/'game-asm.sfc')
        shutil.copyfile(OUT/'game-pal.sfc',OUT/'game-pal-asm.sfc')
        report['assembly_rom_variants']={name:sha(OUT/name) for name in ['game-asm.sfc','game-pal-asm.sfc']}
    if args.asm_hotspots and not args.output:
        shutil.copyfile(OUT/'game.sfc',OUT.parent/'audio-game-full/game-asm.sfc')
        shutil.copyfile(OUT/'game-pal.sfc',OUT.parent/'audio-game-full/game-pal-asm.sfc')
    report.update(status='built-not-execution-validated',rom_sha256=sha(OUT/'game.sfc'),layout=layout,
                  audio_manifest_sha256=audio_digest,
                  accepted_unchanged=accepted_path.read_text()==accepted,
                  root_sources_unchanged=all(sha(p)==digest for p,digest in original_hashes.items()),
                  limitations='Queued song, SFX, pattern and control transfers. Cold boot and legacy raw compatibility APIs remain synchronous; full bank swaps mute audio. No worst-case gameplay or physical-console qualification.')
    sys.path.insert(0,str(ROOT/'port/native'))
    from elf_symbols import symbols
    report['startup']=inspect_startup(OUT/'game.elf')
    report['pal_header_variant']=pal
    (OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n')
    assert report['accepted_unchanged'] and report['root_sources_unchanged']
    assert all(sha(p)==digest for p,digest in overlay_hashes.items()),'generated sources changed while compiling'
    if args.backend_options:assert sha(args.backend_options)==backend_pin,'backend options changed during build'
    assert all(sha(p)==digest for p,digest in header_hashes.items()),'C header changed during build'
    assert sha(audio/'assets.json')==audio_digest,'audio package changed during the build'
    assert all(sha(Path(p))==pin for p,pin in probe_inputs.items()),'native ABI probe changed during the build'
    print('Native game integration ROM built:',OUT/'game.sfc',flush=True)
if __name__=='__main__':main()
