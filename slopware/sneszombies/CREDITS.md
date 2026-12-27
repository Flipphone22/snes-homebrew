# Credits and source notes

The combined cartridge's short asset/source list is in
[release/CREDITS.txt](release/CREDITS.txt). Full attribution and license notes
are in [release/ATTRIBUTION-DETAILS.txt](release/ATTRIBUTION-DETAILS.txt), with copied notices in
[release/licenses](release/licenses). [release/ITCHIO.txt](release/ITCHIO.txt)
contains the page draft. [release/ATTRIBUTION-REVIEW.txt](release/ATTRIBUTION-REVIEW.txt)
records the 2026-10-29 review, tool/source-only credits and unresolved license
labeling. This repository has not declared a blanket license for its new
Zombies code, art or audio; the preserved MIT notice covers the named foundation.

SNES Zombies is an independently implemented SNES homebrew game with original pixel artwork, icons and synthesized audio. It began as a Boxhead-inspired demake and now has its own branding, gore, HUD and wave pacing.

Boxhead and the original Boxhead games were created by Sean Cooper. This project is unaffiliated with the original creator or publishers.
The gameplay reference was [the original creator's Boxhead: 2Play Rooms
submission on Newgrounds](https://www.newgrounds.com/portal/view/378950).
The original game's code, graphics and audio are not included. Factual weapon,
upgrade and option rules were checked against the publisher-hosted Flash build;
see [PARITY.md](PARITY.md) and assets/upgrade_rules.json for provenance.

The native-mode startup, interrupt handler, linker arrangement, DMA/controller
setup and SPC IPL upload approach were adapted from the working local reference
`../snesdiggame/snes-homebrew/snes-MicroDigDeep`, itself based on SNES Celeste.
The original MIT notice is preserved in
[licenses/snes-foundation-MIT.txt](licenses/snes-foundation-MIT.txt).
`platform/spc-link.ld` also derives from the reference's audio engine linker.

The Zombies game rules, room layouts, procedural pixel artwork, font glyph definitions,
and synthesized sound data were newly written for this demake. The collection also
includes SNES Diggy Game, copied from the local reference with startup, relocation
and boot-time compression changes. Its notices and asset attribution are preserved
in [vendor/diggame/LICENSE](vendor/diggame/LICENSE),
[vendor/diggame/CREDITS.md](vendor/diggame/CREDITS.md) and
[vendor/diggame/licenses](vendor/diggame/licenses). Those third-party assets are not
claimed as newly authored Zombies assets.
Pillow and llvm-mos are build tools, not embedded runtime dependencies.
