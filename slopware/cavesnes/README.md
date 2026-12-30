# cavesnes (Cave Story)

Cave Story for a stock SNES: no SA-1 or other extra chip, a 6 MB ROM with battery saves. It is built on
[tilderain's cave-story-snes](https://github.com/tilderain/cave-story-snes), which comes from [andwn's Cave Story MD](https://github.com/andwn/cave-story-md).
New here are the drawing of sprites and backgrounds, the sound engine, the menus, the text boxes, the credits and the speed.
Many effects follow [cave-story-gba](https://github.com/tilderain/cave-story-gba).

The sources and the game data are here, but no ROM.

## Speed

PAL, running, jumping and shooting for 600 updates in each of 116 rooms, in Mesen's core:

| | |
|---|---|
| Average | 49.89 fps of 50 |
| Slowest room | 46.66 fps |

The game logic is C. About 26 KB of the roughly 617 KB of code is assembly by hand (`port/native/*.S`): sprites, collisions and the loop
over the entities. C versions of the same code are used without `--asm-hotspots`.

## Known limits

- In Oppression some of the longest sound effects are cut short, as the song leaves little sound memory. In Running Hell it is rarer.
- A few songs have a shorter echo than the original, to make room for effects.
- Tested in Mesen only, not on a real SNES.

## Game data

`res/` and `src/data_converted_part*.c` come from cave-story-snes, commit a7c31ba5. Three songs (`PierWalk`, `PeopleOfTheRoot` and `WindFortress`), some
pictures and `port/upstream/` come from cave-story-gba, commit 7f02f04b; the `.json` files give paths and hashes. `port/upstream/` also has a few excerpts
from [CSE2](https://github.com/gameblabla/CSE2). The build makes `src/native_*_data.c` from these (`tools/native/convert_*.py`).

## Building

Python 3, [wla-dx](https://github.com/vhelin/wla-dx) for the sound driver, and llvm-mos with a native 65816 back end:
[llvm-mos-spc700, branch snes-65816-v340](https://github.com/Flipphone22/llvm-mos-spc700/tree/snes-65816-v340). Its `NATIVE-65816.md` has the build steps, and the SDK is
in `snes-sdk/`. It is experimental. The ROMs measured here were built with v340 before the branch was made; the branch itself has not been tried on this game.

wla-dx's programs are expected in `../reference/wla-build/binaries`. In Linux or WSL, sound first, then the game:

```
python3 tools/audio/build.py
python3 tools/audio/build_harness.py
python3 tools/audio/build_six_mib_audio.py --audio-directory AUDIO
python3 tools/audio/build_native_audio_probe.py --resident-audio --audio-directory AUDIO --toolchain-descriptor TOOLS.txt --output out/PROBE
python3 tools/audio/build_game_integration.py --resident-audio --audio-directory AUDIO --rom-bytes 6291456 \
  --pack-stage-tiles --pack-credit-text --english-credit-tables --pack-core-data --lto-audio --optimization O2 \
  --backend-options port/native/backend-options-v340.json --toolchain-descriptor TOOLS.txt --abi-probe out/PROBE \
  --asm-hotspots --tidy-assembly --output out/GAME
```

`TOOLS.txt` has three lines, `build = NAME`, `toolchain = C:/...` and `snes_sdk_prefix = C:/...`. The paths are Windows ones, which the scripts turn into `/mnt/c/...`.
The ROMs are `out/GAME/game-asm.sfc` (NTSC) and `game-pal-asm.sfc` (PAL).

A bug in the compiler's `mos-copy-opt` pass, also in v340, can read half of a register after it has been overwritten. It froze the game when the Sisters were beaten.
`src/ai/sisters.c` is now written so that it does not happen. Check a new build with [`tools/overlap.py`](../sm64/tools/overlap.py) of sm64.

## Where things are

- `src/`: the game. `src/ai/` the enemies and bosses, `src/db/` tables, `native_*.c` the drawing for the SNES
- `port/native/`: assembly, compiler options, `tidy_assembly.py`, which shortens the compiler's output
- `audio/driver/`: the SPC700 driver, an altered SNESMOD (`FORK.txt`). `audio/game/`: the sound code on the SNES's CPU
- `tools/audio/`, `tools/native/`: build scripts and converters
- `tools/native/gfx_sweep.py`: plays every room in Mesen, and measures speed and compares pictures. Set `MESEN` to the full path of `Mesen.exe`, and
  `FIXTURE` in the script to a battery save (8 KB) of the game

## Licence and thanks

Cave Story is by Pixel (Daisuke Amaya). [Cave Story MD's licence](https://github.com/andwn/cave-story-md/blob/master/doc/LICENSE.md) (MIT and others) covers the code from there.
The sound driver is under SNESMOD's and PVSnesLib's licence, `audio/driver/UPSTREAM-LICENSE.txt`.

Thanks to andwn, tilderain, livvy94 (the SNES soundtrack), Mukunda Johnson and KungFuFurby (SNESMOD), PVSnesLib and vbcc; and from
Cave Story MD to andwhyisit, DavisOlivier and Sik.
