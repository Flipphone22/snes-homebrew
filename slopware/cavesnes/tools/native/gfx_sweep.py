"""Screenshot sweep over every stage and the level-select set pieces.

usage: python tools/native/gfx_sweep.py <build dir under out> <rom name> <Ntsc|Pal> <label>
                                        [--only s012,ls05,...] [--workers N]

Each scenario is a crafted battery file: slot 0 holds Quote at a stage's
script entry point (the first <TRA into it, door events preferred), with the
flags, weapons and items of the level-select state nearest in story order;
the 22 level-select states are also run as they are (boss approaches).
tests/video/gfx_sweep.lua loads the save through the real title and file
picker, then walks, jumps, shoots, opens the map and the inventory, and
records screenshots and the game's video fault counters. The battery is
injected state; this is a supplemental discovery probe, not a gate.
Output: out/gfx-sweep-<label>/ (proof.json with the ROM SHA-256,
summary.json, one folder per scenario, contact sheets).
"""
from pathlib import Path
import argparse, hashlib, json, os, re, shutil, subprocess, sys, threading, time, queue
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'port/native'))
from elf_symbols import symbols

MESEN = os.environ.get('MESEN', 'Mesen.exe')
FIXTURE = ROOT / 'out/save-backend-v172-2026-10-31/save-game-ntsc-spc0/battery-before-restart.bin'
# Level-select state per stage, by story order (index into LS_00..LS_21).
LS_FOR_STAGE = {
    0: 0, 1: 2, 2: 2, 3: 2, 4: 2, 5: 2, 6: 3, 7: 3, 8: 3, 9: 9, 10: 6, 11: 1, 12: 0, 13: 0, 14: 1,
    15: 1, 16: 1, 17: 1, 18: 2, 19: 1, 20: 1, 21: 2, 22: 2, 23: 2, 24: 2, 25: 4, 26: 3, 27: 3,
    28: 5, 29: 6, 30: 3, 31: 13, 32: 6, 33: 6, 34: 6, 35: 8, 36: 8, 37: 8, 38: 9, 39: 9, 40: 9,
    41: 9, 42: 10, 43: 9, 44: 11, 45: 11, 46: 12, 47: 12, 48: 13, 49: 14, 50: 14, 51: 14, 52: 14,
    53: 15, 54: 14, 55: 15, 56: 16, 57: 16, 58: 16, 59: 16, 60: 16, 61: 16, 62: 19, 63: 17,
    64: 19, 65: 19, 66: 19, 67: 18, 68: 19, 69: 15, 70: 20, 71: 19, 72: 0, 73: 13, 74: 21,
    75: 21, 76: 21, 77: 21, 78: 21, 79: 20, 80: 20, 81: 20, 82: 20, 83: 1, 84: 20, 85: 21,
    86: 20, 87: 21, 88: 21, 89: 21, 90: 2, 91: 19, 92: 21, 93: 21, 94: 15,
}
LS_NAMES = ['firstcave', 'mimigavillage', 'eggcorridor', 'grasstown', 'malco', 'balfrog', 'sandzone',
            'omega', 'storehouse', 'labyrinth', 'monsterx', 'labyrinthm', 'core', 'waterway',
            'eggcorridor2', 'outerwall', 'plantation', 'lastcave', 'lastcave2', 'balcony',
            'sacredground', 'sealchamber']
INPUTS = ['tools/native/gfx_sweep.py', 'tools/native/gfx_sweep_worker.ps1', 'tests/video/gfx_sweep.lua',
          'src/system.c', 'src/db/stagedb.c', 'src/data_converted_part1.c']


def sha(p): return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def stages():
    s = (ROOT / 'src/db/stagedb.c').read_text()
    rows = [r for r in re.findall(r'^\s*(//)?\s*\{\s*(PXM_\w+|NULL)\s*,\s*(PXE_\w+|NULL)[^"\n]*"([^"]*)"', s, re.M) if not r[0]]
    assert len(rows) == 95, len(rows)
    return [(r[1][4:], r[3]) for r in rows]


