# License and attribution audit

Rechecked: **2026-09-29**. Consolidated author credits: [CREDITS.md](CREDITS.md),
also distributed as [CREDITS.txt](CREDITS.txt).

## Scope and conclusion

Reviewed game C/assembly and build scripts, the audio engine and conversion
tools, tests and reference code, asset manifests, all 13 audio research packages,
the removal of prototype cartridge material, generated outputs, vendored renderer caches, and
external toolchains referenced by the builds. Runtime inclusion was checked
against build scripts, audio track selection and linker maps. Duplicate generated
outputs inherit their inputs' provenance; they are not independent new assets.

The four replacement graphics packs have CC0 records. Three music packages supply
four gameplay tracks with CC0 grants recorded; oGnomo's source has mixed labeling
described below. **This is not blanket clearance for the game or source tree**:
development/research components have additional terms, and historical provenance
is recorded separately in INDEPENDENCE.md. This audit records available evidence, not independent ownership
verification of every upstream sample or a legal assessment of the adaptation.

File hashes and notice provenance are in
[licenses/audit-inventory.json](licenses/audit-inventory.json).

## Distribution obligations

| What is distributed | Handling / outstanding question |
| --- | --- |
| Gameplay ROM | Retain the snes-homebrew MIT and FT2 BSD 3-Clause notices in accompanying materials. Include credits and applicable license notices. CC0 attribution is courtesy. See the independent-content pass and its limits in INDEPENDENCE.md. |
| Source archive | Keep file headers and full notices, including FT2 BSD. Include CC BY credits if Escalate/Sippy Pop archives are retained. The retired cartridge, extracted material and comparison images are absent from the working project. Parent MIT terms do not override other rights. |
| GME-based desktop renderers/test binaries | Static LGPL linkage requires more than a credit: satisfy applicable source and relinking provisions or another permitted compliance path. Check the actual GCC/MinGW runtime components too. These executables are not needed to play the ROM. |
| Entire `audio/build/` cache | Contains third-party source, instrumented copies and binaries, including an older GME source tree with optional GPL components. Review actual contents; do not label the entire cache as project-owned or LGPL-only. |
| Optional vbcc lab/toolchain | Custom tool-use terms restrict commercial use and have named exceptions that do not cover SNES. Check permission for commercial use. Separate vclib terms apply to linked runtime components. Main gameplay uses llvm-mos. |

No identified license requires a scrolling credits screen inside the ROM.
Accompanying materials can carry notices where the applicable license permits.
A credit screen would not replace complete notices, source obligations or
missing permission. This audit does not prepare a complete LGPL binary-release
source/relinking package.

## Active art, music, effects and font

The author/work/source lists are in [CREDITS.md](CREDITS.md). Art paths and hashes:
[assets/cc0/manifest.json](assets/cc0/manifest.json). Music paths and hashes:
[music-selection.json](research/audio/music-selection.json). Current inclusion is established by
`audio/tools/native_data.py` and the game build.

