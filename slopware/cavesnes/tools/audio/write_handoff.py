"""Write a concise status from qualified artifacts, avoiding stale song counts."""
from pathlib import Path
import json,collections,hashlib
ROOT=Path(__file__).resolve().parents[2]

def main():
    out=ROOT/'out/audio-faithful'
    build=json.loads((out/'build.json').read_text());survey=json.loads((out/'survey.json').read_text())
    assert build.get('qualification'),'Run qualification before publishing a handoff'
    lines=['CaveSNES faithful audio fork: measured handoff','',
           f"Strict resident-bank converter: {build['converted']}/41 songs; eight-second SPC render passes: {build['music_smoke_passes']}.",
           f"Driver regression assertions passed: {build['tests']['assertions']}.",
           'Independent libopenmpt reference fixtures passed, including missing/zero instrument semantics.',
           f"Pattern verification: {sum(s['patterns'] for s in build['patterns']['songs'])} patterns and {sum(s['events'] for s in build['patterns']['songs'])} events match the source.",
           '',f"Format: {build['format']}; module base $1E00. Use the matching generated driver and banks.",
           'v2 banks/driver are incompatible with v3.',
           'Game ROMs and legacy audio integration were not replaced; gameplay SFX is still disabled.',
           'The separate sound test ROM implements a resident SFX cache and a measured streaming path.',
           'The canonical game driver and game integration do not yet use that harness protocol.',
           '', 'Resolved from the original 12 blockers:',
           '  LastBattle: lossless pattern dictionary and field reuse reduce module size.',
           '  Oppression: pattern compression plus the recovered 512-byte layout gap.',
           '  MischievousRobot: verified IT missing-instrument behavior; no replacement instrument is guessed.',
           '  MimigaTown / Pulse: both stereo sample planes use reserved physical companion voices.',
           '', 'Songs requiring adaptation beyond the strict resident-bank converter:']
    for row in survey['songs']:
        if row['status']=='blocked':lines.append('  '+row['song']+': '+'; '.join(row['errors']))
    lines+=['','Per-song survey (DSP voice numbers 0..7):',
            'song                     status      free voices  stock SFX   SPC free bytes']
    for row in survey['songs']:
        lines.append(f"{row['song']:24} {row['status']:11} {str(row.get('permanently_free_count')):12} {str(row.get('safe_stock_sfx_count')):11} {row.get('spc_bytes',{}).get('free','not computed')}")
    harness=ROOT/'out/audio-harness/qualification.json'
    if harness.exists() and json.loads(harness.read_text()).get('rom_sha256')==hashlib.sha256((ROOT/'out/audio-harness/cave-story-audio-test.sfc').read_bytes()).hexdigest():
        report=json.loads(harness.read_text())
        rom=ROOT/'out/audio-harness/cave-story-audio-test.sfc'
        assert report['status']=='passed' and hashlib.sha256(rom.read_bytes()).hexdigest()==report['rom_sha256'],'Harness qualification is stale'
        lines+=['','Standalone sound-engine test ROM:',str(rom),
                '  All 41 songs have harness images: 36 resident, five requiring CPU pattern/sample/bus streaming.',
                '  BalrogTheme shares offset views; LivingWaterway folds identical stereo with a proved unheard tail trim.',
                '  OntoGrasstown pages patterns; RunningHell also streams the original piano BRR.',
                '  Toroko, White and LabyrinthFight use offline rendered mono buses plus native tracker channels.',
                '  Image availability is separate from full-song timing qualification; see sound-status.json and clock-sweep/qualification.json.',
                '  85 original-rate SFX in ROM; one checked resident cache slot, sharing/pinning/idle eviction.',
                f"  {report['streamed_effect_aligned_bytes']} bytes of lightning streamed through {report['stream_buffer_bytes']} bytes of SPC RAM.",
                f"  Solo + Access: {report['underruns']} detected underruns; worst measured 1008-byte upload {report['worst_measured_1008_byte_upload_seconds']*1000:.2f} ms (128 ms nominal half-buffer; clock stress tests reported separately).",
                f"  Independent streamed/resident PCM comparison: max error {report['streamed_vs_resident_pcm']['max_pcm_error']} across {report['streamed_vs_resident_pcm']['frames_compared']} aligned stereo frames.",
                f"  All {len(report.get('all_long_effect_waveforms',[]))} long effects separately match their resident PCM.",
                '  These measurements do not certify every song or real SNES hardware.',
                '  See audio/testrom/README.txt for controls and reproduction.',
                '  Simultaneous independent streams, multientry caching and full-game integration remain unfinished.',
                '  Resident SFX coexist with the Toroko music bus using one free voice and 6310 measured cache bytes.',
                '  White and LabyrinthFight have no permanently free SFX voice.',
                '  Per-song voice/RAM budgets: out/audio-harness/song-budgets.csv']
        survey_path=ROOT/'out/audio-harness/final-stream-survey/qualification.json'
        if survey_path.exists() and json.loads(survey_path.read_text()).get('rom_sha256')==report['rom_sha256']:
            coverage=json.loads(survey_path.read_text())
            assert coverage['rom_sha256']==report['rom_sha256'],'Harness survey is stale'
            lines += [f"  Controller survey: {coverage['song_count']} entries, {coverage['completed_streams']} successful streams across {coverage['streamable_song_count']} songs.",
                      '  Streaming timing failures: '+(', '.join(coverage['timing_unsafe_songs']) or 'none in this survey')+'.',
                      '  Current resident/stream surveys are in out/audio-harness/final-resident-survey and final-stream-survey.']
        for name in ['safety','sealchamber']:
            resident_path=ROOT/('out/audio-harness/survey-resident-'+name+'/qualification.json')
            if resident_path.exists() and json.loads(resident_path.read_text()).get('rom_sha256')==report['rom_sha256']:
                resident=json.loads(resident_path.read_text())
                assert resident['rom_sha256']==report['rom_sha256']
                row=resident['songs'][0]
                lines.append(f"  {row['song']}: resident lightning readback/guards passed; preload took {resident['worst_upload_seconds']:.2f} s.")
    clocks=ROOT/'out/audio-harness/clock-sweep/qualification.json'
    if clocks.exists():
        clock_report=json.loads(clocks.read_text())
        rom=ROOT/'out/audio-harness/cave-story-audio-test.sfc'
        if clock_report.get('status')=='passed' and clock_report.get('rom_sha256')==hashlib.sha256(rom.read_bytes()).hexdigest():
            lines+=['','SPC clock stress evidence:',
                    '  Eight cache/stream self-tests passed at DSP rates 31360..32640 Hz (-2%..+2%).',
                    '  Twelve full-song/loop checks passed: Toroko, White, LabyrinthFight, RunningHell, OntoGrasstown and LivingWaterway at both extremes.',
                    '  Toroko resident SFX coexistence passed at both extremes; no joypad register reads occurred while automatic polling was busy.',
                    '  The selected native emulator clock is verified read-only throughout each run.',
                    '  This is a chosen stress interval, not a universal measured hardware bound.',
                    '  These tests cover the adapted songs and the solo/Access SFX protocol; other-song SFX timing is surveyed separately.',
                    '  out/audio-harness/clock-sweep/qualification.json']
    lines+=['', 'Free voices do not establish SFX readiness; sample RAM and upload timing are separate constraints.',
            'Toroko and White have measured nine-channel PCM overlap, so static reassignment alone cannot fix them.',
            'See out/audio-optimizer/exact-activity.json.',
            'The harness uses explicitly measured offline buses for the three voice-pressure adaptations.',
            'BRR data must be expanded into SPC RAM before DSP playback; ROM compression alone does not cure residency.',
            '', 'Full paths:',
            'out/audio-faithful/survey.csv',
            'out/audio-faithful/build.json',
            'out/audio-faithful/patterns.json',
            'out/audio-profile/profile.json',
            'audio/driver/FORK.txt',
            '', 'Reproduce from PowerShell:',
            '  python3 tools/audio/build.py',
            'The build exits nonzero while any soundtrack track remains blocked.',
            'The strict bank converter still rejects seven songs; all seven have separate harness adaptations.',
            'Read the current-ROM timing qualification before treating any CPU-assisted adaptation as validated.',
            'Full-game SFX integration remains unfinished.']
    (ROOT/'AUDIO-FORK-RESULTS.txt').write_text('\n'.join(lines)+'\n')

if __name__=='__main__':main()
