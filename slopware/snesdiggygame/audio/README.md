# DEEP CORE standalone audio

Reusable llvm-mos SPC700 engine, XM/BRR converter, nonblocking SNES host transport,
and interactive test ROM. The four complete resident tracks play in depth order:
My Street, oGnomo 7basement, devhell1, devhell2. Six hardware music voices and two
SFX voices support independent song contexts, gradual silent handoffs, reversals,
held depth, skipped zones, priority effects and machine loops.

The authored depth schedules separate the songs' tonal parts with sparse
percussion bridges. Each context keeps its original tempo. All captures are
**unlistened**; automated checks do not establish musical acceptance. Offline Gaussian pre-emphasis is enabled by default; see
[PREEMPHASIS.md](PREEMPHASIS.md) for configuration and
[FIDELITY.md](FIDELITY.md) for current measured improvements and validation.
[VALIDATION.md](VALIDATION.md) retains the earlier full held-matrix measurements. The game now uses this engine; see [GAMEPLAY.md](GAMEPLAY.md) for its integration.

## Build and test

Run from any PowerShell directory:

```powershell
C:\Python310\python.exe audio\build.py --host vbcc
C:\Python310\python.exe audio\test.py --no-build --extended --held-jobs 6
C:\Python310\python.exe audio\test.py --no-build --host vbcc --extended --held-jobs 6
```

The build command produces **both** host ROMs with the same SPC payload. Omit
`--host vbcc` to build only the LLVM host. `test.py` builds by default; use
`--no-build` for existing artifacts. `--diagnostic-only` runs the short protocol
check. Without `--extended`, the suite covers protocol, conversion, full-song
reference comparisons and captures, all adjacent context/depth pairs, controls,
status, SFX, CPU/DMA load, and sample/artifact audits. `--extended` additionally
holds six mixes in every pair/direction across natural loops with concurrent
SFX: 220 SPC seconds per My Street mix, 60 seconds otherwise. Allow substantial
wall time. `--held-jobs 6` runs the independent held cases concurrently; omit
it for serial execution. Every test has a timeout and returns nonzero on failure.

Outputs are under `audio/build/`:

- `audio-lab.sfc`, `audio-lab-vbcc.sfc`: interactive 128 KiB ROMs.
- `engine.spc`: host-controlled engine; the four named song snapshots autoplay.
- `latest-suite-<host>.txt`: successful report path, bound to exact ROM/SPC hashes.
- Unique run directories: results, traces, screenshots, WAVs and capture provenance.
- `build-report.json`, `vbcc-report.json`: compiler commands, versions and hashes.
- `artifact-audit.json`, `sample-audit/report.json`: RAM bindings and sample checks.

Create the hash-verified listening page after a successful regression:

```powershell
C:\Python310\python.exe audio\tools\audition_index.py
```

Open `audio/build/auditions/index.html` for original previews, actual SPC full
songs and solos, command-replayed transitions, effects and offline sample
comparisons. Source previews and sample-only WAVs are labelled separately.
The [fidelity comparison page](build/fidelity/auditions/index.html) places the
lossless XM reference, previous ROM and current ROM side by side with aligned,
matched levels. [FIDELITY.md](FIDELITY.md) explains the measurements and limits.

## Interactive controls

Open either ROM in Mesen. A plays; a Select tap cycles songs; X stops music;
Y stops all audio. Left/right select SFX and B triggers it. L toggles drill;
Select+L toggles jet; Select+B cycles priority; Select+X cycles scenes.
Up/down select a music slot, R toggles mute, Select+A toggles solo.

Hold Select+up/down to adjust depth; Select+left/right jumps to row 0/600.
Release to hold a mix. Select+R opens live owner/gain, depth, residency and timer
status. Select+Start cycles CPU/DMA load. Plain Start runs the short on-screen
self-test; the external suite provides the extended checks.

## Tested toolchains

- SPC: `C:\llvm-mos\bin\mos-sim-spc700-clang.bat`, custom fork revision
  `9c4319fbe79fc6ed778076e4d119c1018ac58f48` (Clang 23.0.0git), local SPC SDK.
- LLVM host: `C:\llvm-mos\bin\mos-common-clang.bat`.
- vbcc host: `C:\vbcc65816\vbcc65816\vbcc65816_win\vbcc\bin\vc.exe`,
  `snes-mini` configuration.
- Emulator: `~\Downloads\Mesen_2.1.0_Windows\Mesen.exe`.
- Snapshot renderer: `~\snesdiggame\snes-homebrew\snes-Celeste\spc700\spc2wav.exe`;
  the subprocess adds `C:\cygwin64\bin` for DLLs.
- Test-only reference/capture compilers: `C:\msys64\mingw64\bin\gcc.exe` and
  `g++.exe`. Pinned reference and replay sources retain their provenance/licenses.

Overrides: `--sdk` / `LLVM_MOS_PATH`, `--mesen` / `MESEN_PATH`, `--renderer` /
`SPC_RENDERER_PATH`, `VBCC`, and `AUDIO_REFERENCE_GCC`. Use the custom SPC compiler;
stock llvm-mos is not a substitute. The shared compiler and Celeste are unchanged.

## Reuse and evidence

[API.md](API.md) documents boot, the 16-command queue, ACK/recovery semantics,
status queries and later game event mappings. The game calls `audio_boot()`, services `audio_service(frame)` regularly,
and enqueues depth/scene/SFX changes.
Music scheduling and fades run autonomously on the SPC. All four sample banks
fit together, so this asset set needs no runtime bank streaming.

[DEPTH.md](DEPTH.md) explains editable overlap schedules and transition tests;
[SFX.md](SFX.md), [STATUS.md](STATUS.md) and [HOST_LOAD.md](HOST_LOAD.md) document
those subsystems. [SAMPLE_QUALITY.md](SAMPLE_QUALITY.md) records BRR measurements
and audition caveats. [engine/README.md](engine/README.md) records the compiler
workarounds and assembly ABI. [FIDELITY.md](FIDELITY.md) summarizes current
measurements and links the reports; historical measurements in subsystem documents identify
their earlier revision.

The current gameplay payload is 62,181 bytes, with runtime data ending at
`$F415` and 491 bytes before the protected software stack. It includes the
576-byte synthesized SFX sample bank. Echo is disabled. See
`build/engine-build-report.json` for current engine inputs and payload bounds,
and the game-level build reports for ROM hashes. Older standalone lab and
fidelity reports identify their own tested revisions. Emulator coverage does
not establish real-console timing or human listening approval.
