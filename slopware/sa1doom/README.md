# sa1doom (SaDoom-108)

Doom (shareware) for the SNES with the SA-1, from [femto-doom](https://github.com/embedded-doom/femto-doom), with a view of 108 x 144
pixels. It follows on from SaDoom, an earlier version with 80 x 58 that is not here, and [st018doom](../st018doom), the same for the ST018. It is drawn in low detail: 54 columns, each two pixels wide. The ROM is `build/v108-game/sadoom.sfc`: 4 MB, 128 KB BW-RAM;
the last one with all 108 columns was x136. Y or X fires, A or B uses and confirms, L and R strafe, Select is the map, Start the menu.

Only sources are here: no ROM and no game data.

## Speed

Measured in Mesen's core; SA-1 cycles a view at 10.74 MHz.

| | at the start (w11) | 108 columns (x136) | 54 columns, now (z3) |
|---|---|---|---|
| Attract demo, frames 2100-5100 (`test/fps.sh v108-game`) | | 11.52 fps | 20.77 fps |
| E1M1's start, standing still | | 14.42 fps | 22.09 fps |
| Attract demo, cycles a view | 1,540,649 | 948,976 | about 517,000 |
| demo1 / demo2 / demo3, one tic a view (`build/spd.sh`) | 1,000,293 / 983,534 / 1,250,720 | 702,093 / 794,618 / 986,783 | 472,592 / 512,951 / 607,866 |

20 fps is 537,000 cycles a view: there is a margin of 3 to 4%, and it is an average. Busy scenes are slower, quiet ones faster.
Low detail alone gave 18.61 fps. The other cuts that were allowed (flat walls far away, a Spectre without its shimmer, no small
distant items) were not needed and are not in it. `ATTEMPTS.md` lists every attempt.

The map laid over the view (Select) runs at about 3 fps, as its lines are drawn by the engine's C code. A button pressed for less
than about a third of a second can be missed then.

On entering a level the lower rows of the status bar show noise for a moment, as they did before this work.

## Building

This does not build from this repository alone. In WSL: `TOOLS=... SDK=... FEMTO=... GEN=... CC65=... bash build.sh`, with
`DEMO=demo1 [NODRAW=1]` or `WARP=8` for variants.

- `TOOLS`, `SDK`: llvm-mos with a native 65816 back end: branch [`snes-65816`](https://github.com/Flipphone22/llvm-mos-spc700/tree/snes-65816) of llvm-mos-spc700; the SDK is its `snes-sdk/`
- `FEMTO`: femto-doom, commit 08fb7e7, by default `../ext/femto-doom`
- `GEN`: what building [st018doom](../st018doom) makes of the shareware WAD, by default `../st018doom/build/gen`
- `CC65`: cc65 for Windows, by default `../tools/cc65`

Some tests also need st018doom's test files and its changes to MesenCE. Use `-Os`; `-O2` does not fit the code banks.

- `engine/`, `sa1/`, `snes/` and `tools/mkrom.py` are edited by hand. `tools/mkengine.py check` rebuilds `engine/` from femto-doom's
  files and `tools/engine.patch` and compares; `save` after an edit. The scripts that made SaDoom's are not used here.
- `tools/frames.py`, part of the build: gives each C function's `.Lstatic_stack` frame its own bytes, and fails the build if frames in
  the direct page overlap. The compiler takes for granted that assembly never calls back into C, which it does here.
  SaDoom and SaDoom-256 are built without this.
- `build/crossjmp.py`: lists branches between sections that may land in different banks.

## What is different from SaDoom

SA-1:

- In assembly now: monsters' chasing, state changes, sight, traces, movement, things at rest, effects, the player's movement and view
  height, the status bar's widgets.
- `boolean` has 16 bits (`sa1.h`). Enums must stay at 32 bits: with 16, demo1 goes differently.
- $03B0-$03D0 in I-RAM holds 11 pointers of 3 bytes for a level's data (`P_WalkLevel`; written in order, as each write spills a byte
  into the next). $03D2-$03DB: the column list's counters, of which the SNES's CPU reads `LIST_N` and writes `LIST_DONE` at $33D2 and $33D4.
- Tables that `tools/mkrom.py` puts in the ROM: which 64-unit cells have no line near, which node a cell starts from, sleepers'
  types and places, light, texture steps, slopes.
- `tools/apart.bin`: which subsectors one-sided lines always hide from each other; sight checks stop there. Made by `tools/pvs`.
- `BACKLOG`, `BEHIND`, `QUICK` in `segs.S`: when the SA-1 draws a column itself.

- The view has 54 columns: walls, sprites and clipping are worked out for 54. A column is 144 bytes in a row, at column * 144.
- Shot traces look at the lines of one block after the other and stop at the first hit (`P_TraverseSoFar`).

SNES's CPU:

- The upload: 54 DMAs of 128 bytes with VMAIN $8C, which goes on to the next column by itself, then 54 of 16 bytes with $84.
  It ended on line 280 at the latest in about 12,000 views; the picture begins on 286. Tiles and sprites
  come after it, and only while the beam leaves time (`INTIME`).
- The status bar is drawn by a second thread (`bar_task`) with its own stack and direct page. It runs while there is no column to draw,
  and for 16 rows a frame at least (`BARCREDIT`). So a number can change some views later than before.
- That thread and the interrupt run from bank $7E: code in the ROM made the SA-1 wait for the ROM.
- The column loops run from bank $7E too. In low WRAM, where they were, are the 24 brightest light tables, so that the loops read no
  ROM for a pixel. `$7E:8C00` on is the tile cache, `$7F:E000` on is free.
- A run that goes more than once around its texture gets a turned copy of it, so that the row never wraps in the loop. Before, the wrap could
  move a texel by one; x136 still does that, rarely.
- A tile cache for the status bar (2,048 slots) and a table of noise for the Spectre.
- Columns by a copy of the texels in low WRAM and pushes through the window at $6000. Texels of several pixels are drawn as runs, from bank $7E.
- DMA channel 2 only copies texels. Channel 3's registers are memory: they take 6 clocks, WRAM takes 8. Channels 4 to 7 are HDMA.
- HDMA costs 8 clocks a line and channel until its table ends, so the tables end early; the interrupt at line 202 turns the display off.
- `ldone` is rounded up to a multiple of 8 for each view, as `LIST_N` is on the SA-1: the list's end is only looked for then.
- The status bar is not redrawn when only the palette flashes.

## Risks that remain

- `apart.bin` was tested by about 45 million random traces, not proven. On E1M7 one and on E1M9 seven got through before those pairs were
  opened. A leak would mean a monster that does not see the player where it should.
- Traces end at solid walls; a line behind a wall and nearly in line with it could be met in another order.
- Tested in Mesen's core only.

## Tests

    build/finish.sh        all of the following on the final ROM
    test/fps.sh v108-game  frame rates
    build/spd.sh           the three demos' first 2,600 frames, every tic against the PC's
    build/long2.sh 32000   the three demos to their ends, every tic
    build/chk.sh 4300      pictures against the C engine's on a PC
    build/gate.sh          frames.py, and that it still finds an overlap
    test/barchk.sh v108-game:2960  the status bar in VRAM against what was drawn, when a run ends
    build/regw.sh          functions that return with a saved register changed; needs the emulator copy ~/mesen-t

Results for this ROM: 2134, 3836 and 5026 tics, 0 differ; 1675 pictures as the C engine draws them with the same cuts, 0 differ;
0 overlaps; 0 registers; the status bar in VRAM as drawn in every dump taken while it was not being redrawn.

## Licence

GPL version 2, as femto-doom's: see `LICENSE`. `engine/` holds changed files of femto-doom, which comes from PrBoom and GBADoom.
