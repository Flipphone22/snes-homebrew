# Independent campaign and content pass

Implemented 2026-09-25. The game remains **SNES Diggy Game**, with a simple title
screen, a tracked digging machine, and the existing SNES controls. It now has
its own deep-core expedition. The 2026-09-26 revision removes the interim
survey checklist and return-to-shop ending.

## Expedition

Recover the core at row 612, column 8 to win immediately. All four travel
stations are optional; Up activates a stop, refills fuel and awards its one-time
grant (120, 420, 900 or 1,800 credits at rows 88, 232, 376 or 520). A second Up
returns to the surface; the surface terminal returns to the last stop used.
There are no sample requests or protected cargo. All ore can be sold.

## Replaced content

- All 18 ore names/data entries, sale values, hardness and depth bands were
  authored for this campaign using real mineral names.
- Shop prices, upgrade increments and starting resources were redesigned.
  A normal expedition starts with 24 credits, eight pack slots, three ladders,
  two torches and 160 units of fuel.
- World generation places small, evenly spread mineral deposits, coherent harder-rock
  bands and irregular shafts/galleries/pockets, plus four regional rock treatments
  and eight larger chambers with seeded positions, sizes and shapes. Optional travel stops support resupply.
- Drill gates are at rows 176, 336 and 496. Station placement, supplies and
  endgame positioning are defined by this expedition.
- The large diamond objective and ending were replaced by a luminous mineral
  core adapted from the licensed art pack, housed in a vaulted chamber
  with a continuous basalt plinth, torches and a brief recovery animation.
  Recovering it wins on site before the animation plays.
- The cartridge decoder and legacy sequencer were removed. `python/build_assets.py`
  builds directly from licensed source PNGs plus code-native UI glyphs. It does
  not read or regenerate another game's cartridge, Lua, maps, sprites or sounds.
- ROM output names are `SNESDiggyGame.sfc` and `SNESDiggyGame-50xOre.sfc`.

## Removed material and provenance

The earlier prototype studied Micro Dig Deep. Its cartridge, extracted code,
graphics/audio, comparison imagery, legacy audio binaries, balance study and
old game builds have been moved outside this project into a local backup:

`~\snesdiggame\_archive\before-independent-20260925-213644`

The backup is not a build input or part of a release package. Existing Git
history was not rewritten. The working directory's historical name does not
identify a runtime dependency. This pass does not claim a clean-room development
history or exclusive ownership of generic digging mechanics.

Existing C movement/collision, construction, lighting and SNES integration are
retained. The MIT hardware foundation, licensed CC0 art/music and separately
licensed development libraries keep their credits and terms. Independence from
the prototype does not mean dependency-free or that third-party art/music is
exclusive to this game. See [CREDITS.md](CREDITS.md).

## Verification

`tests/run_tests.py` covers both payout variants, deterministic ore generation,
all-ore sales, optional stations, one-time grants, immediate deep-core victory
without any stations, full-pack recovery and new-game reset, alongside the
existing controls, mining, building, lighting and audio policy checks.

`scripts/verify_independence.py` checks the working-tree content/build boundary
and emits source hashes. `scripts/run_mesen.py` exercises the compiled ROM,
including actual controller-driven station activation and immediate core victory.
`scripts/package_release.py` creates a ROM/credits distribution without legacy
files, source archives, emulator binaries or development caches. See
[VALIDATION.md](VALIDATION.md) for the completed checks and their limits.
