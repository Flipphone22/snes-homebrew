# SM64 on the SNES's SA-1

A port of [sm64-gba](https://github.com/Kodoque1/sm64-gba) (Super Mario 64's movement code and all 45 areas of its levels) to an
8 MB SA-1 cartridge with 256 KB of BW-RAM. Compiler: llvm-mos with a native 65816 back end (Building, below), the one SaDoom uses.
The ROMs hold data from the user's own Super Mario 64 cartridge image: private, not to be shared.

Only sources are here: no ROM, no game data. You need your own Super Mario 64 (USA) cartridge image.

## Building
In Linux or WSL (tested on Ubuntu 22.04):

1. Packages: `sudo apt install build-essential clang git python3-numpy python3-pil rsync cc65 cmake ninja-build`
2. The compiler, llvm-mos with a native 65816 back end: branch
   [`snes-65816`](https://github.com/Flipphone22/llvm-mos-spc700/tree/snes-65816) of llvm-mos-spc700. Its SDK is in it, in `snes-sdk/`.

       git clone --depth 1 -b snes-65816 https://github.com/Flipphone22/llvm-mos-spc700 llvm-mos-snes && cd llvm-mos-snes
       cmake -S llvm -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DLLVM_TARGETS_TO_BUILD= -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=MOS \
         "-DLLVM_ENABLE_PROJECTS=clang;lld" -DCLANG_ENABLE_CIR=OFF -DLLVM_ENABLE_ASSERTIONS=ON -DLLVM_PARALLEL_LINK_JOBS=1
       ninja -C build clang lld llvm-ar llvm-nm llvm-objdump llvm-readobj

3. The game. `setup.sh` fetches the [decompilation](https://github.com/n64decomp/sm64) and [snes_spc](https://github.com/blarggs-audio-libraries/snes_spc), makes everything the game needs from it and your cartridge image, and builds
   `build/game/sm64.sfc`:

       TOOLS=/path/to/llvm-mos-snes/build/bin SDK=/path/to/llvm-mos-snes/snes-sdk ROM64=/path/to/baserom.us.z64 bash setup.sh

   It works in `~/sm64sa1`. If a step fails, start it again: it goes on there. `JOBS=8`: how much at once. After a change of the program only, `bash build.sh` (with the same `TOOLS` and `SDK`) is enough.

`ref/sm64-gba` is [sm64-gba](https://github.com/Kodoque1/sm64-gba) (commit 7fe9590, MIT licence, without its `docs`), which this port began from.
`snd/driver.bin` is `snd/driver.s`, assembled: this compiler takes the operands of some SPC700 instructions the other way round than the older llvm-mos that `driver.s` is written for (`snd/build.sh`, only needed after a change).
Paths beginning with `/path/to` in `build/rc0` are yours to fill in. Files named below under `playtest/`, and most of `build/`, are not here.

RC0 (playtest 14) draws 23.3 pictures a second on average, measured in an emulator.

## Playing
D-pad run, B jump, Y punch/dive/talk/pick up, A crouch (Z), L/R turn the camera, X + up/down zoom, Start pause.
Settings: TEXTURES (off, near, normal, far, fancy: at every distance), DETAIL (normal, far, fancy: the full models at every distance and water always seen through), WATER (clear, solid), CAMERA, counters, speed.
The normal ones are what all measurements below are for; both on FANCY cost 3 pictures a second on average (22.0), 15 in Jolly Roger Bay.
The pause menu: continue, leave the course, settings, CHEATS (god mode, collect any star of this course, caps, stars, full power), DEBUG (go to any area, act), save and quit.
Four files are saved in the cartridge's battery RAM. Select turns textures on or off, X + Select shows the level's name and the pictures a second.

## How it works
- The original movement code; every float is turned into signed 16.16 fixed point at compile time (`tools/fixfloat.py`).
- Renderer in assembler (`sa1/render.S`), with a C twin (`game/render.c`) that has to give the same pictures.
  128 x 92 pixels, 256 colours, shown doubled in Mode 7, three buffers. Lists made on the PC (`tools/build_world.c`) say what to draw from where, in order.
- Textures (`sa1/texture.h`): the level's own, at their real places, as averaged copies of 32, 16, 8 and 4 texels by distance; one step for the whole polygon, as on the
  PlayStation, no correction. The ground (what lies flat) has them up to 4000 units, walls up to 2000,
  in many areas less, so that a picture costs no more than playtest 9's (`game/depths.h`, twice the units, set by `build/setdepth.py`; the last columns of the table below; area 40 has none).
  The ground is most of what is seen and gets the time first; walls to 300 are plain in practice, as the camera is 700 away. Finer copies are used longer than would be free of shimmer (`FINE`), as it looks sharper;
  beyond, and in boxes under 96 points, the texture's average colour, one for both halves of a rectangle.
- Palette, for each area: 72 plain colours and 120 for texels, both chosen from what is used there (`tools/import_world.py`).
- Sky: the level's own, a picture in the background pixels (`tools/skies.py`). Trees, coins, stars, signs, Goombas and Bob-ombs: cut-out pictures made from the original models and textures
  (`tools/cutouts.py`). Icons: hardware sprites (`tools/icons.py`).
- Water has its texture near by and is opaque, so that what is below it costs nothing. While Mario swims (or wades in metal) and the camera is above it, every other point of it is left out
  (WATER on SOLID in the settings: never). To keep the speed, the bottom has no textures then and polygons of it further than 1200 units away are left out (`veiled`, `VEIL` in `game/render.c`), but on FANCY
  (`render_clear`; `dithered` in `sa1/render.S`): the bottom is seen through it. The lists hold what is below for the areas named at `clear` in `tools/build_world.c`; water that has moved is put in its place by `water_first`. The sea of lava is one colour (240). Mario is always drawn over them.
- 8 MB: the level's megabyte is switched to $D00000 (`BLOCK_REQ`, register $2221); `tools/pack.py` divides the levels (`tools/levels.txt`).
  What a level needs most is unpacked into banks $42 and $43 (`tools/squeeze.c`, `game/items.c`, `sa1/unpack.S`); the lists of what is seen
  are stored as differences (`tools/lists.c`, `sa1/lists.S`). 22 KB are free. `tools/pack.py` tries several orders of the levels until all fits.
- Second areas are entries of their own; doors, paintings, pipes and falls lead between them (below). Poison gas is mist, without harm.
- Mario: 82 triangles and a picture for his head, made from the original model from 9 sides and 7 heights (`tools/heads.py`); animation frames made on the PC (`tools/mario.py`).
- Where a surface shows one copy of a texture whose ends differ, the texture is drawn in by 8% (`inside` in `tools/import_world.py`): the coarse copies are rounded over the end otherwise, a black slit.
- Known: where a wall is between Mario and the camera, the camera stays behind it and he is hidden, as in playtest 9. A cure is in `build/camera-wall-probe.c.txt`; it takes 13 areas over the speed limit.
- The game always does 30 steps a second, however long pictures take (after more than 4 late steps it slows down).

## Objects
`tools/objects.py` places them from the decomp's level scripts and macro objects; `game/objects.c` runs them, `sa1/actors.h` draws them. All kinds of the original are in, but for 21 that show nothing or
only name a place where Mario arrives. **`build/objects-todo.md` lists these, and everything that is simpler than in the original.**
- `game/objects.c`: doors, warps, coins, stars, boxes, caps, switches, King Bob-omb, the chain chomp. `foes.inc`, `foes2.inc`: enemies. `moves.inc`: 58 ways in which platforms move.
  `bosses.inc`: Whomp King, Big Boo, Wiggler, Eyerok, Bowser. `people.inc`: penguins, Koopa the Quick, Toads, Mips, Hoot, Klepto, the eel and others. `talk.inc`: dialogue, signs, act selection, cannons.
  `places.inc`: water that rises and falls, chests, breaking walls, sounds of places.
- Limits: 6 enemies, 6 platforms or doors and 10 loose things (coins, flames, stones) are near at once, 12 are drawn, 5 of them as shapes. Most enemies wait beyond 1500 units; coins are seen to 2600.
  A picture taller than its distance is not drawn (a tree right before the camera).
- Hardware sprites are used for text and icons only: in a Mode 7 picture they cannot be behind a wall.
- To make room, Mario's animation leaves out poses that move him less than 15.5 units.
- The floors and walls Mario touches are kept as small records (44 and 34 bytes; `game/collision.c`, `tools/squeeze.c`), not as the decomp's `struct Surface`; `tools/patch_decomp.py` changes the decomp's
  sources for that (once, after fetching them) and takes out the films that are not in the game.

Tests: `test/objects.sh` (the scripts in `test/obj`, on the PC and the console; each says in `# expect` what must have happened, `tools/objcheck.py` looks), `test/pics.sh OUT.png` (a picture of each kind).

## Title, files, menus
- `game/title.c`, `sa1/head.S`: the original's logo with its zoom, the star-shaped opening, the tiles, and Mario's head as a live model: `tools/head.py` takes the shapes from the original's own head code
  (run on the PC: `tools/head`), `head2.py` makes them into 8 patterns that are added up and 4 lights, `titles.py` the pictures. With no lives left: the GAME OVER version.
- `game/screens.c`: file select (scores, copy, erase), star select, from the original's models and textures; `tools/lz.py` packs the pictures. `game/save.inc`: the files, two copies each with a sum, at the end of BW-RAM.
- `game/menu.c`: pause, COURSE CLEAR and the cheats. The text everywhere is the original's fonts and line breaks (`tools/fonts.py`, `tools/dialogs.py`), its boxes darken what is behind them (`tools/shades.py`);
  signs have white ones with black letters, as in the original. They open, scroll and close in the original's steps (`game/talk.inc`: `sBox`).
- Bob-ombs (`objects.c`, bobomb.inc.c), Buddies, signs and cannons were compared line by line with the original (playtest 13): what he may not walk through pushes him out (`shoved`, `away_from`),
  signs are solid, a kick recoils (`recoil`), a dive picks light things up, bombs set each other off, explosions and a rising cannon shake the camera (`gShake`). Each cannon starts from its own direction (its second parameter byte).
  Both camera films (`film_step`, `raise_step`) and the opening's flight (`menu.c`) count in 16.16: whole numbers made the picture tremble.
- Cannons (`talk.inc`): after the Bob-omb Buddy's words the camera goes to the lid, which slides away; the cannon rests in its pit, comes up in 68 steps, swings and leans, then he aims. The pit's cannon is
  only drawn from steeply above (`pit`): without a depth buffer it would be painted over the ground.
- Shadows of creatures: `shadow_drawn` in `objects.c`, a dark disc within 1500 units. Particles: `game/bits.inc`, two heaps of 12.
- Castle grounds: cells where a film's camera goes (`tools/eyes.py` -> `tools/eyes.txt`) keep small polygons (`all_of_it` in `tools/build_world.c`), the gate always does (`gate()`): else the sky was seen through the castle.
- While a film runs the buttons do nothing (`game_step`), but for its text boxes: without that exception the opening could not be left. `test/obj/intro.keys` closes the text and walks away.
- Lives are carried over from area to area as lives + 1 (`sGo.lives`): 0 lives used to become 4 at the next door, and GAME OVER hardly ever came.
- The buttons are written down in every blank (`PADS`), so none is lost however long a picture takes.

## Sound
The original's songs and effects, played by the SNES's own sound chip; the SA-1 only writes what it wants into the mailbox.
- `tools/sound/`: `notelog.c` runs the original's sound player on the PC and writes down its notes; `convert.py` makes streams for our player and BRR samples (`brr.c`, `instr.py`) from them. 21 songs (14 to 28 KB, `songs.txt`: which area has which; castle grounds and courtyard have none, as in the original) and 254 effects (`effects.txt`), 425 KB of ROM. Room for them: `tools/crunch.c` packs the levels better (LZ and Huffman codes, 1598 -> 1124 KB), read with the SA-1's own bit reader (`sa1/unpack.S`).
- `snd/driver.s`: the sound chip's program (1295 bytes, SPC700). 8 voices of music; effects take the last three when they need them. 20 KB of effects are always there, 28 KB are the song's, two slots (4.5 and 4 KB) get the other effects when they are asked for; these begin after 480 bytes, the rest comes while they play. `bash snd/build.sh snd/driver.bin 0x7800` in Git Bash; it also looks if each branch goes where it should: the assembler does not say when one is too far.
- `snes/sound.s`: sends commands and data, 60 bytes at most whenever the main loop has nothing else to do.
- `game/sound.c`: the decomp's `play_sound` (its numbers), and `sound_at` for objects, quieter with distance.
- Tests: `test/sounds.sh` (is each effect the game asked for in what the console played?), `test/songs.sh` (each song, from the ROM, against the original's notes), `tools/sound/fx.py` (each effect alone against the original), `tools/soundspec.py EFFECT...` (looks for the spectrum of those whose pitch slides, as the explosion).
- Build: `bash test/sound.sh`, then `test/data.sh`'s last line (`tools/pack.py`).
- Stand-ins and what is not there are listed in `build/objects-todo.md`. Notes over 8 at a time are left out (most: Big Boo's Haunt, the slide, the Bowser courses).
- Loading an area takes 0.2 s longer than in playtest 10 (0.7 s through a door); the music follows up to 2 s after.

## Speed
### Playtest 14 (2026-12-30)
Everything of `build/objects-todo.md` compared with the original once more. Same scenes, one run each: **23.27** pictures a second (playtest 13: 24.64, playtest 12: 24.79). The first version with all particles had 22.67; the user then asked
for the worst areas to be mended and for fewer particles outside DETAIL: FANCY. So `fewer()` in `game/bits.inc` halves particles, fish and bubbles there, flames of jets have 4 pictures instead of 7, water rings are models within 1000 units only,
the ship in the bay turns in steps of 40 / 65536, a shut chest's lid is only its shell beyond 1100 units and rests while nothing happens to it. More than 1 below playtest 13:

| area | playtest 13 | playtest 14 |
|---|---|---|
| mean of 45 | 24.64 | 23.27 |
| 36 jrb2 | 26.0 | 19.7 |
| 25 bitfs | 27.3 | 21.8 |
| 34 sa | 29.5 | 24.9 |
| 23 ddd | 27.0 | 24.0 |
| 31 cotmc | 25.4 | 22.2 |
| 4 castle_grounds | 25.8 | 22.8 |
| 9 wdw | 26.6 | 24.0 |
| 29 pss | 27.5 | 25.3 |
| 14 castle_inside3 | 21.9 | 20.0 |
| 12 castle_inside | 10.9 | 10.9 |
| 44 wdw2 | 19.9 | 18.0 |
| 38 sl2 | 18.8 | 16.2 |
| 1 wf | 20.0 | 17.9 |
| 6 jrb | 19.5 | 17.8 |
| 21 ttc | 12.7 | 10.5 |
| 37 lll2 | 16.4 | 14.6 |
| 8 thi | 24.9 | 23.3 |
| 2 ccm | 24.8 | 23.4 |
| 35 ccm2 | 29.2 | 26.2 |
| 10 castle_courtyard | 24.8 | 23.5 |
| 5 sl | 21.9 | 20.4 |
| 13 castle_inside2 | 11.1 | 9.8 |
| 26 bowser_1 | 28.9 | 27.8 |
| 28 bowser_3 | 26.2 | 25.2 |

As it is, one run (levels are left, speeches held; so other scenes): 20.48 (playtest 13: 22.69).
The last fixes, all found by the user at the chain chomp: pictures of things whose lowest point is not at their place were drawn too high or low (`low` in `render_actor_flat`); a sunken post was painted over by the hill, and Mario behind it
(`post_drawn` in `game/moves.inc`; the same for what sinks in lava, water and snow); the chomp's chain hangs as in the original; Lakitu's cloud has its size.
Checks: 45 of 45 levels and 251 of 251 object scripts the same on console and PC; physics 23 of 23; order; fuzz 45 of 45; songs; sounds. The SA-1's stack goes down to $077C at the lowest, in all levels' tours and all scripts (131 bytes; the older "54 of 80" came from a test that could not see
deeper): $0720 is the limit, and while polygons with textures are drawn it is at $07E2 or above. `build/p14/spemu.sh`, `splow.sh`, `spobj.sh`.

### Playtest 13 (2026-12-29)
Intro camera, Bob-ombs, Buddies, signs and cannons (see above). Checks: 45 of 45 levels and 187 of 187 object scripts the same on console and PC; physics; stack 54 of 80 bytes; order; fuzz 45 of 45; songs; sounds.
Speed, one run: 24.64 pictures a second in the same scenes (playtest 12: 24.79), 22.69 as it is (22.53). Levels 12, 21 and 43 are 1.4 to about 3 or more slower in that run; all three lie within the range of an earlier build started at eight different moments (12: 9.6-14.4, 21: 11.2-14.7, 43: 19.9-21.8).
Intro flight: 481 video frames in a row, no picture shown in two parts; while the sky can be followed (the first 220) the tilt never goes back. Only tried in the emulator.

### Playtest 12 (2026-12-28)
With all objects, clear water, text boxes and cannons. "Same scenes": the measuring ROM (`-DTOUR`: courses are not left, speeches close at once), as playtest 11 had it. "As it is": the ROM itself with the same
buttons; Mario now dies, leaves courses and is spoken to, so it shows other places, mostly the castle, and is no comparison. One run of `test/fps.sh` each; eight-run means before the water: 25.08 and 23.15.

| | playtest 11 | playtest 12, same scenes | as it is |
|---|---|---|---|
| mean of 45 | 25.16 | 24.79 | 22.53 |
| 6 jrb | 29.2 | 19.5 | 19.5 |
| 43 ttm4 | 28.7 | 21.4 | 21.4 |
| 27 bowser_2 | 30.0 | 23.6 | 20.4 |
| 38 sl2 | 22.4 | 17.4 | 17.4 |
| 28 bowser_3 | 30.0 | 26.8 | 23.6 |
| 5 sl | 25.2 | 22.6 | 22.6 |
| 23 ddd | 29.3 | 27.0 | 27.0 |
| 1 wf | 22.3 | 20.1 | 20.1 |
| 21 ttc | 16.0 | 14.1 | 16.7 |
| 8 thi | 26.8 | 25.1 | 25.0 |
| 26 bowser_1 | 30.1 | 28.9 | 26.6 |
| 4 castle_grounds | 27.0 | 25.8 | 25.8 |

All others are within 1.0 of playtest 11 or faster; none stops. The user accepted these speeds, and clear water as the default (2026-12-28). Jolly Roger Bay with WATER on SOLID: 26.4.

### Playtests 9 and 10
On the emulated console with the scripts `test/tour0-44.keys`, 2026-12-27, playtest 9 and 10. Cycles: SA-1 cycles a picture over the same recorded steps (`test/play.sh`; an unchanged
ROM varies by up to 0.5%). Fps: `test/fps.sh`, the mean of eight runs with the pad 0 to 7 frames later (in area 38 the pad's timing decides which way Mario goes: single runs differ by up to 6 fps there).
The aim was at most 3% more cycles and at most 1.0 fps less. "Walls to", "ground to": how far they have textures, in units.

| area | cycles pt9 | cycles pt10 | change | fps pt9 | fps pt10 | walls to | ground to |
|---|---|---|---|---|---|---|---|
| 0 bob | 438719 | 448705 | +2.3% | 24.8 | 24.2 | 300 | 1450 |
| 1 wf | 475273 | 455842 | -4.1% | 22.5 | 22.7 | 300 | 950 |
| 2 ccm | 500854 | 499983 | -0.2% | 24.1 | 23.4 | 1380 | 4000 |
| 3 bitdw | 281991 | 289701 | +2.7% | 30.0 | 30.0 | 600 | 2490 |
| 4 castle_grounds | 438208 | 407663 | -7.0% | 24.8 | 27.1 | 300 | 600 |
| 5 sl | 436057 | 447511 | +2.6% | 24.8 | 24.8 | 300 | 1200 |
| 6 jrb | 361083 | 370361 | +2.6% | 28.8 | 29.2 | 300 | 930 |
| 7 lll | 238797 | 245377 | +2.8% | 30.0 | 30.0 | 300 | 730 |
| 8 thi | 445868 | 422095 | -5.3% | 24.8 | 26.3 | 700 | 1600 |
| 9 wdw | 404515 | 405229 | +0.2% | 25.0 | 25.2 | 2000 | 4000 |
| 10 castle_courtyard | 428660 | 435116 | +1.5% | 24.4 | 23.4 | 1250 | 2600 |
| 11 bits | 267507 | 274079 | +2.5% | 30.0 | 30.0 | 2000 | 4000 |
| 12 castle_inside | 720998 | 655401 | -9.1% | 15.5 | 16.9 | 2000 | 4000 |
| 13 castle_inside2 | 966485 | 966520 | +0.0% | 8.8 | 10.2 | 2000 | 4000 |
| 14 castle_inside3 | 587794 | 528845 | -10.0% | 16.1 | 18.9 | 2000 | 4000 |
| 15 bbh | 383472 | 389239 | +1.5% | 27.2 | 27.3 | 300 | 800 |
| 16 hmc | 459173 | 468807 | +2.1% | 24.2 | 23.6 | 800 | 4000 |
| 17 ssl | 347173 | 356130 | +2.6% | 27.4 | 28.6 | 300 | 1690 |
| 18 ssl2 | 501370 | 515434 | +2.8% | 20.1 | 20.7 | 2000 | 4000 |
| 19 ssl3 | 343173 | 349987 | +2.0% | 27.6 | 28.3 | 2000 | 4000 |
| 20 ttm | 314551 | 305855 | -2.8% | 29.4 | 29.1 | 2000 | 4000 |
| 21 ttc | 603302 | 598775 | -0.8% | 16.2 | 16.4 | 1410 | 4000 |
| 22 rr | 294355 | 300025 | +1.9% | 30.0 | 30.0 | 300 | 950 |
| 23 ddd | 434947 | 351425 | -19.2% | 26.0 | 29.5 | 2000 | 4000 |
| 24 ddd2 | 323050 | 331325 | +2.6% | 30.0 | 30.0 | 300 | 830 |
| 25 bitfs | 339362 | 348657 | +2.7% | 27.2 | 26.9 | 300 | 4000 |
| 26 bowser_1 | 269099 | 276321 | +2.7% | 30.0 | 30.1 | 600 | 2380 |
| 27 bowser_2 | 275942 | 280567 | +1.7% | 30.0 | 30.0 | 300 | 1200 |
| 28 bowser_3 | 234049 | 230818 | -1.4% | 30.0 | 30.0 | 2000 | 4000 |
| 29 pss | 390937 | 401714 | +2.8% | 24.0 | 24.3 | 300 | 1060 |
| 30 totwc | 283720 | 277428 | -2.2% | 28.5 | 29.1 | 2000 | 4000 |
| 31 cotmc | 428176 | 440501 | +2.9% | 24.7 | 24.9 | 300 | 620 |
| 32 vcutm | 347022 | 351809 | +1.4% | 26.2 | 28.1 | 300 | 520 |
| 33 wmotr | 585948 | 475362 | -18.9% | 21.3 | 23.1 | 2000 | 4000 |
| 34 sa | 333188 | 301006 | -9.7% | 29.9 | 29.7 | 2000 | 4000 |
| 35 ccm2 | 310557 | 297700 | -4.1% | 28.3 | 28.2 | 900 | 1300 |
| 36 jrb2 | 437507 | 448450 | +2.5% | 23.4 | 25.0 | 300 | 4000 |
| 37 lll2 | 609682 | 614270 | +0.8% | 15.9 | 16.0 | 300 | 1610 |
| 38 sl2 | 551852 | 517719 | -6.2% | 21.6 | 21.4 | 700 | 900 |
| 39 thi2 | 345549 | 355452 | +2.9% | 29.5 | 28.7 | 300 | 700 |
| 40 thi3 | 483526 | 439252 | -9.2% | 22.6 | 22.6 | 0 | 0 |
| 41 ttm2 | 613721 | 603568 | -1.7% | 19.9 | 19.2 | 2000 | 4000 |
| 42 ttm3 | 280452 | 286239 | +2.1% | 28.7 | 28.9 | 820 | 4000 |
| 43 ttm4 | 338492 | 348321 | +2.9% | 28.9 | 28.7 | 300 | 4000 |
| 44 wdw2 | 742078 | 558503 | -24.7% | 14.9 | 19.7 | 2000 | 4000 |
| mean | 426627 | 414957 | -1.7% | 24.84 | 25.34 | | |

Accepted by the user on 2026-12-26: textures that end before 2000 units where the speed limit asks for it, and more sparkle than playtest 9 in a turn in Bob-omb Battlefield (0.24% of the pixels, was 0.05%), for sharp textures.

The means include Mario standing still at the end. Not tried on a real console.

## Building (WSL)
`./wsl build.sh TAG=-play` makes `build/game-play/sm64.sfc`. Other ROMs: `TAG=-script EXTRA=-DSCRIPT`, `TAG=-marks EXTRA=-DMARKS`,
`TEST=phys TAG=-one`, `TAG=-stack "EXTRA=-DMARKS -DSTACKS"`. A failed build leaves the old ROM in place: look at the exit code.

Drawing order: nothing is sorted on the console. `tools/build_world.c` finds from 67 points of each cell what has to be drawn before what, keeps all of it, cuts polygons
that go through water or through each other where that puts most pixels right (two rounds), and puts a border between cells at the water (`nolevel` in `tools/levels.txt`: not there).
`tools/lists.c` then takes, of all right orders, the one most like the neighbour's list, which also makes the lists smaller. `test/order.sh` puts Mario on 600 places of each area
and compares with a depth buffer: 0.26% of the pixels are painted by something further away (before: 0.89%).
What is in front of something that moves is painted after it; a tree that stands on it or before it waits too (`mark` in `sa1/actors.h`). The test counts trees as well: 0.22% of their points are cut off, 0.32% show through what is nearer.

The tests write to `/dev/shm` (memory), not to the disk. Tests: `test/view.sh` (PC reference), then `test/play.sh` (pictures the same as the PC's), `test/phys.sh ROM=phys-one` (23 input scripts, bit for bit),
`test/fx.sh` (arithmetic), `test/fps.sh` (speed), `test/stack.sh` (stack depth),
`test/fuzz.sh` (random views, console against PC; run `test/view.sh` again after it), `test/console.py` (screenshots of chosen pictures), `tools/reference.py` (how a view should look).
A tour that leaves its course or is stopped by a speech shows other scenes than before: `TAG=-tour "EXTRA=-DMARKS -DTOUR"` makes a ROM for measuring only, in which courses are not left and speeches close at once.
`test/fps.sh` says STUCK if the game stops: a hang once hid behind a good average.

## The ROM builder (RC0)
RC0 is playtest 14: `playtest/sm64-sa1-RC0.sfc`, SHA-1 `965b8df9bb8bb54627d495207a5d065c1267d2ba`.
`playtest/sm64-sa1-RC0-builder.html` makes that same file, byte for byte, from a Super Mario 64 (USA) ROM (.z64, .n64 or .v64). It is one file, works without a net connection, and sends nothing. The page looks like the console menu of foxhollen-3ds: choose, one bar, save. Cancel keeps the finished jobs until the page is closed; `?workers=N` sets the number of workers; `build/rc0/pace.py` sets the bar's pace from a measured run. Measured in Edge with 8 workers: 1:42; 3:26 while other programs kept the PC at 100% (before the speed-up: 6:15).

- **How:** the tools of this project do the work, not a patch: the Python ones in Pyodide (CPython as WebAssembly), the C ones compiled with Emscripten, spread over web workers. `build/rc0/web/jobs.py` lists the jobs and what each needs; `engine.js` hands them out; `worker.js` runs them; `page.html`, `page.js` are the page.
- **What is in it instead of long searches:** results that are ours: where polygons are cut (`told`), the drawing order (`seen`), what is seen from where (`lists`), sample rates and loop points (`made.json`, `loops.txt`), Mario's poses in the mirror, the order of equal shapes (`meshes.txt`).
- **Why it is fast:** loops that Python is slow at are C (`web/accel.c`, called from `web/fast.py`); the parsed sources stay in each worker from one job to the next (`fast.once`, `models.Models`); searches are not repeated: how large each song's samples may be, their quality and envelopes (`sound.json`: `s140.sh`, then `s161.sh`), the packer's codes (`lengths.bin`: `s146.sh`), Mario's folds and whole poses (`mario.json`, `poses.json`: `s154.sh`). `e4.py` and `e5.py` put all this into the copy of the tools that the page has; the tools in `tools/` are as they were.
- **A trap:** a worker does many jobs in one process, so what a tool changes in a shared module stays for the next one (`heads.py` did that to `screens.py`: a wrong ROM, but only with some numbers of workers). `Models()` puts the modules back; test changes with `SHUFFLE=x node web/node.mjs OUT WORKERS`, a random order, more than once.
- **What is not in it:** models, textures, collision, sounds, music, texts. `strip.py` takes them out of the decompilation's source and `refill.py` puts them back from the user's ROM; `delta.py` does the same for the compiled tools and the program. `audit.py` counts what is left: 4 vertices, 5 lines of collision, about 3,400 numbers in small tables (sound engine curves, where Bowser's flames go, letter widths, menu).
- **What is in it of the original:** compiled code and source text from the decompilation, and small tables (camera paths, names of levels and in the credits). Decide with that in mind whether to pass the page on. The ROMs themselves: never.
- **Kept equal to the PC on purpose:** Python 3.12 adds floats differently (`shim.py`); 32-bit sums in the PC's order; envelopes told apart by log; one byte of the title's head is set (`jobs.py`, head2). Lines for the other releases (JP, EU) stay in the source, only their models and collision go: some tools read them, and RC0 was made so (`ours.py`). Numbers go back in with the sign and base they had (`refill.py`): a -1 written as 0xFFFF changed Hazy Maze Cave.

Build it again: `build/rc0/s66.sh` (the source without data), `mkwasm.sh` (C tools), `pack.sh`, `html.sh`. Test: `s123.sh JOB...` (jobs on the PC against the files of a good run), `s53.sh` (all of them), `web/node.mjs` (the page's engine under Node; `RESUME=1` goes on), `edge.mjs` (the page itself in Edge), `cmp.py`. It is tied to RC0: a new version of the game needs new search results, program and SHA-1.

## A fault of the compiler
The pass `mos-copy-opt` reads a register that has just been overwritten when a wide copy overlaps itself. `tools/overlap.py` finds
this and stops the build. Remedies so far: `noinline` on `update_sliding_angle` and `vec3s_set`, statics in `main`. Other
programs made with this compiler, SaDoom for one, may have it too (not looked at).
