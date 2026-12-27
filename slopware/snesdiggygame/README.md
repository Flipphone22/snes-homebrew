# SNES Diggy Game

**SNES Diggy Game** is a mining and upgrade game for SNES, built with **llvm-mos**.
Dig down to the sealed core at depth 612 and recover it to win immediately.
Underground travel stations are optional stops along the way.
The SNES hardware foundation follows this repository's MIT-licensed
`snes-Celeste` project. Art and music have separate licensed source records.
See [CREDITS.md](CREDITS.md), [LICENSE_AUDIT.md](LICENSE_AUDIT.md), and
[INDEPENDENCE.md](INDEPENDENCE.md) for provenance and the content redesign.

The title screen is a plain centered name and **PRESS START** prompt.
The 50x build carries a small testing label at the bottom.
Build filenames are `SNESDiggyGame.sfc` and `SNESDiggyGame-50xOre.sfc`.

The soundtrack now runs in gameplay and progresses with current depth:
**My Street -> oGnomo 7basement -> devhell1 -> devhell2**. The reusable SPC700
engine performs gradual channel transitions and plays concurrent gameplay SFX
and drill/jet loops. Samples use offline Gaussian pre-emphasis. Effects now use compact synthesized impacts, chimes, and drill/jet textures. See
[audio/GAMEPLAY.md](audio/GAMEPLAY.md) for behavior and verification.

This folder has the sources only: no ROMs, and none of the unused songs and sounds that `CREDITS.md` and `LICENSE_AUDIT.md` list
under `research/`. Build with `python python/build.py --sdk C:/llvm-mos`; the SDK needs SPC700 support.

The world is **16 columns × 640 rows of 16×16-pixel gameplay tiles**. Its width
is exactly the SNES's 256-pixel screen: **32 columns of 8×8 hardware tiles**.
Only the camera's vertical position changes. The display is 256×224, NTSC.

## Play

Open **`build/SNESDiggyGame.sfc`** in a SNES emulator. The ROM is a headerless
256 KiB LoROM. Allow several seconds for the initial soundtrack upload, then
press Start, wait for the seeded mine to generate, and dig!

| Control | Action |
| --- | --- |
| D-pad left/right | Walk |
| B | Jump; hold to fly after buying Jet Booster; cancel menus |
| Y + direction | Mine in that direction; hold to repeat |
| Y alone | Mine in the direction you face |
| Up/down | Climb ladders and ride elevators |
| Up beside the surface shop | Open the shop |
| Up at a station | Activate optional travel stop; press again to return |
| X | Open the build menu |
| L / R | Select ladder, torch, or elevator |
| A | Place selected equipment; confirm menu selection |
| Start | Pause; access Retreat and Controls |

Mine ore, return to the shop at the right of the surface, select **SELL ORE**,
then buy supplies and upgrades. Hold Y while walking left or right to mine
ahead; you move into the cleared space as each block breaks.
Jumping rises 44 pixels (2.75 blocks) when there is room overhead.
A bright gold corner marker outlines the targeted tile while Y is held,
including between swings and when a block cannot be mined.
Y+Up digs the overhead tile without jumping. Holding Y pauses vertical climbing
on ladders and elevators; shop and station interactions use Up without Y.
To pick up a ladder, aim at any section with **Y + direction**, or press **Y
alone while standing on it**. Mining takes as long as dirt with the same tools.
This removes that placement (up to four tiles)
and returns one ladder to your equipment stock, even with a full ore pack.
If your ladder stock is already 99, it stays placed. Use an explicit direction
to mine surrounding blocks while standing on a ladder.
Torches can also be recovered with **Y + direction**, or **Y alone while
standing on the torch**. They take as long as dirt to mine, return one torch
to equipment stock, and stop lighting the area when removed. A full ore pack
does not prevent recovery; at 99 torches the placed torch stays in place.
The hut is marked **SHOP**. Walk up to it at ground level and press or hold Up
without Y to enter; a nearby prompt shows when it is in reach. Release Up before
reopening after leaving. Surface ground stays fully lit, and placed equipment
remains visible above ground.
Each block keeps its mining damage for the current game, even when you release
Y, hit another block, jump away, or return after a rescue. Repeated jump swings
can finish hard-to-reach ore. The active target shows widening cracks as damage
accumulates, and hits/breaks throw small debris. Short red corner brackets identify
blocked attempts, with the reason in the message bar. Replacing a block or
starting a new game resets its damage.
You can keep mining with a full pack. More valuable minerals replace the
cheapest carried ore. A full cargo count is highlighted in gold. SELL ORE sells
the entire pack; an empty pack is labelled EMPTY, and unaffordable shop prices
appear in red.
The drill, jet and lamp share the **FUEL** tank, which starts at **160**. Every three drilling hits that damage
blocks cost one fuel; empty targets, blocked rock and cooldowns cost none.
Jet flight uses one fuel per 10 game ticks (about three per second), and the
underground lamp uses one per 90 ticks. These costs add together. An empty
tank stops drilling and jet flight and leaves only a small emergency light;
placed torches remain lit. Walking, normal jumping, climbing, placing equipment
and station travel still work. Fuel at the shop costs **9 credits** for a full
refill; a full tank cannot be charged again. Partial drilling usage carries across
target changes, button release and refills.
Rescue returns you to the shop foundation. Your money and upgrades survive;
your ore remains in a recoverable dropped pack. Rescue supplies at least 25 fuel.

