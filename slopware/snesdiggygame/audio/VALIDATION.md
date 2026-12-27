# Sparse-overlap baseline validation and measured budgets

These results describe the uncompensated sample build retained in
`build/checkpoints/sparse-overlap`. See [FIDELITY.md](FIDELITY.md) for the
current build and its validation.

The baseline artifacts use SPC SHA-256
`d9508b5eb19b81ee9db7d0d2b8dbffa8527cf3ee9c7701cbc82372d1284c96b3`.
Both hosts load the same payload. The core and extended held emulator suites passed on 2026-09-24:

- LLVM: `build/regressions/llvm-mos-1d084574e3c249c4af57bb9dee63648a.json`.
- vbcc: `build/regressions/vbcc-a328c05922f0441f8e6650d4214f4093.json`.

Both reports include six full-loop held mixes in every adjacent direction:
36 mixes per host, 72 in total. Each crosses a natural loop boundary in both
contexts, with continuous SFX and machine-state refreshes.

The core phases ran through `test.py --no-build --extended` for each host.
After all core gates and audits passed, the serial held processes were stopped
and restarted with `held_test.py --all-pairs --jobs 6` (plus `--host vbcc` for
that host). No engine binary changed. Both parallel held commands exited zero; `regression_report.py --with-held`
then verified and combined every phase. The serial extended invocations
themselves were interrupted, not successful full-command exits.

## Execution coverage

Each host passed boot upload across ROM banks, live clock and ACK consumption,
protocol version, queue saturation, identical repeated commands, token wrap,
injected ACK timeout and recovery, invalid command rejection, music/all stop,
priority contention, machine watchdogs and scene resets. Real controller input,
latched status queries and CPU/DMA load exercise the reusable host transport.

All four complete songs cross their natural loop boundaries. Per host, the
FT2 comparison checks 100,082 logical and 81,802 physical voice updates with zero
reference errors. There are 32 actual SPC full-mix, solo and all-muted captures.
Six manual context cases and six depth cases cover both directions of every
adjacent pair. Depth checks include holds, reversals, fresh-note silent handoffs,
endpoint retirement and coalesced skipped-zone jumps. DSP assertions enforce
six music/two SFX voices and the authored prohibition on cross-song tonal overlap.

Stack guards, timer accounting and command replay checks pass. Each generated
report verifies current ROM/SPC hashes, snapshot/capture hashes, fresh UUID
results and command acknowledgements. Original previews and offline sample
comparisons are distinct from SPC/S-DSP recordings. All captures remain unlistened.

## Extended held results

| Direction | Maximum pending ticks LLVM / vbcc |
| --- | ---: |
| My Street -> 7basement | 14 / 15 |
| 7basement -> My Street | 6 / 6 |
| 7basement -> devhell1 | 8 / 8 |
| devhell1 -> 7basement | 12 / 9 |
| devhell1 -> devhell2 | 4 / 4 |
| devhell2 -> devhell1 | 5 / 4 |

Each My Street mix lasts at least 220 SPC seconds; the other mixes last 60.
Across both hosts, these cases check 1,734,610 physical DSP outputs and 963,792
observations of the tonal-overlap policy. The longest logical update is 35,614
half-cycles (17.390 ms), maximum hardware timer read is five, and sampled hardware
SP remains at or above `$EB`. Stack guards and clock accounting pass. All twelve
WAV replays acknowledge every recorded command and remain below clipping.

The worst case has one tick of margin below the unchanged 16-tick debt limit.
These are measured scenario bounds; repeat the extended suite after changing
arrangements, samples or engine timing. Fully silent parts retain logical
tracker automation while skipping pitch/envelope rendering and DSP writes.
Assembly render/fade paths reduce the cost of fresh-note handoffs; the retained
failed revisions in [DEPTH.md](DEPTH.md) document why that work was necessary.

Suite manifests are `build/held-runs/suite-fe00e194ff8f4afebccb96e64445dac5.json`
and `build/held-runs/suite-408b7a61f87f46c8915aec28631513dc.json`. The verified
[local audition page](build/auditions/index.html) includes the full held captures.
All remain unlistened.

## RAM and ROM

| Allocation | Bytes / location |
| --- | --- |
| Uploaded initialized payload, including explicit BSS | 60,361 |
| Payload end | `$ECF9` |
| Space before protected software stack | 2,311 |
| Four resident BRR banks | 27,198 |
| Native event data | 16,793 |
| DSP sample directory | 92 at `$E900` |
| Reserved software stack | 2,048 at `$F600..$FDFF` |
| Diagnostics | `$FE00` |
| Reserved top page | `$FF00` |
| Zero-page allocation end | `$F0` |
| Each host ROM | 131,072 |

`build/artifact-audit.json` checks the actual linked sample addresses, loop
pointers, BRR termination flags, source hashes, protected ranges, exact payload
bytes and both ROM embeddings. Echo is disabled. All selected banks remain
resident throughout both context lifetimes; runtime streaming and bank reuse
are unnecessary for these assets. The upload starts at cartridge `$01:FF80`
and crosses LoROM bank boundaries using explicit bank/offset addressing.

## SPC timing and host load

Timer setup is verified at 256 Hz, one base tick per 8,000 SPC half-cycles.
Fades run at 128 Hz. A measured half-cycle is 1/2,048,000 second. The maximum
single-song logical update is 35,364 half-cycles (17.268 ms); the average is
14,478.72 half-cycles (7.07 ms). These are logical tracker updates, whose cadence
is independent of the 256 Hz timer. Sampled hardware stack pointer stays at or
above `$E3`; reserved software-stack guards remain intact.

Maximum pending 256 Hz ticks in canonical pair order:

| Direction | Manual LLVM / vbcc | Depth LLVM / vbcc |
| --- | ---: | ---: |
| My Street -> 7basement | 5 / 4 | 5 / 5 |
| 7basement -> My Street | 4 / 4 | 5 / 5 |
| 7basement -> devhell1 | 5 / 5 | 4 / 4 |
| devhell1 -> 7basement | 7 / 7 | 4 / 4 |
| devhell1 -> devhell2 | 4 / 3 | 4 / 4 |
| devhell2 -> devhell1 | 3 / 3 | 4 / 4 |

The software debt limit remains 16. Hardware timer reads peak at five ticks in
the manual context matrix and four in depth, below counter wrap. No lost
hardware ticks are observed. These measurements cover the recorded scenarios,
not every possible future asset or command schedule.

CPU/DMA stress peaks at three pending ticks and a hardware read of three on
both hosts. It checks the real DMA scratch-memory guards and records zero
active-display VRAM writes. The 64-step all-slot drain costs at most 1,090
half-cycles per step. Maximum host load durations, in SNES master cycles:

| Preset | LLVM host | vbcc host |
| --- | ---: | ---: |
| Off | 0 | 0 |
| CPU 64 | 49,524 | 19,066 |
| CPU 256 + 8 KiB DMA | 270,646 | 143,496 |
| CPU 768 + 32 KiB DMA | 878,570 | 495,832 |

[HOST_LOAD.md](HOST_LOAD.md) explains the compiler-specific frame counters and
service schedule. [SAMPLE_QUALITY.md](SAMPLE_QUALITY.md) records sample error,
resampling and loop-seam measurements. The test evidence is emulator execution;
no listening verdict or real-console result is claimed.
