# Current validation

Validated 2026-09-29 for release candidate packaging and credits, the simplified
ending card and clean backdrop, deep-core objective, optional travel stops,
shared fuel, replacement SFX and four underground regions. This replaces earlier
prototype validation; historical reports are in the external backup documented
in [INDEPENDENCE.md](INDEPENDENCE.md).

## ROMs

| File under build/ | Size | SNES checksum | SHA-256 |
| --- | --- | --- | --- |
| SNESDiggyGame.sfc | 256 KiB | A39C | `031ff27faa348d2fcf91d3cd37349d78e08764a41c6b692b6aae0fc1218d2473` |
| SNESDiggyGame-50xOre.sfc | 256 KiB | 0ACE | `46b15f8e45075c59b7d8e449eeae6962cf6860ccd8ecac46b50977f253686ad1` |

Both ROMs were rebuilt using the verified graphics generated from licensed packs.
The original cartridge and extracted directories were absent throughout the
build. Both checksum/vector/size checks pass. No compiler warnings were emitted
by the final build. ROM banks 4-5 contain the verified resident audio payload.

The SPC image includes the new synthesized SFX bank:
`1799fd972fab1ce9b18b30784e0be4de41f629a1124f7b56fa0ca7f5f67702f8`.
Music stays at gain 32 (16 in paused/rescue scenes), with effects at 64.

The current revision restores the earlier even ore spread: independently
selected two-tile deposits on eligible rows. The varied caves, connected rock
bands and larger chambers remain, along with the redesigned mineral core and
basalt plinth. Mining costs, prices, gates and the victory sequence are unchanged.
Packed graphics occupy 19,712 bytes (13,056-byte BG atlas and 4 KiB OBJ allocation).
The regular ROM has 114,540 bytes free overall and 1149 in the code bank;
the 50x ROM has 114,282 bytes free overall and 891 in the code bank.
The 512-byte art lookup resides at ROM bank 2, address $028000, followed by
four 512-byte regional world-tile lookups at $028200. The linker asserts their
addresses/sizes and the build checks the ROM bytes. This trades 2 KiB of spare
ROM for less work in the terrain loop and leaves more room in the code bank.
Both variants passed fresh extended gameplay and audio integration checks.
Two polish passes optimize UI panel filling, partial HUD clearing, unchanged HUD
transfers and per-row regional terrain lookups. Ore lookups use direct indexing
with exhaustive checks against the mineral table for all 256 possible tile IDs.
The shop highlights unaffordable prices and an empty pack, the HUD highlights a
full pack, and the crawler's treads animate only while moving. The small red
blocked-target corners, sprite colors, terrain art, economy and fuel rules remain.
Packed graphics and the SPC image are unchanged.

## Performance measurements

Measured on the preceding polish ROM, before the ending text/backdrop updates:
eight fixed fixtures over 179 video frames each. Average render
work fell 8-34%; tick rates remain capped at 30 Hz, with dense scenes still able
to run below that target. These are emulated CPU measurements, not console tests.

| Fixture | Before avg cycles | After avg cycles | Reduction | Ticks before / after |
| --- | ---: | ---: | ---: | ---: |
| starter moving | 20,741 | 16,998 | 18.1% | 88 / 90 |
| maximum stationary | 11,236 | 7,455 | 33.6% | 89 / 89 |
| maximum moving | 25,854 | 22,286 | 13.8% | 88 / 88 |
| maximum moving + 8 torches | 44,179 | 40,656 | 8.0% | 82 / 82 |
| maximum moving + 32 torches | 37,728 | 34,644 | 8.2% | 82 / 86 |
| maximum scrolling + 8 torches | 42,806 | 38,561 | 9.9% | 79 / 80 |
| maximum scrolling down + 8 torches | 44,024 | 37,714 | 14.3% | 74 / 76 |
| daylight edge scrolling | 22,183 | 18,551 | 16.4% | 87 / 87 |

