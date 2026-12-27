# SNES Diggy Game — sources and attribution

Rechecked 2026-09-29. See [LICENSE_AUDIT.md](LICENSE_AUDIT.md) for the complete
inventory, distribution obligations and unresolved permissions. Full notices
are collected in [licenses/](licenses/README.md). Credits do not supply missing
permission or relicense third-party work.

## What to include with a release

For a ROM release, keep the credits and accompanying `licenses/` directory.
Both player and test archives include this file and a plain-text `CREDITS.txt`,
generated from this same list. The main non-CC0 notices are the
**snes-homebrew MIT notice** and **FastTracker II clone BSD 3-Clause notice**;
FT2-derived material is present in the runtime as well as reference tests.
Keep the **BRRtools/Tepples acknowledgement** for the compensation filter and
the retained **llvm-mos SDK notice**. Full license terms take precedence over
this short distribution guide.

The art/music credits below name the creators, sources and adaptations. CC0
credits are courtesy. oGnomo's conflicting CC0 prose/CC BY badge is documented,
with attribution and a modification notice retained. Source archives also need
the research-only credits at the end of this file. Host-tool binary distribution
has additional requirements described in [LICENSE_AUDIT.md](LICENSE_AUDIT.md).

## Current visual assets (CC0)

The terrain, ores, machinery, shop, travel station, equipment, dropped pack, and core
now use adapted art from these **CC0 1.0** sources:

