# Sample measurements and auditions

Run `C:\Python310\python.exe audio/tools/sample_audit.py` from the project
directory. It verifies the confirmed XM hashes, recreates each current BRR bank
byte for byte, checks loop/end flags and alignment, and writes
`build/sample-audit/report.json`. No source or compiled sample is changed.

After a complete regression, run
`C:\Python310\python.exe audio/tools/audition_index.py` and open
`build/auditions/index.html`. The local page verifies current capture hashes and
places original previews, actual SPC full songs/solos, transitions, SFX/load
captures and sample comparisons together. It records no listening verdict.

The current encoder searches BRR predictors 0 through 3, with filter-zero sample/loop entry. The current policy enables
[Gaussian pre-emphasis](PREEMPHASIS.md) before encoding. For this build:

| Track | Lowest quantization SNR | Largest sample error |
| --- | ---: | ---: |
| My Street | 20.75 dB | 5,073 |
| 7basement | 20.24 dB | 1,088 |
| devhell1 | 20.41 dB | 3,130 |
| devhell2 | 20.41 dB | 4,429 |

A lower minimum score alone does not mean the full track is worse: the shared
preamp changes the quantizer scale and restores relative instrument balance.
See [FIDELITY.md](FIDELITY.md) for full-track comparisons.

Errors use signed 16-bit PCM units. SNR compares decoded BRR with the prepared
PCM after pre-emphasis/headroom adjustment at the same sample rate; it does not include the S-DSP Gaussian filter,
envelopes, mix, or the separate sitar downsampling loss. Exact samples have a
`lossless` flag and null SNR rather than an artificial finite score.

Only 7basement instrument 5 sample 0 is downsampled: four to one with a periodic
Blackman-windowed sinc low-pass and -24-semitone tuning compensation. Its BRR
quantization SNR is 24.96 dB. Its decoded loop-seam jump differs from the prepared
PCM jump by 17 units. Other loops retain their original rate; repeating a cycle
to reach a BRR block boundary preserves the infinite PCM stream without tuning
drift. The report records both source and decoded seam jumps because an original
sample can itself have a discontinuity.

Each nonempty sample has four WAVs under `build/sample-audit/<track>/`: original
PCM, resampled PCM, pre-emphasized/prepared PCM, and decoded BRR, played at a common nominal tracker note with
repeated loops. These are **offline sample comparisons**, not SPC recordings.
The separate native-run full-song and solo WAVs execute the actual SPC/S-DSP.
Two unused empty samples in 7basement retain empty WAVs and zero-byte BRR entries.

These measurements identify quantization and seam changes; they do not establish
that the adaptation sounds acceptable. All recordings remain unlistened. In
particular, audition the sitar attack/sustain, the remaining BRR noise floor,
My Street's alternating merged parts, and 7basement's monophonic handoffs before
accepting the final sound.
