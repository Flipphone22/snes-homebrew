# CC0 visual sources

All imported art in this directory is offered as **CC0 1.0 Universal** by its
source page. `manifest.json` records authors, exact URLs, download date, the
files included here, and their SHA-256 hashes. `source-page-0.html` through
`source-page-3.html` preserve the corresponding license-bearing pages, in
manifest order. Kenney's original `License.txt` is also retained.

| Source | Use |
| --- | --- |
| RottingPixels — Cave Platformer Tileset | 16x16 cave terrain and ledges |
| Kenney — Pixel Platformer Industrial Expansion | Crawler cab/treads, structures, barriers and machinery |
| thekingphoenix — Minery Icons | Torch, ladder, backpack |
| acdrnx — Mining Pixel Game Asset | Mineral shapes, boulder and crawler drill |

The PNG files here are unchanged source files. `python/cc0_art.py` crops,
resizes, assembles and recolors those pixels into 16x16 game cells, then
quantizes them into SNES palettes without dithering. The machine is assembled
from source components; no source pack is represented as containing that exact
finished player sprite. The reticle and HUD font are prior repository-native
code assets, separate from these CC0 imports.

The conversion uses BG palettes 0, 2, 3, 4, 6 and 7, leaving palette 1 for the
HUD and palette 5 for subtractive lighting. OBJ palette 0 has its own 15 opaque
colors. Background indices encode the palette bits as well as the tile index.
BG tile bytes stay below VRAM byte $4000, where the lighting atlas begins.

See [project credits](../../CREDITS.md) for clickable author/source links.
The [CC0 deed](https://creativecommons.org/publicdomain/zero/1.0/) links to
the full public-domain dedication and fallback license.
