# Reproducing command-driven SPC audio

`context_test.py` records real SNES CPU writes to `$2140-$2143` in Mesen,
starting at the SPC engine's ready marker. It stores the matching host-controlled
`capture.spc`, `host-ports.csv` and timing metadata in its unique run directory.
After the Mesen checks and tracker-reference comparison pass, it creates
`transition.wav` by replaying those writes through the SPC emulator's port API.

The replay executes the compiled SPC700 code and S-DSP sample playback. It does
not render source XM files or synthesize tracker notes in Python. The same
snapshot contains all four resident banks and both logical contexts.

```powershell
C:\Python310\python.exe audio/tools/build_renderer.py
C:\Python310\python.exe audio/tools/render_context.py audio/build/context-runs/<run-id>
```

The normal `audio/context_test.py --all-pairs` command performs capture
automatically. It expects an existing engine/host build. The complete
`audio/test.py` workflow builds and tests the engine, individual songs and the
adjacent context pairs.

## Renderer provenance

The test-only renderer uses the SPC portion of
[Game_Music_Emu 0.6.3](https://github.com/libgme/game-music-emu/tree/e76bdc0cb916e79aa540290e6edd0c445879d3ba),
pinned to commit `e76bdc0cb916e79aa540290e6edd0c445879d3ba`. Its original LGPL
2.1-or-later source headers and license are retained in the downloaded cache.
`renderer-vendor.json` lists the exact source files and SHA-256 hashes. A
changed cached file or unexpected download fails the build.

The renderer is built independently with MinGW g++, defaulting to
`C:/msys64/mingw64/bin/g++.exe`; set `SPC_RENDER_CXX` to override it. The compiler
directory is added only to that subprocess's PATH. No compiler or emulator
installation is modified. Sources and executable live under `audio/build/renderer/`.
Its build report records compiler version/hash, command, source hashes, vendor
revision and executable hash.

`SPC_MORE_ACCURACY=1` enables the core's additional CPU/register handling. The
library's fast S-DSP and `SPC_Filter` produce the WAV. Exact handoff timing,
stack safety and CPU-budget assertions are measured separately in Mesen;
this renderer is the reproducible audio capture, not a replacement for those
hardware-facing checks.

## Timing and checks

Mesen timestamps use 2,048,000 half-cycles per second. The renderer starts from
the matching SPC ready marker and rounds writes down to native 32 kHz stereo
sample boundaries, preserving the order of writes sharing a boundary. This
quantization is less than 32 SPC clocks. It validates monotonic traces and
requires an ACK for every published command before the next publication.

`transition-capture.json` contains the exact command, snapshot/trace/WAV hashes,
ACK counts, final status, native sample count, peak/RMS and full renderer
provenance. It rejects silent or clipped output. `listened: false` is explicit:
these numerical checks do not constitute musical listening approval. Current
context scenarios exercise mechanism-level fades and reversals; authored depth
transitions and their musical review remain separate work.
