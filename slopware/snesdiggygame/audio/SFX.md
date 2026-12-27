# Effects and machine state

See [FIDELITY.md](FIDELITY.md) for current-build results. The detailed historical run
measurements below retain the earlier subsystem revision identified by their
run paths; current SFX results are recorded in the root VALIDATION.md.

The reusable allocator owns DSP voices 6 and 7. Gameplay now uses 13
project-authored sound designs: eleven one-shots and the drill/jet loops.
Six shared synthesized grains occupy **576 BRR bytes**. Eight-step pitch and
volume sequences create gritty impacts, bright pickups, rising purchase/core
chimes, a falling rescue cue, a low drill motor and filtered jet noise.
No downloaded SFX samples are used. `tools/sfx_data.py` builds the bank with
loop-aware Gaussian pre-emphasis; existing BRRtools/Tepples credits still apply.
The triangular fixture remains only for standalone diagnostic music.

| ID | Sound |
| --- | --- |
| 0 / 1 | Drill hit / rock break |
| 2 / 3 | Purchase or sale / shop opening |
| 4 / 5 | Ore pickup / rescue |
| 6 / 7 | Jump / core recovery |
| 8 / 9 | Drill motor / jet (machine-state API only) |
| 10 / 11 / 12 | Equipment / blocked action / station travel |

One-shots last 125, 250 or 500 ms plus release. Their volume follows a shaped
sequence, with changes limited to one gain step per base tick. Held machines
use lower-amplitude grains so pickups remain clear. The music gain remains 32
and the effects bus remains 64 in gameplay.

`python audio/tools/audition_sfx.py` produces individual WAVs and `all-sfx.wav`
in `audio/build/sfx-previews/` by executing the actual SPC700/DSP. Its report
checks command acknowledgement, non-silence, clipping and release, and binds
previews to the SPC hash. These are reviewable previews, not a claim of human
listening approval.

`audio_enqueue(AUDIO_SFX, id, priority)` accepts IDs 0..7 and 10..12 and an unsigned priority
0..255. It chooses a free voice first, otherwise the lowest-priority voice
(voice 6 wins ties). A weaker request returns `AUDIO_PRIORITY_REJECTED`; equal
priority may replace an effect. An accepted replacement reserves its priority
immediately while the previous sound releases. A lower-priority later request
cannot replace that reservation.

A matching playing or pending ID within eight base ticks merges into that
event and may raise its priority. The 31.25 ms cooldown starts on acceptance
and again on actual start; a merged event does not extend it. Identical events
outside the cooldown can use the other voice or replace a voice normally.
The wrapping `sfx_merged`, `sfx_rejected`, `sfx_started` and `sfx_steals` counters
are available through status queries. Rejected requests also count as protocol
errors, as they did in the diagnostic allocator.

New notes start with zero DSP volume and attack in eight steps. A transient
begins releasing after 32 base ticks; release takes at most eight steps.
The engine then zeros GAIN and waits two further base ticks before allowing
reuse on a subsequent update. Timing comes from the autonomous 256 Hz SPC
clock. Pending timer work can compress updates during recovery; the execution
test also checks the actual DSP reuse interval, not just the state counter.
`STOP_ALL` immediately silences both effect voices and clears pending effects.

`AUDIO_SFX_GAIN` accepts 0..127 independently of music gain. Nine command-time
cached levels apply the attack/release multiplier without a multiply in each
base update. `sfx_volume()` writes only the two effect volume registers; using
the generic music volume routine here exceeded the combined stress budget.

## Machine API

Call `audio_machine_state(flags)` with drill bit 0 and jet bit 1. Both flags may
be set; jet takes precedence. Turning off jet while drill remains requested
returns to drill through a silent handoff. The loop uses voice 7 at priority 4.
An effect can suspend it; when the effect finishes, the engine consults the
latest state before resuming. Repeating unchanged state refreshes its lifetime
without retriggering the sound.

Refresh nonzero state at least once within two seconds. A 512-base-tick watchdog
clears the state and releases the loop if refreshes stop, even while the SNES
host is stalled. The ROM refreshes held controls every 30 host frames. Legacy
`AUDIO_LOOP` values 0, 1 and 2 map to off, drill and jet with the same watchdog.

`audio_set_scene(scene)` clears machine state on every accepted call. Scene IDs
are world 0, shop 1, pause 2, rescue 3, title 4 and victory 5. Only world accepts
nonzero machine state. Returning to world requires a fresh state request.
Scene changes leave music and transient effects running; their desired behavior
is explicitly controlled by the host. `STOP_MUSIC` preserves machines;
`STOP_ALL` clears them. Neither stop changes the current scene.

See `protocol.h` for opcodes 15/16 and `STATUS.md` for selectors 11..16.
The host functions enqueue bounded commands and return queue acceptance,
not the eventual SPC command status. Inspect `audio_status` after completion.

## Interactive controls and reproducible execution

- L toggles drill; Select+L toggles jet while retaining drill state.
- Select+B cycles priority 10, 50, 255, 1; B triggers the selected effect.
- Select+X cycles scenes and clears the ROM's held machine flags.
- Select+A toggles solo for the selected music slot, restoring earlier mutes
  when solo is turned off. Up/down selects a slot and moves an active solo.
- R toggles the selected mute and exits solo; Y stops all and clears held flags.

PRI, MACH and SCENE on the bottom line are hexadecimal host controls. They
describe requested settings, not an atomic SPC status snapshot.

```powershell
C:\Python310\python.exe audio/build.py --host vbcc
C:\Python310\python.exe audio/depth_test.py --sfx
C:\Python310\python.exe audio/depth_test.py --sfx --host vbcc
C:\Python310\python.exe audio/depth_test.py --controls
C:\Python310\python.exe audio/depth_test.py --controls --host vbcc
```

`test.py` includes these cases in the full regression command. Each run records
host port writes, DSP checks, state, provenance, and a WAV rendered by executing
the captured SPC with those port writes. The SFX case checks concurrent effects,
duplicate merging/retriggering, protected pending priorities, smooth releases,
silent key-ons, loop suspension/latest-state resume, watchdog expiry during
paused host service, scene resets, separate bus gains, and two-song depth/jump
load. The controller case drives real SNES inputs and asserts no active-picture
VRAM writes on either host build.

Passing SFX runs are `ec695083da5549efbed1d8fb1144fdf9` (LLVM host) and
`f8ce979cabed43198dd872bdd380131e` (vbcc), under `build/depth-runs/`.
Both recorded 71 effect starts, 1,124 volume changes, one merged duplicate,
one expected rejection, two steals, and one watchdog expiry. Maximum queued
base ticks were 15; maximum hardware timer read was four. No clock ticks were
lost, stack guards stayed intact, and the shortest observed DSP reuse interval
was 24,852 half-cycles (12.135 ms). Sampled hardware SP minima were $E3 on both hosts.
Both host-control and query-page tests pass. The WAVs are unlistened; these
measurements do not establish the artistic suitability of the tones.
