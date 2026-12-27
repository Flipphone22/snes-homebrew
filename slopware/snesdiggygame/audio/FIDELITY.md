# XM-to-SPC fidelity measurements

The current build adds three measured improvements over the first pre-emphasis
ROM: predictive BRR encoding, shared sample attenuation, and FT2 square-root
panning. Music gain defaults to 64 so logical channel levels map directly to DSP
volume steps. Six music voices, two SFX voices, four resident banks and the
existing tracker/context/depth systems remain in use.

## Changes and evidence

The BRR encoder searches filters 0–3 and ranges 0–12 using the S-DSP's integer
feedback arithmetic. Sample and loop entry use filter zero, making every loop
repeat independent of preceding decoder history. An instrumented copy of the
pinned GME DSP independently confirms 112,608 reconstructed samples across
85 cases: all four filters, all sixteen decoder ranges, random signed/saturated
vectors, and every nonempty current music sample, including repeated loops.
The vendor decoder is untouched apart from a callback after reconstruction.
See `build/fidelity/brr-dsp-test/report.json` for source/binary/vector hashes.
Against filter-zero encoding of the same prepared PCM, the final encoder
improves every nonempty sample's SNR or ties it; gains reach 14.46 dB. Many tonal
samples gain 4–14 dB while noise samples change little. The benchmark's banks
match the shipped banks byte for byte (`build/fidelity/final-brr-benchmark`).

All samples now use the same 0.4 preamp after the Gaussian-compensation FIR.
The first implementation independently attenuated loud samples, changing the
original instrument balance. The shared gain fixes that. Full-song experiments
with FIR strengths 0, 0.5 and 1 favor full compensation overall; strength 1
reduces log-spectral error on all four songs. These experiments retain one
common gain and execute actual SPC snapshots; they do not synthesize a tracker
approximation in Python. Reports are under `build/fidelity/shared-*-comparison`.