def entries():
    dest = {}
    files = sorted((ROOT / 'res/tsc/en/Stage').glob('*.txt')) + sorted((ROOT / 'res/tsc/en').glob('*.txt'))
    for f in files:
        for m in re.finditer(r'<TRA(\d{4}):(\d{4}):(\d{4}):(\d{4})', f.read_text(encoding='latin1')):
            dest.setdefault(int(m[1]), []).append(dict(source=f.name, event=int(m[2]), x=int(m[3]), y=int(m[4])))
    pick = {}
    for stage, rows in dest.items():
        doors = [r for r in rows if 90 <= r['event'] <= 99 and r['source'] != '0.txt']
        pick[stage] = (doors or rows)[0]
    return pick


def level_select():
    s = (ROOT / 'src/data_converted_part1.c').read_text(encoding='utf-8', errors='replace')
    out = []
    for i in range(22):
        body = re.search(r'const unsigned char LS_%02d\[\] = \{(.*?)\};' % i, s, re.S)[1]
        out.append(bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', body)))
    return out


def battery(ls, stage=None, x=None, y=None, flags_set=(), flags_clear=(), song=None):
    """8 KiB cartridge RAM: fixture header/config, slot 0 primary and backup.
    song: the saved music (system_save's second word), which loading plays."""
    base = bytearray(FIXTURE.read_bytes()[:0x100] + bytes(0x2000 - 0x100))
    base[0x1ffc:0x2000] = b'TEST'
    head = bytearray(ls[0:0x14])
    if stage is not None:
        head[0:2] = stage.to_bytes(2, 'big'); head[4:6] = x.to_bytes(2, 'big'); head[6:8] = y.to_bytes(2, 'big')
    if song is not None:
        head[2:4] = song.to_bytes(2, 'big')
    head[10:12] = head[8:10]  # full health
    flags = bytearray(ls[0x100:0x300])  # TSC flag n: byte n>>3, bit n&7
    for n in flags_set: flags[n >> 3] |= 1 << (n & 7)
    for n in flags_clear: flags[n >> 3] &= ~(1 << (n & 7)) & 0xff
    body = b'CSMD' + bytes(head) + ls[0x20:0x48] + ls[0x60:0x78] + ls[0x80:0x90] + bytes(flags)
    assert len(body) == 616
    body = body + bytes(0x300 - len(body))
    total = (0x10101010 + sum(int.from_bytes(body[i:i + 4], 'big') for i in range(0, 0x300, 4))) & 0xffffffff
    base[0x100:0x400] = body; base[0x400:0x700] = body
    base[0xc0:0xc4] = total.to_bytes(4, 'big'); base[0xc4:0xc8] = total.to_bytes(4, 'big')
    return bytes(base)


def scenarios():
    ls = level_select(); pick = entries(); out = []
    for sid, (pxm, name) in enumerate(stages()):
        e = pick.get(sid)
        state = ls[LS_FOR_STAGE[sid]]
        if e is None:
            out.append(dict(id='s%03d-%s' % (sid, pxm.lower()), stage=sid, name=name, skipped='no <TRA> into this stage'))
            continue
        out.append(dict(id='s%03d-%s' % (sid, pxm.lower()), stage=sid, name=name, entry=e, ls=LS_FOR_STAGE[sid],
                        battery=battery(state, sid, e['x'], e['y'])))
    for i, state in enumerate(ls):
        sid = int.from_bytes(state[0:2], 'big')
        out.append(dict(id='ls%02d-%s' % (i, LS_NAMES[i]), stage=sid, name=LS_NAMES[i], ls=i, battery=battery(state)))
    return out


def extra_scenarios():
    """Set pieces no stage entry reaches; run only when named with --only.
    xt1: Toroko's fight with her bus song. Sand Zone's Storehouse door (entity at
    225,36, event 230 in Sand.txt) plays the cutscene into the fight (event 232,
    <TRA0035:0500) when flag 278 is set and 620 is not; Quote starts at the door
    and the script presses Down (talk). The fight itself plays Gravity (<CMU0004),
    a resident song, not Toroko's streamed theme (song 40).
    xt2: the same fight with Toroko's streamed theme (PLAN S2): when the game's
    music variable becomes Gravity (4), the harness writes 40 into it and the game
    starts the stream on its next music check (game.c play_music_track). Only
    the song differs from xt1; it is a measurement scenario, not the game's own
    music choice.
    xt3..xt5: stages whose own entry events stream their song (Hell1/Hell2
    <CMU0036 Running Hell, MazeM <CMU0020 Labyrinth Fight). The stage scenarios
    load a level-select save whose music is another, resident song; these
    copies save the stage's own song instead, which loading plays: the same
    room with the music the game plays there. xt6 is a calm control."""
    ls = level_select()
    fight = battery(ls[8], 10, 225, 36, flags_set=(278,), flags_clear=(620,))
    base = {s['id']: s for s in scenarios()}
    def own_song(xid, sid, song, name):
        s = dict(base[sid]); e = s.get('entry')
        s.update(id=xid, name=name, song=song,
                 battery=battery(ls[s['ls']], s['stage'], e['x'], e['y'], song=song) if e else battery(ls[s['ls']], song=song))
        return s
    return [dict(id='xt1-torokofight', stage=10, name='Toroko fight (Storehouse cutscene)', ls=8, talk=True, battery=fight),
            dict(id='xt2-torokofightbus', stage=10, name='Toroko fight with Toroko\'s streamed theme', ls=8, talk=True,
                 song_from=4, song_to=40, battery=fight),
            own_song('xt3-hell1bus', 's080-hell1', 36, 'Sacred Ground B1 with Running Hell (streamed)'),
            own_song('xt4-hell2bus', 's081-hell2', 36, 'Sacred Ground B2 with Running Hell (streamed)'),
            own_song('xt5-labyrinthmbus', 'ls11-labyrinthm', 20, 'Labyrinth M with Labyrinth Fight (streamed)'),
            # Control: a calm room with the same streamed song and the same switch.
            own_song('xt6-startbus', 's013-start', 36, 'Start Point with Running Hell (control)')]


def main():
    p = argparse.ArgumentParser()
    p.add_argument('build'); p.add_argument('rom'); p.add_argument('region', choices=['Ntsc', 'Pal']); p.add_argument('label')
    p.add_argument('--only'); p.add_argument('--workers', type=int, default=4); p.add_argument('--limit', type=int, default=4200)
    p.add_argument('--burst', type=int, help='also capture every N fields while the loaded stage settles')
    p.add_argument('--long', type=int, help='instead of the short walk, N run/jump/shoot steps of 60 fields, each captured')
    p.add_argument('--trace', help='comma-separated ELF symbols or audio runtime labels: log each entry (field, master clock) after the stage settled, to trace.txt')
    p.add_argument('--spc-trace', help='with --trace: comma-separated SPC labels (the audio package\'s spc.sym), logged from --trace-from on')
    p.add_argument('--trace-from', type=int, help='first field for --spc-trace lines')
    p.add_argument('--extra-lua', help='a Lua file run after the harness set up (debug hooks); gets the config table as ...')
    p.add_argument('--lag', type=int, help='instead of the short walk, run/jump/shoot until N updates were timed; per-update cost to lag.csv, '
                                           'summary to lag-summary.json (out/lag-sweep-<label>/)')
    p.add_argument('--timeout', type=int, help='Mesen wall-clock limit per scenario in seconds (default 900 with --lag, else 400)')
    p.add_argument('--talk', action='store_true', help='with --lag: also press Down each cycle, to start NPC events (the Toroko fight in the Storehouse)')
    p.add_argument('--scene-log', action='store_true', help='with --lag on an assembly build: each update\'s draw groups and jobs to scene.txt')
    p.add_argument('--flat', help='with --lag: flat per-PC profile (flat.csv, as CS_PROFILE_FLAT) over updates A+1..B, e.g. 40-60')
    a = p.parse_args()
    if a.lag and a.limit == 4200: a.limit = 1500 + 4 * a.lag
    # The flat-profile window of tests/perf/playable_profile.lua, by the same names.
    if a.lag and not a.flat and os.getenv('CS_PROFILE_FLAT_FIRST') and os.getenv('CS_PROFILE_FLAT_LAST'):
        a.flat = '%s-%s' % (os.getenv('CS_PROFILE_FLAT_FIRST'), os.getenv('CS_PROFILE_FLAT_LAST'))
    assert re.fullmatch('[a-z0-9-]+', a.label)
    build = ROOT / 'out' / a.build; out = ROOT / 'out' / (('lag-sweep-' if a.lag else 'gfx-sweep-') + a.label)
    assert not out.exists(), 'label already used: ' + str(out)
    out.mkdir(parents=True)
    shutil.copyfile(build / a.rom, out / 'game.sfc'); shutil.copyfile(build / 'game.elf', out / 'game.elf')
    s = symbols(out / 'game.elf')
    o = json.loads((ROOT / 'out/game-flow-layout/layout.json').read_text())['offsets']
    keys = ['cs_frontend_active', 'cs_frontend_page', 'cs_frontend_cursor', 'cs_frontend_pending', 'stageID', 'tscState',
            'cs_fade_mode', 'controlsLocked', 'gameFrozen', 'cs_dialog_visible', 'cs_video_faults', 'cs_native_sprite_missing',
            'cs_native_sprite_palette_failures', 'cs_native_sprite_dropped', 'cs_native_sprite_last_type', 'cs_map_active', 'cs_map_presented', 'player', 'cs_inventory_active', 'music']
    names = a.trace.split(',') if a.trace else []
    if any(k not in s for k in names):
        # Labels inside the audio runtime are not ELF symbols: take them from its
        # WLA symbol file, placed where the ELF puts the runtime's first entry.
        audio = ROOT / 'out' / json.loads((build / 'build.json').read_text())['audio_directory'] / 'runtime.sym'
        runtime = {m[2]: int(m[1], 16) for m in re.finditer(r'(?m)^00:([0-9a-f]{4}) (\S+)$', audio.read_text())}
        base = s['cs_audio_boot'] - runtime['cs_audio_boot']
        s = dict(s, **{k: base + runtime[k] for k in names if k not in s})
    trace = ','.join('{"%s",%d}' % (k, s[k] & 0xffffff) for k in names)
    if a.spc_trace:
        # SPC program labels from the audio package's WLA symbol file.
        audio = ROOT / 'out' / json.loads((build / 'build.json').read_text())['audio_directory'] / 'spc.sym'
        spc = {m[2]: int(m[1], 16) for m in re.finditer(r'(?m)^00:([0-9a-f]{4}) (\S+)$', audio.read_text())}
        spc_trace = ',spc_trace={%s},trace_from=%d' % (','.join('{"%s",%d}' % (k, spc[k]) for k in a.spc_trace.split(',')), a.trace_from or 0)
    else:
        spc_trace = ''
    lag = ''
    if a.lag:
        # Same hooks as tools/native/prepare_playable_profile.py --cadence-only.
        irq = json.loads((ROOT / 'out' / json.loads((build / 'build.json').read_text())['audio_directory'] / 'assets.json').read_text())['cpu_symbols']
        flat = ''
        if a.flat:
            first, last = map(int, a.flat.split('-')); assert 0 <= first < last <= a.lag
            flat = ',flat_first=%d,flat_last=%d,budget=%d' % (first, last, BUDGET[a.region])
        parts = ','.join('{"%s",%d}' % (k, s[k]) for k in LAG_PARTS if k in s)
        # Retained-scene diagnostics; these globals are external only in the assembly builds.
        scene = ''.join(',%s=%d' % (n, s[k]) for n, k in [('jobs_changed', 'scene_jobs_changed'), ('job_count', 'job_count'),
                                                          ('last_job_count', 'last_job_count'), ('reused', 'cs_native_sprite_reused')] if k in s)
        scene += ',oam=%d' % s['cs_native_sprite_oam']
        if all(k in s for k in ['scene_cache_valid', 'cs_obj_dirty_rows', 'cs_native_sprite_flash', 'cs_cross_enabled']):
            scene += ',prepare=%d,cache_valid=%d,dirty_rows=%d,flash=%d,cross=%d' % (
                s['cs_native_sprite_prepare'], s['scene_cache_valid'], s['cs_obj_dirty_rows'], s['cs_native_sprite_flash'], s['cs_cross_enabled'])
        if a.scene_log:
            scene += ',jobs=%d,groups=%d,group_count=%d' % (s['jobs'], s['groups'], s['group_count'])
        lag = ',lag={begin=%d,wait=%d,idle=%d,load=%d,irq_entry=%d,irq_exit=%d%s%s,parts={%s}}' % (
            s['cs_native_sprite_begin'], s['WaitForVBlank'], s['cs_audio_idle_poll'], s['stage_load'],
            0xc00000 | irq['AudioIRQHandler'], 0xc00000 | irq['_irq_rti'], flat, scene, parts)
    (out / 'config.lua').write_text('return {o={x=%d,y=%d,health=%d},' % (o['x'], o['y'], o['health']) +
                                    ','.join('%s=%d' % (k, s[k]) for k in keys) + ',trace={' + trace + '}' + spc_trace + lag +
                                    (',extra="%s"' % str(Path(a.extra_lua).resolve()).replace('\\', '/') if a.extra_lua else '') + '}\n')
    for name in INPUTS:
        d = out / 'sources' / name; d.parent.mkdir(parents=True, exist_ok=True); shutil.copyfile(ROOT / name, d)
    todo = scenarios()
    if a.only:
        wanted = a.only.split(','); todo = [t for t in todo + extra_scenarios() if any(t['id'].startswith(w) for w in wanted)]
    proof = dict(build=str(build), rom=a.rom, region=a.region, rom_sha256=sha(out / 'game.sfc'), elf_sha256=sha(out / 'game.elf'),
                 inputs={n: sha(ROOT / n) for n in INPUTS}, fixture_sha256=sha(FIXTURE),
                 policy='Supplemental discovery probe. Injected state: a crafted battery file per scenario (stage, entry block, '
                        'flags/weapons/items of the nearest level-select state). Loaded through the real title and file picker; '
                        'all later actions are controller input. Not a release gate.')
    (out / 'proof.json').write_text(json.dumps(proof, indent=2) + '\n')
    jobs = queue.Queue()
    for t in todo:
        case = out / t['id']; case.mkdir()
        meta = {k: v for k, v in t.items() if k != 'battery'}
        (case / 'case.json').write_text(json.dumps(meta, indent=2) + '\n')
        if 'skipped' in t: continue
        (case / 'battery.bin').write_bytes(t['battery'])
        (case / 'case.lua').write_text('return {stage=%d,limit=%d,burst=%s,long=%s,lag=%s,talk=%s,song_from=%s,song_to=%s}\n' % (
            t['stage'], a.limit, a.burst or 'nil', a.long or 'nil', a.lag or 'nil', 'true' if (a.talk or t.get('talk')) else 'nil',
            t.get('song_from', 'nil'), t.get('song_to', 'nil')))
        jobs.put(case)
    lua = out / 'sources/tests/video/gfx_sweep.lua'
    lock = threading.Lock(); done = [0]; total = jobs.qsize()

    def worker(n):
        wdir = out / ('worker-%d' % n)
        runtime = subprocess.run(['powershell', '-NoProfile', '-File', str(ROOT / 'tools/native/gfx_sweep_worker.ps1'), '-Out', str(wdir), '-Mesen', MESEN],
                                 capture_output=True, text=True, check=True).stdout.strip().splitlines()[-1]
        rom = wdir / 'game.sfc'; shutil.copyfile(out / 'game.sfc', rom)
        env = dict(os.environ, DOTNET_BUNDLE_EXTRACT_BASE_DIR=runtime, CS_SWEEP_OUT=str(out).replace('\\', '/'))
        while True:
            try: case = jobs.get_nowait()
            except queue.Empty: return
            srm = wdir / 'battery' / 'game.srm'
            if srm.exists(): srm.unlink()
            shutil.copyfile(case / 'battery.bin', srm)
            env['CS_SWEEP_CASE'] = str(case).replace('\\', '/')
            args = [str(wdir / 'Mesen.exe'), '--testRunner', '--noaudio', '--doNotSaveSettings', '--snes.ppuExtraScanlinesBeforeNmi=0',
                    '--snes.ppuExtraScanlinesAfterNmi=0', '--snes.disableFrameSkipping=true', '--timeout=%d' % (a.timeout or (900 if a.lag else 400)),
                    '--snes.region=' + a.region, '--debug.scriptWindow.allowIoOsAccess=true'] + (['--snes.spcClockSpeedAdjustment=0'] if a.lag else []) + [str(lua), str(rom)]
            started = time.time()
            r = subprocess.run(args, env=env, capture_output=True)
            try: json.loads((case / 'result.json').read_text())
            except (OSError, ValueError): (case / 'result.json').unlink() if (case / 'result.json').exists() else None
            if not (case / 'result.json').exists():
                (case / 'result.json').write_text(json.dumps(dict(status='crashed', exit_code=r.returncode,
                                                                  stderr=r.stderr.decode(errors='replace')[-2000:])) + '\n')
            with lock:
                done[0] += 1
                print('%3d/%d %-28s %5.1fs %s' % (done[0], total, case.name, time.time() - started,
                                                 json.loads((case / 'result.json').read_text())['status']), flush=True)

    threads = [threading.Thread(target=worker, args=(n,)) for n in range(a.workers)]
    for t in threads: t.start(); time.sleep(3)
    for t in threads: t.join()
    summary = []
    for t in todo:
        case = out / t['id']; meta = json.loads((case / 'case.json').read_text())
        res = json.loads((case / 'result.json').read_text()) if (case / 'result.json').exists() else None
        summary.append(dict(meta, result=res))
    (out / 'summary.json').write_text(json.dumps(summary, indent=1) + '\n')
    sheets(out, summary)
    if a.lag:
        lag_summary(out, summary, a.region)
    bad = [x['id'] for x in summary if x.get('result') and (x['result']['status'] != 'done' or any(x['result']['counters'].values()))]
    print('scenarios', len(summary), 'flagged', len(bad), bad)


BUDGET = {'Ntsc': 357366, 'Pal': 425568}
# Top-level calls of the game loop (src/game.c game_main), timed inclusively per update
# in lag mode; names the build inlined are skipped.
LAG_PARTS = ['cs_fade_update', 'hud_update', 'camera_update', 'tsc_update', 'window_update', 'effects_update', 'player_update',
             'entities_update', 'player_draw', 'entities_draw', 'song_fade_update', 'cs_native_sprite_prepare', 'spcProcess',
             'vdp_vsync', 'oamUpdate', 'consoleVblank', 'cs_background_vblank', 'cs_water_vblank', 'cs_current_vblank',
             'stage_upload_map', 'manual_oam_clear', 'cs_core_service', 'cs_core_upload', 'update_pause',
             # nested: foreground audio pumps and the scene builder's steps
             'cs_sfx_poll', 'cs_audio_poll', 'cs_sfx_service', 'resident_service', 'collect_group', 'cs_native_sprite_upload',
             'cs_obj_cache_request', 'cs_scene_repin_asm', 'assign_palette', 'cs_native_sprite_entity', 'sound_play']


def lag_stats(case, region):
    """Per-update cost of one scenario. Updates containing a stage load or shown
    with the map screen are counted apart (a load is not gameplay slowdown)."""
    import csv
    path = case / 'lag.csv'
    if not path.exists(): return None
    rows = list(csv.DictReader(path.open()))
    play = [r for r in rows if int(r['load']) == 0 and int(r['map']) == 0]
    # Over budget = demand above one field: the update interval minus the VBlank
    # wait, plus the audio IRQ bodies taken during the wait. The idle audio poll
    # inside the wait only fills time left over (it starts no later than line
    # 176 and only while audio work is pending), so it cannot make an update
    # late; counting it (summarize_frame_deadlines v4 'work') makes a faster
    # update look slower. The v4 count is kept as work_over_budget.
    for r in play: r['demand'] = int(r['elapsed']) - int(r['wait']) + int(r['irq_in_wait'])
    work = [r['demand'] for r in play]
    budget = BUDGET[region]
    over = [r for r in play if r['demand'] > budget]
    worst = max(play, key=lambda r: r['demand']) if play else None
    return dict(updates=len(rows), measured=len(play), load_updates=len(rows) - len(play),
                over_budget=len(over), worst=worst['demand'] if worst else None,
                worst_update=int(worst['update']) if worst else None, worst_field=int(worst['field']) if worst else None,
                mean=round(sum(work) / len(work)) if work else None,
                p95=sorted(work)[int(len(work) * 0.95)] if work else None,
                # A dropped frame: the update interval spans more than one field
                # (budget = field length). Demand is work without the elastic
                # idle audio poll, which only fills wait time left over.
                dropped=sum(1 for r in play if int(r['elapsed']) * 2 > budget * 3),
                dropped_fields=sum(max(0, round(int(r['elapsed']) / budget) - 1) for r in play),
                work_over_budget=sum(1 for r in play if int(r['work']) > budget),
                over_in_text=sum(1 for r in over if int(r['tsc']) != 0), over_in_fade=sum(1 for r in over if int(r['fade']) != 0),
                stages=sorted({int(r['stage']) for r in rows}),
                # Mean inclusive time per top-level call: in over-budget updates and in the rest.
                parts_over=part_means(over), parts_within=part_means([r for r in play if r['demand'] <= budget]))


def part_means(rows):
    if not rows: return {}
    keys = [k for k in rows[0] if k.startswith('p_')] + ['irq_outside_wait']
    return {k[2:] if k.startswith('p_') else k: round(sum(int(r[k]) for r in rows) / len(rows)) for k in keys if k in rows[0]}


def lag_summary(out, summary, region):
    proof = json.loads((out / 'proof.json').read_text())
    rows = []
    for x in summary:
        st = lag_stats(out / x['id'], region)
        rows.append(dict(id=x['id'], status=(x.get('result') or {}).get('status', x.get('skipped') and 'skipped'), lag=st))
    (out / 'lag-summary.json').write_text(json.dumps(dict(rom_sha256=proof['rom_sha256'], region=region, budget=BUDGET[region],
                                                          definition='over budget: demand above one field; demand = update interval (cs_native_sprite_begin '
                                                                     'to the next) minus WaitForVBlank plus audio IRQ bodies inside the wait. work_over_budget '
                                                                     'also adds the idle audio poll inside the wait (summarize_frame_deadlines v4). Updates '
                                                                     'containing stage_load or the map screen are excluded.',
                                                          scenarios=rows), indent=1) + '\n')
    hit = sorted([r for r in rows if r['lag'] and r['lag']['over_budget']], key=lambda r: -r['lag']['worst'])
    print('lag: %d scenarios measured, %d with updates over budget' % (sum(1 for r in rows if r['lag']), len(hit)))
    for r in hit:
        l = r['lag']; print('  %-26s over %4d/%4d dropped %4d (%4d fields) worst %7d mean %7d' % (
            r['id'], l['over_budget'], l['measured'], l['dropped'], l['dropped_fields'], l['worst'], l['mean']))


def sheets(out, summary):
    """Contact sheets: one row per scenario, its captures side by side at half size."""
    from PIL import Image, ImageDraw
    rows = [x for x in summary if x.get('result') and x['result'].get('captures') is not None]
    per = 8
    for start in range(0, len(rows), per):
        chunk = rows[start:start + per]
        sheet = Image.new('RGB', (128 * 10 + 140, 112 * len(chunk)), (40, 40, 40)); d = ImageDraw.Draw(sheet)
        for r, x in enumerate(chunk):
            d.text((4, r * 112 + 4), x['id'][:22], fill=(255, 255, 0)); d.text((4, r * 112 + 20), x['result']['status'], fill=(255, 255, 255))
            bad = {k: v for k, v in x['result']['counters'].items() if v}
            if bad: d.text((4, r * 112 + 36), str(bad)[:22], fill=(255, 80, 80))
            pngs = [c['name'] for c in x['result']['captures']][:10]
            for c, name in enumerate(pngs):
                f = out / x['id'] / (name + '.png')
                if f.exists():
                    im = Image.open(f).convert('RGB').resize((128, 112)); sheet.paste(im, (140 + c * 128, r * 112))
        sheet.save(out / ('sheet-%02d.png' % (start // per)))


if __name__ == '__main__':
    main()