All lighting reference comparisons and DMA/stack bounds passed. The gameplay
fixture records 24 HUD DMA transfers per 60 video frames, versus the previous
unconditional 90 at 30 game ticks. HUD redraw frames clear 512 bytes instead of
2,048; menu transitions still clear/upload the complete map. Evidence and exact
ROM/source bindings are under `build/polish/` and `build/lighting-profile-polish-*`.

## Ending presentation

The completed card uses three centered lines: THE END, THANKS FOR PLAYING and
START: TITLE SCREEN. Repeated completion lines are removed, the prompt uses
the secondary UI color, and BG1 is cleared after the recovery animation so the
surface terrain cannot appear behind the card. The animation still takes place
in the chamber; Start skips it, and a fresh Start press on the card returns to
title. The host and emulator checks cover these transitions and frozen physics.

## Release preparation

- Separate player and 50x test archives, each with a short guide, release notes,
  plain-text and linked credits, notices, a ROM identity manifest and SHA-256 checksums.
- Build reports now measure overall ROM usage and code-bank headroom, and bind
  generated graphics/lighting plus their conversion/build scripts.
- Gameplay receipts bind the exact ROM, test scripts, result and darkness screenshot.
  Packaging checks current game/audio inputs and successful host/gameplay/audio evidence.
- Release regression tests reject changed sources, missing packaged links and
  development executables; they verify deterministic ZIP bytes and preserve a
  previous archive if validation fails.
- Updated the audio harness for the core recovery animation: first Start skips
  to the ending card, second Start returns to title. Music stays in the victory
  scene on the card, returns to title, then enters gameplay on a second new game.

The release candidate remains pending human campaign/listening review and
real-console testing. The source workflow is documented in `RELEASING.md`;
the packaged entry point is the player guide.

The 2026-09-29 final pass regenerated all assets and rebuilt both ROMs using
`scripts/prepare_release.py`. The resulting ROM bytes match the 2026-09-27
ending revision exactly; gameplay, graphics and sound were not changed by the
credits/documentation pass. Current host, gameplay and audio checks were rerun.
Title, shop, build/pause menus, all four biomes, the blocked marker, core chamber
and ending screenshots were visually inspected. Creator names, source URLs and
notice references survive the UTF-8 plain-text credits conversion. The source
boundary check now covers the SPC engine's `.inc` files as well.

## Passed checks

- `python tests/run_tests.py`: regular and 50x host game tests, audio policy,
  every converted art pixel/palette, lighting compression/memory bounds, and
  the retired-content/build-boundary check.
- Shared-fuel tests cover one fuel per three damaging hits, partial charges
  across target changes/refills, blocked targets, cooldowns, refilling,
  core extraction, jet depletion and repeated taps, lamp drain, and escape actions
  with an empty tank. Shop checks cover full/max/owned purchases, all-ore
  sale totals and messages; station prompts and interactions share their reach.
- Campaign tests cover optional station activation with no cargo, one-time
  grants/recharge and return travel, selling the entire pack, and immediate
  deep-core victory with every station skipped and a full pack. Victory stops
  movement/machine actions in the same tick and resets correctly for a new game.
- Seeded world checks cover 32 seeds in each payout variant: deterministic maps,
  every mineral tier, depth limits and approximately **11.27% ore**.
- A separate 32-seed generation report checks diggable routes at each required
  drill grade to every station and the core, intact seams and distinct maps.
  Across those seeds, ore averages 11.27% (9.84% with the clustered veins),
  and 7.55% of ore cells have matching ore immediately above/below (93.83%
  with clustered veins). Tunnels average 14.40%. Host regressions require
  healthy overall ore density and guard against a return to long concentrated
  veins. These are static generation measures, not human pacing results.
  Evidence and a categorical before/after map plot: `build/generation/`.
- Regional checks cover 16 seeds: all 16 terrain variants occur at their intended
  depths; all eight chambers, seams, stations and the core remain present.
  Every variant preserves dirt/stone hardness and fuel cost. Packed graphics
  checks confirm all variants remain visually distinct after palette conversion.
- All 72 packed ore variants match their local dirt backing pixel-for-pixel
  outside the mineral silhouette, and preserve mineral colors across regions.
  Mesen verifies the hardware tilemap against each ore's world row in all four
  regions and at all three seams, with all 18 ores on both sides of each seam.
