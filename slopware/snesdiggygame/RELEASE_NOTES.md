# SNES Diggy Game release candidate

Prepared 2026-09-29. This is a candidate for playtesting, not a final 1.0 release.

## Included

- A seeded mine with four underground regions, varied caves and evenly scattered ore.
- Drill, fuel, cargo and equipment upgrades; optional travel stations.
- Biome-matched ore and boulders, mining cracks and debris.
- Small red corner brackets for blocked mining, keeping the target visible.
- A distinct core chamber and animated recovery ending at depth 612.
- A simple, centered ending card: THE END, THANKS FOR PLAYING and the title-screen prompt.
- Four music tracks and synthesized gameplay effects.
- Faster terrain and HUD drawing, with unchanged HUD transfers skipped.
- Clearer shop affordability, full-cargo highlighting and idle tread behavior.
- Player controls, plain-text and linked credits, license notices and file checksums.

The main release archive contains the regular game only. The separate
`SNESDiggyGame-test.zip` contains the **50X ORE TEST** build: ore sells for 50 times
its regular value and the player starts with $1,000,000. It is intended for
quick testing, not normal progression.

## Known limitations

- No cartridge saving. Emulator save states require the matching ROM build.
- NTSC timing; PAL behavior and real SNES/flash-cartridge operation are unverified.
- Automated campaign timings are estimates, not a promise of play length.
- Emulator checks use fixtures for deep areas, rather than a continuous human
  playthrough. A complete normal-economy run is still needed before final release.

## Reporting a problem

Include the ROM's SHA-256 from `RELEASE.json`, emulator/version, what happened,
and steps to reproduce it. A screenshot or save state from that same ROM helps
with terrain or progression problems.