- **CC0:** attribution is not a condition. Preserve provenance anyway.
  [Official terms](https://creativecommons.org/publicdomain/zero/1.0/).
- **oGnomo:** [Bandcamp album](https://ognomo.bandcamp.com/album/magic-box) prose
  grants CC0, but the badge links to [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
  The [author's itch.io page](https://ognomo.itch.io/magic-box-cute-royalty-free-music)
  permits use without attribution and links to XM modules. Evidence is retained
  as `research/audio/sources/magic-box/license-bandcamp.html` and
  `source-itch.html`. Keep both, module hashes, author/source credits and the
  adaptation notice. The discrepancy is documented rather than silently ignored.
  Album/profile artwork is not used in the game and is outside this music credit.
- **Music changes:** arrangements for six voices, resampling, Gaussian
  pre-emphasis and BRR encoding. The XM modules contain their own instruments;
  no separate external sample bank is downloaded by the converter. Sample
  provenance relies on the publishers' grants; ownership was not independently
  traced sample by sample.
- **Effects/font:** current gameplay effects are project-authored synthesized grains with
  pitch/volume sequences (`audio/tools/sfx_data.py` and `audio/engine/sfx.inc`).
  Downloaded SFX packs are unused. The HUD/title alphabet is code-native.
  The retired `python/compare_art.py` used installed fonts for desktop comparison
  sheets. That script is absent from the current project; no external font file
  is packaged into the game.

## Independent-content pass

The earlier prototype used Micro Dig Deep as a reference. On 2026-09-25 the
cartridge and decoded materials, legacy audio data/binaries, comparison images,
old builds and balance study were moved out of this project. The active build
no longer reads or regenerates them. The ore tables, economy, terrain generation,
landmarks, campaign objective and ending were replaced. See
[INDEPENDENCE.md](INDEPENDENCE.md) for exact scope and backup location.

This is a current-content/dependency audit, not a claim that the historical
prototype never existed, a rewritten Git history, or a clean-room certification.
Licensed third-party art, music and code remain credited. The retired files are
not included by `scripts/package_release.py`; sharing the separate historical
backup would still require considering its original rights and permissions.

## Code and conversion provenance

### snes-homebrew / snes-Celeste

Phillip May and contributors; [MIT notice](licenses/snes-homebrew-MIT.txt).
Preserve its exact copyright (`Copyright (c) 2021 Phillip`), permission and
disclaimer in copies or substantial portions. The SNES port and historical SPC
foundation derive from this project. The parent MIT notice does not override independently sourced asset licenses.

### llvm-mos compiler and SDK

The game and SPC payload use llvm-mos. Linked support includes common C/compiler
runtime and startup initialization. The SDK's complete
[license](licenses/llvm-mos-sdk-LICENSE.txt) is Apache 2.0 with LLVM exceptions
and includes separate terms for some components. The exception waives specified
Apache notice conditions for qualifying object code embedded by compilation;
do not describe compiler use as requiring every LLVM notice in every ROM.
Preserve applicable notices when copying SDK source; component-specific terms
still matter. The complete SDK notice is retained for provenance and distribution.

Inspected source: `~\Documents\llvm-mos-sdk`, base revision
`53f691fc99f2ae0de393711ec13211dd66232fd4` with local SPC changes. Installed
compiler revision: `9c4319fbe79fc6ed778076e4d119c1018ac58f48`.

### Gaussian compensation / BRRtools

`audio/tools/samples.py` uses Tepples' symmetric compensation coefficients
published in [BRRtools](https://github.com/Optiroc/BRRtools/blob/master/src/brr_encoder.c).
Python processing normalizes them, handles loops and applies headroom. This is
coefficient provenance, not a claim that the entire BRRtools encoder is copied
or linked into the game.

BRRtools credits Bregalad, Kode54, nyanpasu64 and Optiroc. Its
[README](https://github.com/Optiroc/BRRtools) gives informal redistribution and
improvement permission while requiring acknowledgement of authorship. No
standard CC0/MIT/GPL grant was found for this fork. Retain the credit and
[permission evidence](licenses/BRRtools-permission.txt); do not classify this
as CC0. Clarify terms if a release requires an unambiguous standard license for
every reused element.

### FT2 runtime table and reference tests — BSD 3-Clause

Copyright (c) 2016–2026 Olav Sørensen. Extracted functions/tables are in
`audio/tests/reference/ft2_automation.c`, produced by `audio/tools/prepare_reference.py`.
Revision and hashes: [provenance.json](audio/tests/reference/provenance.json),
upstream `aeb2fd89187735df45fc12a0ae339acd344b883e`.

Retain copyright, conditions and disclaimer in source distributions and in
materials accompanying binaries. Do not imply endorsement. The full
[BSD notice](licenses/ft2-clone-BSD-3-Clause.txt) also remains at
`audio/tests/reference/LICENSE.ft2`. The extracted C reference file is host-only, but the earlier audit's broader
"test-only" classification was incomplete. `audio/tools/native_data.py` emits
`native_manual_sine`: its 32 values exactly match the retained upstream
`vibratoTab`. `audio/engine/native.inc` uses that table; the identical 32 bytes
also occur in the current SPC payload and both ROMs. The live mixer
also describes its staged rounding as FT2-derived. Therefore this audit includes
the BSD notice in the ROM release materials as well as source/test distributions.
The equality, binary offsets, source hashes and ROM payload binding are
recorded in [credits-audit.json](licenses/credits-audit.json).

### Game_Music_Emu / blargg — LGPL 2.1 or later

Shay Green / blargg and contributors. Pinned revision
`e76bdc0cb916e79aa540290e6edd0c445879d3ba` (0.6.3), with 13 hashes in
[renderer-vendor.json](audio/tools/renderer-vendor.json).
Retain source headers and [LGPL text](licenses/game-music-emu-LGPL-2.1.txt).

`audio/tools/build_renderer.py` statically links the emulator into
`audio/build/renderer/spc-host-render.exe`. BRR/DSP and held-loop tests also
use it. `audio/tests/brr_dsp_test.py` generates an instrumented `Spc_Dsp.cpp`;
mark modifications and dates if distributing it. LGPL sections 4–6 require
more than credits for binary distribution: provide corresponding library
source/modifications and an appropriate relinking path or another permitted
compliance arrangement. A source URL alone does not automatically fulfill this.

An older cache, `audio/build/vendor/game-music-emu-6d4c245/`, also contains
`license.gpl2.txt` for optional GPL components. That does not establish that the
pinned SPC-only renderer links them. The external legacy
`snes-Celeste/spc700/spc2wav.exe` helper is also blargg-based and requires a
separate binary/source packaging check if included.

None of this emulator code is linked into the gameplay ROM. Using it to render
audio does not itself place the rendered soundtrack under LGPL.

## All retained audio research packages

Saved pages, included licenses and download manifests accompany the archives.
Usable attribution lines and license links are in [CREDITS.md](CREDITS.md).

| Directory under `research/audio/sources/` | Author / license | Current use |
| --- | --- | --- |
| `my-street` | congusbongus / CC0 | Selected track |
| `creepy` | sauer2 / CC0 | Two selected tracks |
| `magic-box` | oGnomo / CC0 prose, mixed badge noted above | One selected track; other retained material unused |
| `dark-8bit` | sauer2 / CC0 | Research only |
| `raspberry` | congusbongus / CC0 | Research only |
| `subterrain` | congusbongus / CC0 | Research only |
| `mustard` | congusbongus / CC0 | Research only |
| `space-sfx` | messersm / CC0 | Research only; includes sound recipes |
| `kenney-impact-sounds` | Kenney / CC0 | Research only |
| `kenney-interface-sounds` | Kenney / CC0 | Research only |
| `kenney-sci-fi-sounds` | Kenney / CC0 | Research only |
| `escalate` | congusbongus / CC BY 3.0 **or** OGA BY 3.0 | Research archive; attribution required on redistribution |
| `sippy-pop` | congusbongus / CC BY 4.0 **or** OGA BY 4.0 | Research archive; attribution required on redistribution |

For the last two, these credits use the CC BY alternatives. Keep title, author,
source, license link and supplied notices; identify changes and avoid implying
endorsement or imposing incompatible restrictions. These are alternative
licenses, not two simultaneous requirements. Neither track is CC0 or selected
for the ROM. The retained archives have no musical edits.

## External tools and optional builds

Using a tool does not automatically apply its own license to the output.
Redistributing the tool or linked runtime components is a different case.

| Tool | Evidence / distribution note |
| --- | --- |
| Python | PSF license and component notices; external interpreter. |
| Pillow/PIL | HPND-style PIL/Pillow notices; external image conversion. |
| NumPy | BSD 3-Clause and bundled-component notices; host analysis. |
| FFmpeg | Installed 4.2.3 binary reports `--enable-gpl --enable-version3`, libopenmpt and libmp3lame. This is a GPL-enabled build, not generic LGPL-only FFmpeg. Redistributing it requires the actual build's notices/source obligations. [Official guidance](https://ffmpeg.org/legal.html). |
| libopenmpt / LAME | XM decoding / MP3 encoding through FFmpeg; not ROM code. Preserve component notices if redistributing the tool bundle. |
| GCC / MinGW-w64 | Host test compilation; check actual linked runtime licenses/exceptions before distributing executables. |
| Mesen 2 | Sour and contributors, GPL v3; external emulator. [License](https://github.com/SourMesen/Mesen2/blob/master/LICENSE). |
| shrinko8 | Historical prototype decoder only. Cartridge decoding and the tool dependency have been removed from this project. The external installation is not distributed. |
| vbcc / vasm / vlink | Volker Barthelmann / Frank Wille and contributors. Local manuals section 1.2 contain custom non-commercial terms and named exceptions that do not cover SNES. [Legal extracts](licenses/vbcc-toolchain-legal.txt). |
| vclib | Optional lab links `startup-mini.o` and `libvcs.a`. Manual section 16.2 describes most parts as public domain with component/target exceptions, including Sun math and SoftFloat notices. Check the actual lab link map; these libraries are not part of the main llvm-mos game. |

vbcc tool-use restrictions are distinct from vclib runtime/output terms.
The local manual paths/hashes are recorded in the inventory. External tool
sources were not vendored wholesale by this audit.

## Current recheck

The 2026-09-29 release pass rechecked the active art and music source pages,
BRRtools permission record, and pinned FT2 notice against the retained credits.
The oGnomo CC0 prose/CC BY badge discrepancy remains documented. Runtime/build
source scanning found no additional credited dependency. The retired-content
scan now also includes the SPC engine's `.inc` files. Original license evidence
and notices remain pinned without rewriting their historical records.

Both release archives contain a UTF-8 `CREDITS.txt` generated from `CREDITS.md`,
the full retained notices, and file checksums. Source-only assets and desktop
test tools remain outside the player packages. The credits distinguish original
source files in the workspace from manifests included in the release archives.

The follow-up check covers the current deep-core objective build, including
all current inventoried source files, four art packs, four selected tracks, and all
13 retained audio research packages. No new third-party component was found.
All 202 retained evidence files and current ROM/payload fingerprints verify.
Optional travel stops and immediate core victory do not add an asset or code
licensing dependency. The release ZIP includes the credits and retained notices.

The 2026-09-26 pass rechecked the four art source pages, selected music grants,
CC0/CC BY terms, BRRtools acknowledgement, source/build inclusion, native runtime
tables, and retained reference/vendor notices. All 153 previously pinned
asset/music/reference/vendor hashes match. Research archives, source snapshots
and notice copies were checked separately. Source scanning includes `.inc`
files, which contain much of the live SPC engine. Generated checkpoints and
vendored build caches are inventoried separately from current authored code.

The music manifest now records implemented status instead of pointing to a
retired plan. The ROM binaries were not changed by this attribution pass.
`scripts/audit_credits.py` reproduces the local evidence checks; the release
packager runs it before producing the ZIP. This is an evidence/attribution audit,
not certification of every upstream sample's ownership.

## Maintenance

For new assets or copied code, record creator, source, license version/text,
modifications and hashes before conversion. Preserve grants alongside derived
assets. Recheck the actual release package: this audits the current workspace,
not future changes or every third-party component installed on the machine.