Buy the **Jet Booster** for **$3,800** at the bottom of the shop list. Hold **B**
to fly upward, use Left/Right to steer, and release B to descend. It is a
permanent upgrade for the current game and consumes fuel while B is held.
You can mine while flying. Without the upgrade or with an empty tank, B performs the normal ground jump.
Falls from any height are safe and do not drop your ore.

Drill levels **3, 5, and 7** open seams at rows **176, 336, and 496**.
The rock changes across those seams: **warm upper rock**, **blue shale**,
**green crystal rock**, then **red basalt**. Each region has two dirt and two
stone textures with the same mining costs as before. Ore backings use the local
rock texture and palette, while mineral colors stay consistent across seams.
Loose boulders also use the local rock shades, including when they cross a seam.
The mine mixes winding shafts, broad galleries, bulging pockets and passages
split by stone pillars, separated by irregular stretches of solid ground.
Harder rock forms connected bands. Ore uses the earlier, more even spread:
small two-tile deposits selected independently for each row, with the larger
chambers kept clear. Eight larger chambers vary in position, shape and size
between seeds. Drill seams remain intact; these rooms add no new objectives.

Optional travel stations sit at rows **88, 232, 376, and 520**, on the left edge.
Press Up to activate one. Its first activation gives a credit grant and refills
fuel; press Up again to return to the surface. The surface terminal returns
to the last station used. Stations do not require minerals and can all be skipped.

The single objective is the **core at row 612, column 8**, a luminous mineral on a continuous basalt plinth
in a vaulted chamber lit by torches. Mine it with Y to win immediately underground.
The player and hazards freeze while the recovered core rises with sparks for
about two seconds, then a clean ending card shows **THE END**, **THANKS FOR PLAYING**,
and **START: TITLE SCREEN**. Start skips the animation to
the card; Start on the card returns to the title. No station checklist or trip back to the shop is
required, and recovery works with a full pack. The HUD and pause menu show the
goal depth. The drill still needs fuel to recover the core.

## Build

Requirements: Python 3.10+, Pillow, and an llvm-mos SDK with both
`mos-common-clang` (`mosw65816`) and `mos-sim-spc700-clang`.

```powershell
python -m pip install -r requirements.txt
python python/build.py --sdk C:/llvm-mos
# Or:
./build.ps1 -Python C:/Python310/python.exe -LlvmMosPath C:/llvm-mos
```

The integrated soundtrack build is validated on Windows with the custom
SPC700 llvm-mos SDK described in `audio/README.md`. Set `LLVM_MOS_PATH` or pass
`--sdk` for its location. `make COMPILER=llvm-mos` invokes the same builder.
The game host uses llvm-mos. No tools are downloaded by a build.

The builder converts the checked-in CC0 visual sources into SNES tiles and palettes, compiles the
resident soundtrack with pre-emphasis and the SPC700 engine, embeds graphics,
lighting and the audio payload, then compiles and links the 65816 game and
verifies its checksum and embedded audio bytes. Outputs include `.sfc`, linker
maps, per-ROM build reports, and `audio/build/engine.spc`.

By default the builder produces both **`build/SNESDiggyGame.sfc`** (regular)
and **`build/SNESDiggyGame-50xOre.sfc`** (testing). The testing version pays
**50 times the regular ore sale value** and starts every new game with
**$1,000,000** (regular starts with $24), with the same shop prices, ore
generation, and mining difficulty. Its title screen says **50X ORE TEST**.
Use `--variant regular` or `--variant ore50x` to build only one version.

## Verification

```powershell
python tests/run_tests.py
python scripts/run_mesen.py --mesen C:/path/to/Mesen.exe
python scripts/run_mesen.py --mesen C:/path/to/Mesen.exe --variant ore50x
python scripts/test_game_audio.py --mesen C:/path/to/Mesen.exe
python scripts/test_game_audio.py --mesen C:/path/to/Mesen.exe --variant ore50x
python scripts/profile_lighting.py --mesen C:/path/to/Mesen.exe
python scripts/profile_lighting.py --mesen C:/path/to/Mesen.exe --variant ore50x
```

The first command needs a native C11 compiler (`HOST_CC` can override its
path). It tests generation, mining, all 18 ore tiers, purchasing, upgrade gates,
building, physics, pause, boulder deaths, recovery, power, optional stations, all-ore sales and immediate victory.
It also round-trips every converted CC0 terrain/player pixel through SNES planar encoding
and validates the lighting atlas, compressed stamps, gradients and memory bounds.

