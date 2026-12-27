# Current dual-cartridge validation

Canonical output: `build/SNESCollection.sfc`. The compatibility alias `build/SNESZombies.sfc` contains the same dual cartridge. Final publication requires `tools/verify_collection.py --publish`; receipts are bound to source hashes and exact ROM hashes.

The horde release has SHA256 `7415bb7ca39bad8005eb6a8b82086c2bc89b7deaea61de224453c02ec7679c10`. The cartridge still declares
ROM only (`$00` cartridge type, `$00` SRAM size). The optional C storage probe
preserves existing saves when storage is supplied and suppresses later storage
writes when it is absent. Both cases pass on the current dual ROM.

The former **96-zombie limit is removed**. There are 96 simulation entities,
each holding one to four real bodies, for up to 384 simultaneous zombies.
Each body has its own HP, footprint and kill credit. Intact formations share
steering and one static 32x32 sprite. Injured formations render only surviving
members; splitting preserves positions and HP and cannot consume all remaining
entity headroom. Late rounds replenish the reserve when its quota is spent,
and rounds continue replenishing at displayed round 255.

Both standalone and collection pass 567 complete native pack-update fixtures,
including 384-body motion, contact, bullets, rail identity, independent member
HP, explosions and reservations. Each also matches an independent C reference
on every Game, member-HP and reservation byte for 1,800 consecutive natural-spawn
updates. That workload starts empty and reaches 147 bodies at about 30.00
simulation updates/s and 29.34 displayed FPS. It is not a 384-body firing benchmark.
Hardware-sprite output tests verify 384 live bodies, 196 submitted packed bodies (130 fully inside the playfield),
383 bodies after one member is removed, no ghost intact sprite, and the 128-entry
OAM bound. Screenshots and receipts are under `build/horde-present` and
`build/horde-growth`.

The allocator leaves **1,907 bytes after fixed reservations**. Diggy constants
use a 2,816-byte arena (2,668 bytes populated); compressed code uses a 4,318-byte
tail inside a 4,608-byte reservation. These launch-time layout changes add no
per-update decompression. Both games remain in one 512 KiB LoROM.

## Testing checklist

| Reported issue | Implemented behavior and validation |
| --- | --- |
| Barrel/claymore screen shake | Eight-tick, small camera shake, clamped to world bounds; the HUD does not shake. Native full-update fixtures check the shake timer. |
| Co-op subtitle | Removed SURVIVE TOGETHER; final ROM string check. |
| Upgrade footer | Removed 58 MILESTONES - MAX X125; final ROM string check. |
| Excessive ramp | Smaller opening quota/cap, gradual reinforcements, timed and crowd-threshold rolling rounds. Host and native tests cover quotas and transitions. |
| Devil friendly fire | Fireballs stop at and damage other zombies, excluding their shooter. Native fixed-point and full-update tests cover the collision. |
| Grenade fuse | Three landings, slowing velocity, wall bounce, ground settling and an additional fuse; no immediate enemy-contact explosion. Fifty consecutive native grenade updates match portable rules. |
| Devil health | Initial devils have 20 HP: two base 10-damage rockets. Health scales later. |
| Visible pop-in | Eight real map entrances; spawn candidates inside the camera margin are rejected. All 18 maps are checked from four camera corners. |
| Rounds stall on stragglers | Advance at 75 seconds, or after 20 seconds with reinforcements exhausted and a quarter-quota crowd remaining. |
| Actors cannot reach props | Both types attack walls/barrels along their route, including through a blocked crowd. Native prefilter avoids unnecessary C callbacks. |
| No difficulty scaling | Enemy health, contact/projectile damage and pursuit speed increase with rounds. |
| Rocket spam | Base/fast/rapid delays of 14/10/8 normal-speed ticks. |
| Numeric/duplicated health | One continuous eight-segment gauge, four top and four bottom; top row drains first, from left to right, followed by the bottom row. Actual PPU pixel tests check the two rows. |
| Devils in opening round | Unlock requires both displayed wave >=6 and run round >=6. Native tests invoke actual new-run setup at all four difficulties and check the opening round. |
| Restricted devil aim | Fixed 8.8-point velocity at arbitrary angles, not a four/eight-direction selector. Twelve launch vectors and moving-target samples verify no homing. |

The cartridge laundry test compares **1,037 complete native updates** with the portable game on every Game byte. Additional tests cover 872 native enemy fixtures, 46 projectile fixtures, 192 projectile allocations, 600 crowd updates, eight-second automatic revival, manual claymore placement/detonation, empty-weapon skipping, damaged wall VRAM, weapon graphics/audio, SRAM, transparency and the compositor. Host simulation covers 72,000 ticks. Branch audits check native code and the selector/decoder.

The dual boot test selects both games, checks their code restoration, and reads **all 62,181 SPC payload bytes before execution** to verify byte-exact decompression. Diggy lighting tests independently reconstruct the 1,024-word light map, check transfer blanking/stack bounds, and reject audio decompression during gameplay.

## Performance methodology

Measurements use emulated SNES master clocks, not the emulator host's FPS overlay. Displayed frames and simulation updates are reported separately. Zombies combat fixtures run exactly 480 updates with two players, friendly fire, upgraded weapons and 96 initial actors. Stationary and moving cases allow ordinary deaths; the stress cases refill enemy HP every update and assert all 96 remain alive. All six collection scenarios must match standalone final Game state hashes and the portable C result.

The optimization baseline is `build/pre-sweep/SNESZombies.sfc`, SHA256 `4203822182abe4f6f7db2c7c5857f28ccf0ed1cacac33966b352bdc790a3ab13`, with the same laundry-list gameplay rules in the measured scenarios. The current native blocked-prop prefilter preserves those states while eliminating unnecessary C callbacks. The old 15/12 FPS figures from different game rules are not used as a comparison.