- Boulder pixels use only their region's four rock shades. Hardware tilemap
  checks cover boulders on both sides of all three biome seams.
- Host tests verify hit/break/blocked feedback, fuel protection, reset/pause,
  the chamber shell/platform and natural/skipped recovery. Mesen checks all
  three fracture sprites, debris, the blocked marker, the rising core,
  frozen player, natural completion and return to title.
- Menu rendering is kept out of the large inlined loop to avoid the SDK
  register-allocation failure seen when formatting shop amounts.
- Both Mesen ROM smoke runs pass. Controller-driven tests cover movement,
  mining, constructing/recovering equipment, shop/pause, empty-pack station activation,
  station travel, grant amount, immediate core recovery victory, and restart behavior.
- The optional station activation prompt is checked in hardware VRAM. The
  victory screenshot was inspected for the updated deep-core ending.
- Hardware checks cover native boot, APU handshake, stacks, DMA blanking, targeting
  OAM alignment, full darkness on all 18 ores, independent light sources and
  safe long falls. The normal surface sample advances about 30 game ticks per
  60 video frames.

Smoke evidence: `build/mesen_result.txt`, `build/mesen-50xOre/mesen_result.txt`.
Screenshots include `station_ready.png`, `station_online.png`, `victory.png`,
`title.png`, `surface.png` and `region_upper.png`, `region_shale.png`,
`region_crystal.png`, `region_basalt.png` in those directories. All four regular
ROM region screenshots and all three `ore_boundary_*.png` seam fixtures were
visually inspected. Current presentation screenshots include `core_chamber.png`,
`core_recovery_early.png`, `core_recovery_late.png`, `mining_cracks_64.png`,
`mining_cracks_66.png`, `mining_cracks_68.png` and `mining_blocked.png`.

## Gameplay audio

The audio integration runner checks depth changes, overlapping track contexts,
held drill/jet priority, scene ducking, station travel, rescue, core victory,
replay, queue errors, clock continuity and SPC stack/timing guards. Current-ROM
run provenance and command traces are under `build/game-audio-runs/`.
The latest passing run for each variant is selected by
`build/latest-game-audio-regular.txt` and `build/latest-game-audio-ore50x.txt`.
Those pointers identify the exact current-ROM runs; both also passed actual SPC
host-command replay rendering. Captures have not had a human listening review.

## Replacement sound effects

The 13 sound designs share six grains totaling 576 BRR bytes, generated by
`audio/tools/sfx_data.py` with Gaussian pre-emphasis. Music gain remains 32 and
SFX gain 64. The new SPC payload leaves 491 bytes before its protected software
stack. Both ROMs remain 256 KiB.

`audio/depth_test.py --sfx` passed with 91 starts, 23 steals, 1,318 ramp changes,
one merged duplicate, the expected priority rejection, and one watchdog expiry.
The maximum timer read and queued tick count were both four, with no lost base
ticks or damaged stack guards. Evidence:
`audio/build/depth-runs/74f9a4ccbb85449cbc704853de9dd753/`.

`audio/tools/audition_sfx.py` rendered all 13 effects through the actual SPC700
and DSP. Every effect was audible by the signal threshold, unclipped, and
released to silence. Individual WAVs, the listening reel and its engine-bound
report are in `audio/build/sfx-previews/`. This verifies signal behavior; sound
preferences still need listening review.

## Scope and limits

Emulator scenarios use position/equipment fixtures to reach deep areas. These
are execution and regression checks, not a continuous real-time campaign
playthrough, exhaustive seed search, balance study or real-console test.
The full campaign is also exercised through the portable rules tests.
Fuel/economy measurements and campaign-model timing estimates are recorded in
[BALANCE.md](BALANCE.md); its assumptions are separate from ROM regression tests.
Current effects use project-authored synthesized grains and pitch/volume
sequences. Native previews are available; no human listening approval is claimed. The content-boundary check is not legal or clean-room certification.

No cartridge save system was added. Emulator save states work, but save states from earlier ROMs are not compatible with the changed game
state layout. Start a new game with these ROMs.
