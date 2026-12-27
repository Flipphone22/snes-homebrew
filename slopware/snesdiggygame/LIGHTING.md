# BG2 color-math lighting

BG1 draws terrain with six full-color CC0 art palettes (0, 2, 3, 4, 6, 7).
BG palette 1 holds the HUD colors. BG2 is enabled only on
the subscreen and contains an opaque grayscale mask. `$2130 = $02` selects the
subscreen as the color-math operand, and `$2131 = $81` subtracts it from BG1.
BG3 and OBJ are excluded, so the HUD, miner, dropped packs and mining cursor
remain full brightness. Math is disabled on the title and victory screens.
This register arrangement follows the [subtraction example by nesdoug](https://nesdoug.com/2020/06/16/color-math/).

The mask uses ten grayscale amounts from 0 to 31 in SNES 5-bit RGB. Its palette
is BG palette 5, separate from terrain, text and sprites. Color index 1 is
opaque black, meaning no subtraction; index 10 subtracts 31 from every channel,
making unlit terrain and ore completely black.
Subtraction clamps each channel at zero. This is not multiplication by a
brightness percentage: darker source colors disappear earlier in the falloff.

## Gradients and movement

The asset generator samples circular falloff at 8-pixel tile corners and
interpolates within each tile before converting the result to 4bpp. Each tile
can therefore contain several brightness levels. Reflection and deduplication
reduce all eight radius settings and four alignment phases to 330 shared tiles.

Player light centers round to a four-pixel grid, so the mask follows movement
within a 16-pixel terrain cell. It is not a continuously moving per-pixel light.
The current radius setting is `lamp level + 2`, or 1 when fuel is empty. Torches
use 4 and underground portals 2. The surface portal emits no light into the
mine below it. Inner and outer radii are `(setting - 1) * 16` and
`(setting + 1) * 16` pixels. The emergency light has no flat inner disc, and its
interpolated center can be dimmer at half-tile alignments.

The CPU caches daylight, visible torches and underground portals separately
from the moving player. Precomputed tile IDs
are sorted by average opacity. Where lights overlap, the composer chooses the
less opaque 8x8 tile. This bounds runtime cost but is an approximation to a
per-pixel minimum and can produce small seams at overlapping light boundaries.
Lights do not add brightness and do not cast shadows through terrain. Static
sources are gathered from the current 16x16-cell viewport, as in the previous
implementation; sources outside that cache are not considered.

Walking reuses the static-light mask instead of stamping every torch again.
A viewport shift with the same sources copies the overlapping rows and stamps
only the exposed edge. A 256-byte ring of source types detects additions,
removals and sources entering/leaving the viewport; those rebuild the cache.
Ordinary terrain edits do not invalidate unchanged lights. Player-only masks
use native block copies; overlapping lights use a native 16-bit loop with a
private, page-aligned scratch area and skip already fully illuminated cells.
Static sources retain priority over the player on equal-rank tiles, preserving
the original mask exactly, including tile flip bits.

## Storage and uploads

| Resource | Location | Bytes |
| --- | --- | ---: |
| Gradient tiles and compressed stamps | ROM bank 3 | 31,532 |
| Gradient characters | VRAM word `$2000` | 10,560 |
| BG2 tilemap | VRAM word `$6800` | 2,048 |
| Writable mask | WRAM `$7F:5000-$57FF` | 2,048 |
| Cached daylight and static lights | WRAM `$7E:2000-$27FF` | 2,048 |
| Stamps decoded once at boot | WRAM `$7F:6000-$F93F` | 39,232 |

The ROM is a 256 KiB LoROM. Native 65816 loops unpack and compose the mask
without consuming a second tilemap-sized allocation in near RAM. Gameplay
world generation only overwrites `$7F:0000-$4FFF`, so the stamp cache survives
starting another game.
The cached map is above the hardware stack and outside compiler near RAM.
Native block moves temporarily change the data bank; NMI saves/restores that
register and explicitly selects bank 0 before accessing PPU registers or the
frame counter. The compositor also restores the direct-page register before
returning to C.

BG2 scrolls with the terrain between mask updates. The mask is rebuilt when
the rounded light center, viewport row, lamp radius or world/state changes.
Terrain no longer needs to be rebuilt merely because the player walks into
another horizontal cell.

Normal play uploads at most 5,152 bytes in one VBlank: BG1 and BG2 maps,
512 bytes of HUD rows, and 544 bytes of OAM. Unchanged HUD frames skip those
512 bytes and all three UI DMA setups. A transition needing all three
full tilemaps uses two VBlanks instead of overflowing one. Mesen checks both
DMA start times and the post-DMA scroll write against the blanking interval.

`tests/lighting_test.py` validates the atlas, every radius/alignment stamp,
compression, monotone falloff, tile seams, palette and storage limits. The
emulator test verifies the decoded WRAM checksum, actual PPU layer routing,
within-tile brightness variation, sub-tile movement, multiple lights, daylight,
fuel depletion and lamp upgrades. Screenshots are saved in `build/lighting_*.png`.

`scripts/profile_lighting.py` exercises movement, maximum upgrades, 8/32-torch
fixtures, scrolling in both directions and the daylight edge. It compares the
actual composed WRAM map against an independent player-first reference and
checks DMA timing plus minimum tick budgets. Measurements describe emulated
game updates, not the host emulator's FPS counter. The game targets 30 Hz;
see `VALIDATION.md` for before/after rates and remaining dense-scene limits.
