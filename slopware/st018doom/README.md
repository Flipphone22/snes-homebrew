# st018doom (StDoom)

Doom (shareware) for the SNES with the ST018, the 21 MHz ARMv3 coprocessor of one Super Famicom cartridge.
The engine is [femto-doom](https://github.com/embedded-doom/femto-doom), which runs on the ARM in 16 KB of RAM. The 65816 serves the
WAD, draws what the ARM tells it to and plays the sound.

Only sources are here: no ROM and no game data. [sa1doom](../sa1doom) is the same for the SA-1, and faster.

## Playing

| File | For |
|---|---|
| `build/stdoom.sfc` | Mesen 2.1.0 and MesenCE, with `build/st018.rom` copied to the emulator's `Firmware/st018.rom` |
| `build/stdoom-embedded.sfc` | MesenCE with `tools/mesen-st018.patch`: the ST018's program follows the ROM |

Copying `st018.rom` there replaces the original chip's dump, if you have one, so keep a copy of that.

Y or X fires, A or B uses and confirms, L and R strafe, Select is the map, Start the menu.

## Building

GNU make, Python 3, ca65/ld65 in `../tools/cc65`, GCC 8 in `../tools/armgcc8` (later ones have no ARMv3), femto-doom (commit 08fb7e7)
in `../ext/femto-doom`, and in `../build/femto.wad` the WAD its converter makes of the shareware `doom1.wad` with `--screen 240x160`.
`..` is this repository's `slopware`; `make ROOT=...` takes another place for all but femto-doom.

    make                        the game
    make DEMO=demo1 NODRAW=1    a -timedemo that reports every tic, without drawing; without NODRAW with
    make WARP=8                 leaves the first level after 3 seconds as if it were E1M8

## How it works

- `arm/`: start-up code, C library, the engine's platform layer, and `protocol.h`, the commands to the SNES.
  Everything goes through a one byte mailbox.
- `snes/`: the command loop, drawing, and a V-IRQ that does the uploads and counts tics.
- `engine/`: the engine's files that differ from femto-doom's; `make` takes these in place of the originals.
- `tools/build_assets.py`: turns the WAD into SNES formats and repacks the maps for few, short fetches.

The view is 80 x 58 on Mode 7, scaled by three. For a wall column the ARM sends texel numbers while the 65816
runs an unrolled loop that looks each up in the WAD and the light table and pushes it to the view buffer. The
status bar is on the same Mode 7 layer, unscaled. Title, intermission and finale use Mode 3; menus and
messages are sprites.

In the converted sprite columns the last post is marked in its length (over $80; $80 alone is 128 rows), not in
its start: the shotgun's reload frames start posts below row 127.

Reading the WAD costs about 420 clocks a fetch and 48 a byte, which decides the speed. Hence the tables of
`arm/fastmap.c`, the BSP's top in ARM ROM, the remembered lines that block monsters' views (`p_sight.c`), and
sleeping monsters that take their turn without being created (`P_SleepOn`).

## Tests

`test/st018.sh` and `test/full.sh` need `st018run`, built in WSL by `tools/build_mesen.sh`.

    test/st018.sh demos              the three demos for LIMIT seconds against the engine on a PC
    test/full.sh                     the same to their ends
    test/st018.sh profile FROM TO    where the time goes between two frames
    test/st018.sh run NAME ...       screenshots, scripted input, sound recording
    test/run.sh NAME FRAMES KEYS     screenshots from the Windows Mesen

The reference traces come from `test/host.sh`.

## The changes to MesenCE (`tools/mesen-st018.patch`)

For [MesenCE](https://github.com/nesdev-org/MesenCE) at commit 035559f, in `../ext/MesenCE`. Like MesenCE they are under the GPL, version 3.

- `St018Profiler.h`: cycles per ARM instruction, callers of a function, and mailbox faults: a byte read
  before it was there or overwritten before it was read.
- ST018 firmware appended to the ROM file.
- `St018Run/`: a runner without a window that decodes this protocol.

## Limits

- Only tested in Mesen. It gives the ARM one clock per access, and the drawing loops depend on the ARM
  keeping up. A real ST018 may be slower, which would put wrong pixels into the picture.
- bsnes and ares are untested.
- Large fights run at about 5 to 11 frames a second, E1M1 at 14 or so; the game itself keeps its speed.

## Licence

GPL version 2, as femto-doom's: see `LICENSE`. `engine/` holds changed files of femto-doom.