The second command runs the **compiled SNES ROM** using Mesen 2's test runner.
It exercises controller input, mining, shop/build/pause menus, retreat, and the
deep-core victory transition, verifies the SPC700 startup handshake, and captures
screenshots in `build/`. It uses explicit position fixtures to reach the mining
and endgame scenarios; this is not a real-time playthrough of the complete mine.
See `VALIDATION.md` for the recorded results and limits.
The 50x emulator run writes its own report and screenshots under
`build/mesen-50xOre/`, leaving the regular run's artifacts intact.

## Project structure

```text
src/mainBankZero.c            Main loop, like snes-Celeste
src/game.c, game.h           Portable game rules and mine generation
src/game_audio.c            Gameplay depth, scene, event and machine audio policy
src/render.c                World, HUD and menus
src/lighting.c              BG2 light-mask composition
src/port/                   SNES registers, DMA, joypad and SPC communication
src/assets/                 Generated SNES graphics and asset assembly
shared/port/llvm-mos/        Native startup, interrupt/graphics helpers, linker
audio/                      Active SPC engine, host transport, converter and lab ROMs
python/                     Licensed-asset packing and compiler orchestration
assets/cc0/                 Visual source packs, grants and hashes
assets/snes/                Converted terrain and crawler previews
licenses/                   Third-party notices and audit inventory
scripts/, tests/            ROM checks, emulator harness and portable tests
```

The port uses the MIT-licensed snes-Celeste native-mode
startup and SPC700 playback foundation, with a smaller, independent LoROM
layout. All executable code and ordinary constants stay in bank 0, avoiding
near-call banking hazards. Graphics are in bank 1, sound in banks 4-5, and the
light-mask atlas and compressed stamps in bank 3. Bank 2 contains the 512-byte
art lookup and 2 KiB of regional world-tile lookups, read with explicit long
addresses. Regional ore and boulder selection is generated offline. Graphics, lighting and audio
transfers use explicit source-bank values; banks 6-7 remain unused.

The full 10,240-byte mine lives at **WRAM `$7F:0000`**, with 10,240 bytes of
per-block mining health at **`$7F:2800`** (ladder cells also encode placement
membership there so recovery refunds one item per placement); ordinary near-addressed
RAM holds the game state, viewport, tilemaps and OAM. BG1 uses a 32×32 tilemap
ring, BG3 carries the fixed HUD, and OBJ carries the miner and dropped packs.
The native helper expands each 16×16 metatile to four 8×8 characters.
All VRAM/OAM uploads happen during VBlank, or forced blank during initialization.

BG2 supplies a grayscale subscreen mask; SNES color math subtracts it from BG1.
The rounded light gradients have ten shading levels, with variations inside
each 8x8 mask tile, and follow the player in four-pixel steps. Torches and
underground stations contribute their own light; the surface terminal does not.
Unlit terrain and ore are completely black. The HUD and player remain full brightness, and the
surface stays in daylight. The mask uses `$7F:5000-$57FF`; decoded light stamps
use `$7F:6000-$F93F`. A static-light cache at `$7E:2000-$27FF` avoids rebuilding
torch lighting while walking and reuses unchanged rows while scrolling.
See [LIGHTING.md](LIGHTING.md) for the implementation and limits.

## Design and implementation

- Evenly spread small mineral deposits, connected rock bands and irregular cave
  stretches use authored depth bands and prices. Eight larger chambers vary
  in position, shape and size by seed.
- Recovering the deep core ends the expedition. Optional travel stations activate
  with Up and award fuel and credits once.
- Graphics use CC0 cave, mining and industrial art adapted into detailed 16x16
  tiles with six terrain palettes. The player is a tracked drill crawler with
  normal/upgraded parts and directional mining poses. Credits and source hashes
  are retained under `assets/cc0/`.
- Lighting uses BG2 and subtractive color math with rounded gradients. It has
  no wall occlusion; overlapping sources select the brighter mask tile.
- The shop is at the right of the screen and has an indestructible rescue base.
- Full packs replace cheaper ore; the shop sells all carried minerals.
- Ladders extend up to four cleared tiles. Elevators excavate up to 60 cells,
  stopping at progression barriers, stations, the core, or the mine floor.
- Boulders advance one cell per six game ticks within the nearby simulation
  region. Ordinary stone does not fall. Falling boulders still trigger rescue;
  landing after a long fall does not.
- Equipment caps and four dropped-pack slots bound memory usage. If all four
  slots are occupied, a later rescue replaces the first dropped pack.
- Four resident tracks play through the reusable SPC700 engine; six voices
  carry music and two carry effects. The new effects have native WAV previews for listening review. See `audio/FIDELITY.md` for measured soundtrack fidelity.
- There is **no cartridge save system**. Start on the victory screen returns
  to the title; a new game generates a new mine. Emulator save states work.

Source attribution and asset provenance are in `CREDITS.md`.

For the player guide, see [PLAYER.md](PLAYER.md). Prepare a tested release
candidate with `python scripts/prepare_release.py --sdk C:/llvm-mos --mesen C:/path/to/Mesen.exe`.
This produces separate regular and 50x test archives, including credits and
notices. See [RELEASING.md](RELEASING.md) for the workflow and remaining release checks.