The original FT2 mixer uses square-root panning, as shown in
[ft2_audio.c](https://github.com/8bitbubsy/ft2-clone/blob/master/src/ft2_audio.c).
The reference WAV ratios confirm it: My Street's first bass note has an L/R
ratio of 1.170, consistent with sqrt(148/108), rather than the previous linear
147/108. The SPC now uses a 256-byte lookup, keeping the frequent centered fast
path. My Street's full-track stereo-balance error falls from 2.72 to 0.80 dB.

Default music gain 64 preserves the integer logical levels without a second
rounding stage. Raising it to 127 was also captured, but can saturate individual
panned voice volumes and leaves less mixing headroom. The build uses 64;
the existing gain command remains available. No runtime FIR or BRR encoder runs
on the SPC. Samples still occupy 27,198 bytes; the panning table increases linked
allocation by 256 bytes. The protected software-stack gap is now 2,055 bytes.

## Full original versus real SPC output

The baseline is the first pre-emphasis ROM, retained under
`build/checkpoints/preemphasis/` and in the fixed `*-preemphasis.sfc` files.
The current captures come from the actual linked SPC snapshots used by the ROM.
Both comparisons use the same original XM files, verified by their preserved
source hashes. Lower error is closer; these numbers are not listening scores.

| Track | Spectral error before | Current | Reduction | Log-spectral error before/current |
| --- | ---: | ---: | ---: | ---: |
| My Street | 0.3054 | 0.2505 | 18.0% | 4.44 / 3.36 dB |
| 7basement | 0.2100 | 0.2015 | 4.1% | 3.62 / 3.51 dB |
| devhell1 | 0.2038 | 0.1629 | 20.1% | 2.75 / 2.08 dB |
| devhell2 | 0.3103 | 0.2929 | 5.6% | 4.06 / 2.66 dB |

The excess-energy diagnostic also improves: energy appearing in bands where
the reference is quiet falls from -38.15/-46.33/-44.19/-37.09 dB to
-38.43/-49.29/-48.77/-49.11 dB relative to reference energy, respectively.
This guards against treating quantization noise as desirable treble energy.

Full reports, source/capture hashes, solo results and raw levels:

- `build/fidelity/baseline-comparison-v2/comparison.json`
- `build/fidelity/final-comparison/comparison.json`
- `build/fidelity/auditions/index.html`: original/before/current, level-matched.

The original XM reference is rendered through FFmpeg/libopenmpt at 192 kHz,
then resampled to stereo 32 kHz. Rendering directly at 32 kHz accumulated about
0.2 seconds of tick-rounding drift in My Street and falsely inflated error;
the early `source/` and non-192k baseline experiments are superseded. The 192k
reference eliminates that drift at BPM 120 and bounds other tracks' accumulated
reference tick rounding below an 8-ms analysis frame per loop.

Analysis uses a 2,048-frame Hann window, 256-frame hop, and logarithmic frequency
bands with left/right retained. It fits one global time offset and one global
gain per full track, with no time warping or per-instrument normalization.
The fit deliberately measures timbre/balance separately from the ROM's lower
output level; raw peaks, RMS and gain are retained in the reports. Alignment
resolution is 8 ms. Quiet-band and stereo diagnostics supplement the active-band
error; none of them establishes perceptual acceptance.

## Remaining differences and tested tradeoffs

My Street has eight simultaneous logical parts but six music voices. Its two
paired slots alternate original parts; they cannot reproduce two simultaneous
oscillators exactly. `tools/fidelity_arpeggio.py` measures alternatives using
equal-size, one-byte-patched experimental snapshots: one/two/four/eight tracker
ticks per member, and preference for one member. Originals and shipping ROMs
remain untouched by this experiment. Results are in
`build/fidelity/arpeggio-sweep/report.json`.

The existing one-tick cadence wins on both spectral metrics for the full song
and each paired solo. Full-song spectral error is 0.2505 at one tick, 0.2740 at
two, 0.2934 at four and 0.3041 at eight. Preferring one member gives 0.3113 or
0.3138. The build therefore keeps the one-tick alternation. This measures the
tradeoff; it does not make the six-voice arrangement equivalent to eight voices.

7basement still merges alternating source parts and shortens four explicitly
audited tails. Its sitar retains the complete attack/loop at one quarter of the
original sample rate. Restoring the complete full-rate sitar would require
26,460 additional BRR bytes, exceeding the resident memory budget. Other sample
rates and loop periods are preserved exactly through block alignment.

BRR quantization, pitch-register quantization, Gaussian interpolation at varying
pitch, and differences between desktop volume ramps and DSP note starts remain.
Matching tracker periods/envelopes/commands does not imply sample-phase identity
between mixed oscillators. No echo or arbitrary EQ has been added to conceal
these differences. All generated recordings are unlistened; the comparison page
is intended for listening review.

## Reproduction

Run from the project root with `C:\Python310\python.exe`:

```text
audio/build.py --host vbcc
audio/test.py --no-build --extended --held-jobs 3
audio/test.py --no-build --host vbcc --extended --held-jobs 3
audio/tools/fidelity_compare.py --name final-comparison --solos
audio/tools/fidelity_auditions.py
audio/tools/audition_index.py
audio/tools/fidelity_delivery.py
```

The comparison tools additionally require NumPy (measured here with 2.2.1) and
the installed FFmpeg/libopenmpt executable recorded in each reference manifest.
Neither is required by the ROM build. The BRR probe requires the pinned renderer
sources already prepared by `tools/build_renderer.py` and the existing MinGW C++
compiler. The main suite now runs the independent BRR probe as well as the
conversion, tracker, hardware, context, depth, control, SFX and load checks.

Both complete host suites passed, including all 72 held mixes and independent
loop audits. Each host compared 100,082 logical and 81,802 hardware voice updates
with zero errors. All 13 conversion tests and the independent 85-case BRR probe
passed. Peak pending debt is 15 on both hosts against the supported limit of 16;
the 2,055-byte protected-stack gap, stack guards and hardware timer checks pass.

Reports:

- `build/regressions/llvm-mos-c38c11ccba63460f9b5c4780b9a3f4d8.json`
- `build/regressions/vbcc-f9bfbc9e18804c27a8617dedd07a051a.json`

`build/fidelity-delivery.json` binds the exact ROMs, reports and measurements to
their hashes. Fixed delivery copies are `build/audio-lab-fidelity.sfc` and
`build/audio-lab-vbcc-fidelity.sfc`, identical to the normal build outputs.
The shared SPC SHA-256 is
`f2ab008441ae49f3e51a0dfeaca06e7aa90bd75ff2f635d0df686ccf48c3efb7`.

The extended test's loop-counter observation was corrected during validation:
working registers can briefly belong to the preceding context while the SPC
copies a new context. Early cases can therefore contain inflated unsigned
differences in `holds.csv`; those values are not used as the final loop proof.
New cases read saved context counters. Every case also receives an independent
actual-SPC replay audit of its exact recorded host commands, sampling only saved
context counters and checking both loops strictly inside each hold (100 ms
excluded at either boundary). See each run's `loop-audit/report.json`. The
regression collector requires this audit before accepting the extended suite.
