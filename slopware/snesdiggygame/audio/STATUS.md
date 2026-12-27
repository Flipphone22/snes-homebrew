# Runtime status and the live test-ROM page

See [FIDELITY.md](FIDELITY.md) for current-build results. The detailed run
measurements below retain the earlier subsystem revision identified by their
run paths.

`audio_query(selector, index)` enqueues opcode 14 on the normal transport.
After the consumed-token ACK, a successful response updates
`audio_reply_selector`, `audio_reply_index`, `audio_reply_lo` and
`audio_reply_hi`, then increments the wrapping `audio_queries` byte. Consumers
watch that counter to distinguish new responses. An invalid selector or index
returns `AUDIO_BAD_ARGUMENT` without publishing a successful response.

The SPC holds reply bytes in its output ports 2/3. Its tracker, fades, SFX and
256 Hz clock continue, but the port-2 heartbeat is temporarily suppressed so it
cannot overwrite unread data. A new query replaces those two bytes; any normal
command restores the heartbeat and protocol version. The host copies replies
before publishing another command. A delayed query ACK can be recovered without
replaying the command; recovery does not mistake reply byte 3 for a version.
CPU-to-SPC argument latches remain independent of these output latches.

| Selector | Index | Low reply byte | High reply byte |
| --- | --- | --- | --- |
| 0 mode | ignored | Protocol version | 0 stopped, 1 fixture, 2 native |
| 1 depth | ignored | Requested world row low | Row high |
| 2 progress | ignored | Smoothed progress low | Progress high |
| 3 target | ignored | Target progress low | Progress high |
| 4 context | 0–1 | Canonical song ID, or 255 disabled | Current order; ignore if disabled |
| 5 slot | 0–5 | Canonical owner song, plus bit 6 for silence wait and bit 7 for fresh-note wait; 255 if native music stopped | Depth gain 0–64 |
| 6 debt | ignored | Maximum queued 256 Hz ticks low | High |
| 7 errors | ignored | Wrapping command-error count | Maximum hardware timer read |
| 8 banks | ignored | Resident song mask, currently 15 | Enabled context mask, or 0 if native music stopped |
| 9 clock | ignored | Live wrapping base tick | Consumed count before this query |
| 10 transition | ignored | Depth state 0–4 | Lower-song ID for a pair, otherwise 255 |
| 11 SFX voice | 0–1 | Fixture ID 0..9, or 255 idle | Alpha 0..8 in low nibble; mode 0 idle, 1 playing, 2 release, 3 silent wait in high nibble |
| 12 machine | ignored | Drill/jet flags | Scene in low nibble; selected loop 0 off, 1 drill, 2 jet in high nibble |
| 13 SFX policy | ignored | Wrapping merged count | Wrapping priority rejection count |
| 14 SFX activity | ignored | Wrapping started count | Wrapping steal count |
| 15 watchdog | ignored | Remaining 256 Hz ticks low | High |
| 16 machine expiry | ignored | Wrapping watchdog expiry count | Zero |

Each response is internally consistent at command service time. A series of
queries is not one atomic multi-field snapshot. Query ownership describes the
assigned song context; a source slot may be silent. Depth gain is a multiplier
separate from tracker/envelope/bus gain, not the current stereo DSP volume.
All four banks are resident, so readiness is a real fixed mask rather than a
simulated streaming state. Queries do not write emulated SPC memory from the host.

Hold Select and tap R in the audio lab to switch between help and live status.
The status page shows six owners/gains/wait flags, depth state/pair, resident
banks, timer debt, error counters, both context songs/orders, progress and
target. Numeric fields are hexadecimal; gain `40` means unity. WAIT 1 is the
silence interval, 2 is the fresh-note wait, and 3 is both. The page submits at
most one query every four host frames, with a complete query cycle in 64 frames.
Display updates are spread across frames to fit both compilers' VBlank budget.
A page rebuild uses forced blank and resumes incremental writes at a fresh frame.
Closing the page sends a normal PING to restore the raw heartbeat/version ports.

```powershell
C:\Python310\python.exe audio/depth_test.py --status
C:\Python310\python.exe audio/depth_test.py --status --host vbcc
```

The test holds a reply while host service is delayed, checks that the SPC clock
continues, injects and recovers a lost query ACK, rejects invalid selectors and
indices, and verifies real VRAM text plus the live page's bounded queue. It
checks for VRAM writes during active picture, timer loss, debt and stack-guard
corruption. Captures use actual SPC execution with the recorded host commands.
`build/latest-status-run-<host>.txt` points to successful evidence.

Both host builds pass on the 59,800-byte SPC payload ending at `$EAC8`.
The retained query cases complete 45 successful queries on LLVM and 46 on vbcc, including one recovered
late ACK. Their three argument errors and one timeout are intentional injections.
Maximum software debt and hardware timer read are four ticks, with no lost
clock ticks, stack damage or active-picture VRAM writes. Evidence is in
`build/depth-runs/7ab0956b492a44479816919819469a2d/` (LLVM) and
`build/depth-runs/aeda622226864e1791ad9624e866f2b2/` (vbcc). Controller and ordinary
protocol suites also pass on both hosts after the display changes.

Visual tests disable SNES frame skipping and save actual rendered PPU RGB pixels
as PPM, then losslessly encode PNG with Pillow. No pixels are synthesized or
edited. Raw PPMs, PNGs, real VRAM assertions and `display.txt` accompany each
status run. Captured audio remains actual SPC execution, with no listening
judgment claimed.
