# Gaussian compensation in the build

The normal `audio/build.py --host vbcc` build enables offline pre-emphasis and
produces both host ROMs. No runtime FIR filtering is added. See
[FIDELITY.md](FIDELITY.md) for the subsequent BRR, balance and panning improvements.

`audio/sample-policy.json` controls the conversion:

- `default.pre_emphasis`: 0 disables the FIR; 1 applies full compensation (current).
- `default.preamp`: a shared linear sample gain, currently 0.4 (-7.96 dB).
- Per-sample entries under `tracks` override settings and inherit other defaults.
- The 7basement sitar keeps its four-to-one resampling and -24-semitone correction.

Rebuild after changing policy. Processing order is original XM PCM, optional
anti-aliasing/resampling, pre-emphasis and shared preamp, exact loop/block
preparation, then predictive BRR encoding. Original XM files remain unchanged.
The symmetric 15-tap FIR uses Tepples' coefficients published in
[BRRtools](https://github.com/Optiroc/BRRtools/blob/master/src/brr_encoder.c),
normalized to unity DC before the explicit preamp. It approximates Gaussian
compensation; it cannot invert the filter at every pitch/interpolation phase.

Loop samples use periodic history across both sides of the seam. One-shot
boundaries extend their edge sample. Length, loop positions and tuning are
preserved. Strength zero bypasses the FIR; an explicit preamp still applies.
For an exact PCM bypass set strength to 0 and omit `preamp`.

A common gain preserves relative instrument levels. The build rejects a policy
whose filtered peak exceeds 28,672 after preamp; it never silently attenuates
one instrument further or hard-clips FIR peaks. The encoder searches all four
BRR predictors. It forces filter zero at sample and loop entry, so repeated
loops have identical decoded history. Compression size is unchanged.

Per-sample strength, peaks, gain, quantization and loop measurements are in
`build/converted/<track>/report.json` and `build/sample-audit/report.json`.
The audit writes separate source, resampled, prepared and decoded-BRR WAVs.
Actual SPC recordings additionally include the DSP's Gaussian interpolation.
All recordings are unlistened.

Normal outputs are `build/audio-lab.sfc` and `build/audio-lab-vbcc.sfc`.
The first pre-emphasis implementation used automatic per-sample attenuation
and filter-zero BRR. Its fixed `audio-lab-preemphasis.sfc` and
`audio-lab-vbcc-preemphasis.sfc` copies and `build/preemphasis-delivery.json`
remain as historical comparisons; they are not the latest fidelity build.
The earlier uncompensated ROMs retain their `no-preemphasis` filenames.