Attribution is voluntary under [CC0](https://creativecommons.org/publicdomain/zero/1.0/);
we retain these credits to acknowledge the creators.

- **RottingPixels**, [Cave Platformer Tileset](https://opengameart.org/content/2d-cave-platformer-tileset-16x16):
  native 16x16 cave rock, brick and ledge tiles, with material recoloring,
  rotations and shifted/mirrored variants for the four underground regions,
  including matching rock backings beneath the mineral sprites and the
  continuous basalt plinth in the core chamber.
- **Kenney**, [Pixel Platformer Industrial Expansion](https://kenney.nl/assets/pixel-platformer-industrial-expansion):
  industrial panels, conveyor/tread parts, cab/window, beacons, lift, barriers,
  station and shop components, adapted from 18x18 to 16x16.
- **thekingphoenix**, [Minery Icons](https://opengameart.org/content/minery-icons):
  torch, ladder and pack, resized from the supplied sprite sheet.
- **acdrnx**, [Mining Pixel Game Asset](https://opengameart.org/content/mining-pixel-game-asset):
  mineral silhouettes, boulder, and drill nose, cropped/scaled and selectively
  recolored; boulders share their surrounding biome rock palette. The luminous
  core and its recovery sprite use the recolored blue-diamond silhouette. The player is a new assembly of these drill parts with Kenney's
  industrial cab and conveyor parts, with movement/mining pose variants.

The earlier 64x48 title rig remains in the preserved art sheet, assembled from
the same Kenney and acdrnx components. The current SNES Diggy Game title screen
uses only the code-native HUD alphabet.

In the source workspace, unmodified PNGs, Kenney's included license and saved
license-bearing pages are under `assets/cc0/`. The release archives include the
source URLs and SHA-256 hashes in `assets/cc0/manifest.json`. The adaptation
pipeline is `python/cc0_art.py`; packed-color previews are under `assets/snes/`.
No AI-generated artwork or paid/restricted replacement pack is used.
The code-native HUD font, targeting and blocked-target brackets, fracture
overlays, debris and recovery sparks are project-authored and remain under
the repository's license. The prototype cartridge, extracted art/audio and comparison material have been
removed from the project. See [INDEPENDENCE.md](INDEPENDENCE.md).

## Current soundtrack

The resident gameplay arrangements use **My Street** by congusbongus,
**Magic Box: Alchemy Lab / 7basement** by oGnomo, and **Deep underground B**
(`devhell1`) / **Deep underground A** (`devhell2`) by sauer2. Sources:
[My Street](https://opengameart.org/content/my-street),
[Magic Box](https://ognomo.bandcamp.com/album/magic-box), and
[2 creepy background songs](https://opengameart.org/content/2-creepy-background-songs).
Their recorded license is CC0-1.0. oGnomo's album text grants CC0, while its
license badge links to [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
The [author's soundtrack page](https://ognomo.itch.io/magic-box-cute-royalty-free-music)
also permits use without attribution. Both records are retained; see the audit
for this mixed labeling. We retain the author, source and modification credits
regardless. [music-selection.json](research/audio/music-selection.json) records
the source pages, module hashes and paths to native MP3 previews. Original
modules, saved pages and previews remain in the source workspace; the player
archives contain the manifest and the converted music inside the ROM.
The selected music is rearranged for six SNES voices with resampling,
pre-emphasis and BRR encoding. The current effects are project-authored synthesized impacts, chimes and
machine textures built by `audio/tools/sfx_data.py`; no downloaded SFX recordings
are used. They share the credited Gaussian-compensation and BRR build pipeline.

## Code and runtime foundation

- **SNES Celeste and snes-homebrew** — Phillip May and repository contributors.
  [Repository](https://github.com/Phillip-May/snes-homebrew), source revision
  `bcaeb12e4aab9336a5b1df9afa8542f875d4fc9b`.
  [MIT license](licenses/snes-homebrew-MIT.txt), also retained at the repository
  root, with the exact notice `Copyright (c) 2021 Phillip`. The native startup/NMI integration, SPC700 DSP access and voice-state
  foundation descend from `snes-Celeste`, with substantial port and engine
  changes. This credit does not attribute the selected third-party songs or
  the new deep-core expedition to that project.
- **llvm-mos** — [compiler](https://github.com/llvm-mos/llvm-mos) and
  [SDK](https://github.com/llvm-mos/llvm-mos-sdk).
  LLVM/llvm-mos contributors, including Phillip May's
  [SPC700 compiler work](https://github.com/Phillip-May/llvm-mos-spc700).
  [SDK license with LLVM exceptions](licenses/llvm-mos-sdk-LICENSE.txt).
- **Mesen 2** — [SourMesen/Mesen2](https://github.com/SourMesen/Mesen2), used for
  automated ROM execution, hardware checks and screenshots.

The campaign, mineral tables, economy, travel stops and core recovery ending are
newly authored for SNES Diggy Game. The earlier prototype's reference material
is no longer shipped; historical context and retained dependencies are documented
in [INDEPENDENCE.md](INDEPENDENCE.md).

## Audio conversion and reference testing

- **Tepples** — Gaussian-compensation filter coefficients used by
  `audio/tools/samples.py`, as published in
  [BRRtools](https://github.com/Optiroc/BRRtools/blob/master/src/brr_encoder.c).
  **Bregalad** created BRRtools; its credits also acknowledge **Kode54**,
  **nyanpasu64** and **Optiroc**. This project normalizes the coefficients and
  adds loop-aware processing and explicit headroom. BRRtools has informal
  redistribution/improvement terms, not a CC0 grant; see the audit.
- **Olav Sørensen / 8bitbubsy** —
  [FastTracker II clone](https://github.com/8bitbubsy/ft2-clone), extracted replayer
  functions and tables used in reference tests, plus FT2-compatible tracker
  automation and a matching 32-entry manual-vibrato table in the runtime build.
  **Keep the [BSD 3-Clause notice](licenses/ft2-clone-BSD-3-Clause.txt) with ROM
  distributions too.** The extracted reference C file is test-only; the matching
  generated runtime table is not. The SPC mixer also documents its FT2-derived
  rounding behavior. Evidence is in `licenses/credits-audit.json`.
- **Shay Green / blargg and Game_Music_Emu contributors** —
  [Game_Music_Emu](https://github.com/libgme/game-music-emu), SPC700/DSP emulation
  used by desktop audio rendering and fidelity tests.
  [LGPL 2.1 notice](licenses/game-music-emu-LGPL-2.1.txt); headers permit
  version 2.1 or later. This emulator code is not linked into the gameplay ROM.
- **Volker Barthelmann, Frank Wille and contributors** — vbcc, vasm, vlink and
  vclib, used by the optional standalone audio-lab build; custom tool terms apply.
- **Python, Pillow/PIL, NumPy, FFmpeg, libopenmpt, LAME, GCC and MinGW-w64
  contributors** — supporting build, analysis, audio-preview and test tools.

Tool credits do not replace license/source delivery requirements when distributing
those tools. See the audit before bundling desktop executables or build caches.

## Additional retained research assets

These are not selected for the current game, but remain in the source workspace.

| Creator | Work | License |
| --- | --- | --- |
| sauer2 | [Dark 8bit song](https://opengameart.org/content/dark-8bit-song) | CC0 1.0 |
| congusbongus | [Raspberry Jam](https://opengameart.org/content/raspberry-jam) | CC0 1.0 |
| congusbongus | [Subterrain](https://opengameart.org/content/subterrain) | CC0 1.0 |
| congusbongus | [Which Brand Of Mustard Shall I Buy](https://opengameart.org/content/which-brand-of-mustard-shall-i-buy) | CC0 1.0 |
| messersm | [Space Sound Effects](https://opengameart.org/node/27601) | CC0 1.0 |
| Kenney | [Impact Sounds](https://kenney.nl/assets/impact-sounds), [Interface Sounds](https://kenney.nl/assets/interface-sounds), [Sci-fi Sounds](https://kenney.nl/assets/sci-fi-sounds) | CC0 1.0 |
| congusbongus | [Escalate](https://opengameart.org/content/escalate) | [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/); alternatively OGA BY 3.0 |
| congusbongus | [Sippy Pop](https://opengameart.org/content/sippy-pop) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); alternatively OGA BY 4.0 |

**Escalate** and **Sippy Pop** are retained as original downloaded research
archives, with no musical edits. Their attribution is required if those files
are redistributed under the CC BY options above. Retain these titles, author,
source and license links; identify any future changes. Other unused tracks in
retained **Magic Box** material are also credited to **oGnomo** under the grant
above. All packages live under `research/audio/sources/`. Downloaded Kenney and
messersm effects are not the current gameplay sound effects.