The stress fixture is intentionally harsher than ordinary combat. Rocket/rail rendering remains below 30 FPS; this release does not claim a locked 30 displayed FPS. Normal speed targets 30 simulation updates per second, with catch-up and explicit resynchronization counters recorded in each receipt.

## Cartridge budget

The ROM is exactly 524,288 bytes, NTSC FastROM LoROM. The layout leaves 1,907 bytes after fixed reservations. Diggy code is decompressed once into WRAM. Its SPC payload occupies 51,132 ROM bytes, saving 11,049 bytes through page compression and implicit zero padding. Zombies gameplay code is not replaced to make room. The selector uses a launch-selected indirect NMI target without saving registers or branching on the selected game on every interrupt.

The accepted compiler used for this build is recorded in the build report; the slower experimental native C worker is excluded. Lead-owned compiler/SDK paths are read-only. Physical SNES hardware has not been tested.

An earlier optimization keeps enemy simulation and steering in the same
FastROM bank and uses direct calls between them. The verifier checks that
placement before publication. All-pack frames also bypass the empty ordinary
compositor/batch pass. `native/horde-performance-validation.json` records the
before/after combat comparisons and focused packed-render phase profile;
`tests/profile_horde_render.py` reproduces the latter against the preserved
baseline or current candidate. It measures that phase, not whole-frame FPS.
All six initial Game images and final Game hashes match the previous horde build.

Crowd movement now reuses the actor pointer already loaded by its caller.
Ordinary movement that remains inside one 16-pixel tile republishes coordinates
without reconstructing the old tile index. Bounds/clearance queries, axis fallback
order and timestamps remain unchanged. `native/crowd-performance-validation.json`
records the comparisons with commit `f5af45a`; all six combat initial/final Game
images match, and both natural-growth replays compare 1,800 complete updates.

The crowd clearance scan now keeps the row start in the Y register and advances
it by 32 cells. This removes repeated subtraction of the scanned row width,
without changing the queried cells or their order. It adds no data storage.
`native/crowd-scan-performance-validation.json` compares the playable dual ROM
with commit `d4dcfbc`; all six combat initial/final Game images match, alongside
the complete native collision and horde reference checks.

The simulation-to-crowd handoff now reuses its supplied actor pointer. Cached
blocker checks retain their table offset in Y and read the adjacent HP/type
fields as one word. An unused byte load was removed from uncached scans.
These changes add no RAM and preserve all clearance and packed-body rules.
`native/crowd-entry-performance-validation.json` compares the playable dual ROM
with commit `2e0fec2`, including the focused movement profile and all six
combat initial/final Game images.

The focused stress profile measures 5.2% fewer master clocks in crowd movement
across the same 24,196 calls. Relative to `2e0fec2`, natural horde presentation
improves from 29.14 to 29.34 FPS and immortal Uzi/shotgun from 22.60 to 23.05 FPS.
Immortal rocket/rail simulation improves from 29.01 to 29.42 updates/s, with
resynchronizations falling from two to one. Its displayed rate falls slightly,
from 13.36 to 13.24 FPS, as more updates run in catch-up frames. This is a
simulation-cadence improvement in that workload, not a display-rate improvement.

## Final measurements

These are displayed FPS / simulation updates per second for the published dual cartridge. Each row completes 480 updates. Normal-speed combat starts with 96 actors; ordinary actors can die and reinforcement rules remain active.

| Scenario | Uzi + shotgun | Rocket + rail |
| --- | --- | --- |
| Stationary combat | 26.52 / 29.95 | 27.73 / 29.98 |
| Moving combat | 26.31 / 29.93 | 27.53 / 29.96 |
| 96 permanently surviving enemies | 23.05 / 29.90 | 13.24 / 29.42 |

All ordinary combat fixtures record zero scheduler resynchronizations. The
immortal rocket/rail stress fixture records 1. Pack support adds dispatch
and rendering overhead: the previous 96-only release measured 24.37 / 29.92
and 14.94 / 29.87 in the two immortal stress cases. The first pack release
measured 21.29 / 29.88 and 11.90 / 29.00. The bank/call and rendering optimization improves those rates
to the figures above while preserving every combat final-state hash.
Despite this improvement, stress performance remains below the older 96-only
release; this build does not claim locked 30 displayed FPS. The natural horde
workload described above sustains the intended simulation cadence. Every dual
combat case still matches the standalone Game state and its portable reference.

The release also retains the top-left-to-bottom-right health gauge, scaled
knockback, opening devil restrictions and the earlier gameplay fixes. The slow
experimental C worker remains excluded. Physical SNES hardware is not tested.

Diggy completes the following simulation updates per 179 video frames. These are fixed-duration lighting workloads, including scrolling, rather than the fixed-update Zombies replays. All original per-case minimum budgets, independent lighting references and transfer checks pass.

| Diggy fixture | Original standalone | Dual cartridge |
| --- | --- | --- |
| starter moving | 90 | 89 |
| maximum stationary | 89 | 90 |
| maximum moving | 88 | 89 |
| maximum moving + 8 torches | 82 | 84 |
| maximum moving + 32 torches | 86 | 87 |
| maximum scrolling + 8 torches | 80 | 81 |
| maximum scrolling down + 8 torches | 76 | 79 |
| daylight edge scrolling | 88 | 88 |

The comparison gate allows at most one tick of difference per Diggy fixture and at most 2% greater average renderer CPU cycles. Every case passes. SPC decoding occurs only during launch.

Published ROM SHA256: `7415bb7ca39bad8005eb6a8b82086c2bc89b7deaea61de224453c02ec7679c10`. Checksum: `0xc906`. Accepted compiler: `985223d64c74`, `toolchain-v116`.
