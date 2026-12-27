# Standalone depth controller

`audio_set_depth(uint16_t world_row)` uses the shared nonblocking host queue and
opcode 13. Rows are unsigned; values above the final band select devhell2.
No game structures or host-frame timing enter the SPC policy.

The editable `arrangements/depth.json` supplies band starts at rows 96-143,
276-323 and 456-503. Forty-eight rows map to 768 progress units. SPC-clock
smoothing advances at 128 units/second, so traversing a full band takes at least
six seconds. `arrangements/overlap.json` authors twelve 64-step segments per pair:
each segment fades one outgoing part down, an incoming part up, or both during
the percussion bridge. Each complete gain leg takes half a second.

Tonal parts from different songs may not overlap. The old tonal group leaves
before the new one enters, with at least 64 progress steps of separation. A
percussion bridge carries the sparse middle. My Street channel 2 and devhell1's
mixed hit/screech channels count as tonal, so instrument changes cannot bypass
this constraint. Percussion overlap is intentionally asynchronous; the different
source tempos do not establish matching beats or bars.

A physical voice reaches zero before changing context, observes the DSP silence
delay, and waits for a fresh incoming source note before fading up. In a zero-gain
gap either silent owner may remain until its next audible leg. A sparse source
may wait longer for its next note.

Stopping depth updates holds the exact target progress and gains. Reversals use
the same authored gain curves backwards and ramp from current gains. Each song keeps its
own tracker tempo and instrument automation, including while its parts are
unowned. Beyond an endpoint by four rows, the unused context is retired after
all six slots have transferred. Small movements near an endpoint retain both
contexts. Requesting the neighboring single-song zone still traverses its band.

A request outside the current pair fades every current slot to zero, releases
all six DSP voices, waits at least one additional 128 Hz interval, and initializes
the latest requested zone. Further requests during that drain replace the
destination. There is never a third context. Cold starts and restarts enter at
zero gain, observe a silence delay, and wait for fresh notes. All sample banks
remain resident; no sample memory is overwritten.

The authored context entry cue is initialized order 0 / row 0; each newly
acquired physical part enters on its next source note. The converter rejects
other cues, invalid bands, schedules that overlap one physical voice, and any
curve position that exposes tonal slots from both songs. It checks every
instrument selection in the confirmed source files, including selections without
new notes. Run `C:\Python310\python.exe audio/tools/overlap_policy.py` to inspect
all 769 curve positions per pair in `build/overlap-policy.json` and the source
roles in `build/role-audit.json`.

The engine preserves each source's independent clock and automation. It does not
seek to an arbitrary row or claim bar synchronization. The sparse schedules are
authored and mechanically checked; actual listening acceptance remains pending.

## Execution tests

After `audio/build.py` (add `--host vbcc` to build both hosts):

```powershell
C:\Python310\python.exe audio/depth_test.py --all-pairs
C:\Python310\python.exe audio/depth_test.py --all-pairs --host vbcc
C:\Python310\python.exe audio/depth_test.py --from-song 0 --to-song 1 --hold-seconds 220
C:\Python310\python.exe audio/depth_test.py --controls --host vbcc
```

Each case exercises a held intermediate depth, reversal, endpoint/context
retirement, skipped-zone retargets during a drain, music stop/depth restart,
simultaneous SFX, delayed host servicing and a burst of 20 coalesced host requests.
The long-hold option extends the intermediate overlap without additional host
commands. Mesen checks actual DSP gains/pitch/instruments and silent fresh-note
transfers, stack guards, elapsed SPC cycles and a 16-tick software-debt ceiling.
Every successful case replays its recorded CPU port writes through the actual
SPC renderer to produce `transition.wav`; capture reports mark audition status
as `listened: false`.

Outputs use unique `build/depth-runs/<UUID>/` directories. A successful full
matrix writes `build/latest-depth-suite-<host>.txt`. Each run has linked symbols,
ROM/SPC/test/config hashes, `depth.csv`, timing counters, the engine snapshot,
port trace and capture provenance. A failed case leaves evidence but never
updates the successful-suite pointer.

## Current validation and retained baselines

The sparse-policy engine passes both current core matrices. All six depth
directions peak at 5, 5, 4, 4, 4, 4 pending ticks on each host. The tests inspect
actual DSP audibility for the tonal-overlap rule as well as silent transfers,
fresh notes and rendering masks for parked parts. [VALIDATION.md](VALIDATION.md)
links the current hash-bound reports. Both extended matrices also pass all six
mixes in every direction; their pending-tick peaks are 14, 6, 8, 12, 4, 5 on
LLVM and 15, 6, 8, 9, 4, 4 on vbcc. All twelve command-replayed captures pass.

The earlier measurements below describe retained revisions, not the current
compiled engine.

The retained host-load baseline uses the same 59,800-byte payload size and an
optimized all-slot drain. Its complete matrices peak at 5, 4, 5, 9, 3, 4 queued
ticks on LLVM and 5, 5, 5, 9, 3, 4 on vbcc. Both retain the 16-tick ceiling and
pass timer/stack checks. The heavy-load case measures the dedicated drain at
2,578 SPC half-cycles (1.259 ms). Exact baseline ROM/SPC hashes and all case
directories are in `build/regressions/llvm-mos-fb52b931645e4de6a13977364061191e.json`
and `build/regressions/vbcc-aae2735c01164add9575dcdf0032b071.json`.

The extended baseline test subsequently found a timing-budget failure on both
hosts after four 220-second mixes: peak software debt reached 17 ticks during
the fifth mix, against the unchanged limit of 16. No hardware timer loss was
observed before the guard stopped execution. Failed runs are
`build/held-runs/482ef808933b40f4b7da750ee58fa97d` and
`build/held-runs/4c3d3b54e9fe4cab9a3a7a6d2c5adab4`. The shorter baseline suites do
not establish an indefinite overlap bound. The current sparse policy, assembly render/fade paths and parked silent parts
pass fresh core and full held tests; the reports above supersede this baseline.

`C:\Python310\python.exe audio/held_test.py --all-pairs` runs a separate extended
matrix with six held ownership distributions per direction, continuous SFX and
machine-state refreshes. Add `--host vbcc` for that host. Each mix is held for
220 SPC seconds on My Street pairs and 60 seconds otherwise, and must cross a
natural loop boundary in both contexts. This suite can take a long time.
`--jobs 6` executes independent cases in parallel, retaining a separate emulator,
UUID and output directory for each. Its
`holds.csv`, DSP checks, timer/stack measurements and actual command replay live
in unique `build/held-runs/` directories. `--seconds 2` is a short runner check
and explicitly does not claim complete-loop coverage. A successful matrix alone
updates `build/latest-held-suite-<host>.txt`.

The SFX revision also passes both complete matrices with the 59,800-byte payload
ending at `$EAC8`. Queued tick maxima are 5, 4, 15, 15, 3 and 4 in canonical test
order on both hosts, below the same 16-tick limit. Each matrix records 132 silent
transfers and no lost timer ticks or damaged stack guards. The longest logical
update is 29,838 half-cycles (14.569 ms). Current manifests are
`suite-959259a42c304220bd76677f147fa685.json` (LLVM) and
`suite-b090d6ad04314dcca82b7092854dbab2.json` (vbcc) in `build/depth-runs/`.
The combined SFX stress and expanded controller tests are described in `SFX.md`.
The earlier measurements below remain the baseline for the long-hold case.

Both host matrices pass with the 58,513-byte payload ending at `$E5C1`.
Across the six cases, LLVM checks 63,804 sequencer DSP outputs and 167,352
post-ramp DSP volumes; vbcc checks 63,805 and 167,424 respectively. Each matrix
observes 132 silent ownership changes. Maximum queued 256 Hz ticks per pair are
5, 4, 14, 14, 3 and 4 in the order printed by `--all-pairs`, below the unchanged
16-tick ceiling. No hardware timer ticks are lost; maximum hardware timer read
is five ticks. The longest single logical update is 29,836 half cycles
(14.568 ms); the largest fade update is 4,632 half cycles (2.262 ms), including
ownership bookkeeping. Hardware SP remains at or above `$EB` at traced updates;
software stack guards remain intact.

The additional My Street→7basement case holds the intermediate blend for
220 requested seconds (past My Street's complete loop boundary). It checks
91,031 sequencer DSP outputs and 26,052 fade volumes. Peak queued ticks are 10,
maximum hardware read is four, and the longest logical update is 31,792 half
cycles (15.523 ms). All thirteen host-command WAV replays acknowledge every
recorded command and are nonzero and unclipped. They have not been listened to.

Evidence:

- LLVM matrix: `build/depth-runs/suite-8ca6b3ee5bb247d8b63c8a6f8bcaffa2.json`
- vbcc matrix: `build/depth-runs/suite-ea8631c33e974649bdf8356e0d65a2d3.json`
- Long hold: `build/depth-runs/11665b8ff97e40739b12437d7eadb292/`

The longer hold covers one progress value of one pair; it is not an exhaustive
CPU bound for every future arrangement, SFX policy or ownership combination.

The `--controls` case also passes on both hosts. It drives real SNES controller
inputs through Mesen's input callback, checks Select taps, depth chords, held
up/down movement, direct-play cancellation and music stop, then captures the
actual command replay and screen. Depth chords do not accidentally cycle the
selected song. These results are in `8fe4e342158f46fcb1debdf3760cbe21` (LLVM) and
`7ed98fea7468488daac386b10a36d4e4` (vbcc) under `build/depth-runs/`.

Internal `depth_state`: 0 direct/manual, 1 one song, 2 adjacent pair, 3 draining,
4 silent restart wait. `depth_progress` and `depth_target` are 0..768;
`depth_pair` is canonical lower-song ID or 255 in a single-song state.
These linked SPC symbols are emulator diagnostics. CPU code can use the
[`status query protocol`](STATUS.md) to read corresponding runtime fields.
