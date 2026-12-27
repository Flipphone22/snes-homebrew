# SNES Zombies + SNES Diggy Game

This folder has the sources of SNES Zombies and of the cartridge with both games, and no ROMs. The build makes `build/multicart/SNESCollection.sfc`. SNES Diggy Game on its own is in [../snesdiggygame](../snesdiggygame). Both games share a **512 KiB NTSC FastROM LoROM**, with a ROM-only header that declares **no SRAM or battery**. Reset returns to the startup selector; Up/Down selects a game and A/Start launches it.

SNES Zombies is an independently implemented arena survival game with original art and synthesized sound. Choose Solo or Co-op, one of 18 scrolling 512 x 384 rooms, and BLUE, ORANGE, GREEN or PURPLE player colors. The character preview appears beside each player row. Translucent menus show the selected room behind them. Settings and records last for the session; they also persist across resets if the emulator or cartridge independently provides writable save storage. The startup probe preserves existing saves and disables later storage writes when no SRAM is present.

| Default controls | Action |
| --- | --- |
| D-pad | Move and face |
| Y | Fire / place / remote detonate |
| Hold then release Y with grenades | Charge and throw |
| B | Lock facing / strafe |
| R or X / L | Next / previous usable weapon, skipping empty ammunition |
| A beside a fallen partner | Assist revival |
| Start | Pause / resume |
| Select while paused | Return to title |

Fallen co-op players also revive automatically after eight seconds while their partner survives. Remote charges detonate on the next use; changing weapons and returning arms another placement. Walls show damage through four visual stages. Blood accumulates through four persistent densities. Each gun has distinct projectiles and synthesized firing sounds.

The weapon progression is Pistol, Uzi, Shotgun, Barrels, Grenades, Fake Walls, Claymores, Rocket Launcher, Charge Packs and Railgun. The combo ticker unlocks weapon upgrades throughout the run. The upgrade screen omits the old milestone-count footer. The title motto is "Fight the Army of the Dead."

## Current gameplay tuning

- Explosions from barrels and claymores shake the arena camera; the HUD stays stationary.
- Grenades bounce, lose speed, settle, then wait before exploding. Enemy contact does not immediately detonate them.
- Only devils shoot. They aim at any angle, with a fixed launch trajectory. Shots hit other zombies and stop on terrain; they do not home.
- Every new run has five devil-free rounds, including higher difficulty starts. Devils begin at 20 HP, equivalent to two base rockets before later scaling.
- Reinforcements enter through eight physical map gates outside the camera margin. Each body has its own collision footprint, HP and kill credit. Up to four bodies share a steering entity; intact packs use one 32x32 sprite and injured packs draw only their surviving bodies.
- Solo round one has a quota of 12 and a crowd cap of 10; Co-op has 18 and 12. Quotas grow by four per round before the Co-op multiplier; crowd caps grow by two, reaching up to **384 active bodies** across 96 simulation entities. The former 96-zombie limit is removed.
- Once the crowd cap exceeds 96, spending the initial quota replenishes an offscreen reserve, keeping reinforcements coming. Packs retain entity headroom instead of dissolving until the pool is full. Rounds continue supplying enemies even after the displayed round reaches 255.
- Rounds advance after 75 seconds or, after 20 seconds, when reinforcements are exhausted and only a quarter-quota of enemies remain. Surviving stragglers can carry into the next round.
- Enemy health, contact damage, projectile damage and movement speed increase with rounds. Crowded actors can damage blocking walls/barrels rather than waiting forever behind another zombie.
- Knockback is full strength through round 9, then 87.5%, 75%, 62.5% and 50% at rounds 10, 20, 30 and 40.
- Rocket firing delays are 14, 10 and 8 normal-speed ticks for base, fast and rapid upgrades.
- Player health is one eight-segment gauge arranged as four segments above four more. The top row drains first, from left to right, followed by the bottom row. There is no duplicate gauge or numeric health counter.

## Cartridge and build

Diggy's code and SPC payload are decompressed once at launch. Its 62,181-byte SPC image occupies 51,132 ROM bytes, saving 11,049 bytes. Gameplay never decompresses audio. Zombies' resident code remains intact. Detailed byte budgets and checksums are recorded in `build/build-report.json`.

A natural-spawn cartridge replay reaches 147 bodies at about 30 simulation updates/s and 28 displayed FPS. Renderer checks verify 384 bodies in the world and 196 submitted packed bodies, including 130 fully inside the playfield. Heavy rocket/rail stress remains slower; see [VALIDATION.md](VALIDATION.md).

The production engine retains its established native assembly and legacy C ABI. The slower experimental native C worker is not shipped. Build tools read `toolchains/CURRENT-ACCEPTED.txt` (or `SNES_TOOLCHAIN`) and use only the accepted compiler binaries under WSL Ubuntu, with a local SDK copy. The lead-owned toolchain and SDK remain read-only.

The experiment with an all-C engine is not included.

This does not build from this repository alone: the 65816 compiler is a modified llvm-mos that is not public, and `toolchains/` (its SDK files and `CURRENT-ACCEPTED.txt`, which says where it is) is left out. Scripts that run Mesen take its path from `MESEN`.

```powershell
python tools/build_collection.py
python tools/audit_optimized.py
# Run the current host/native/emulator and performance suites before publishing.
python tools/verify_collection.py --publish
```

See [VALIDATION.md](VALIDATION.md) for measurements and limits, and [CREDITS.md](CREDITS.md) for attribution. Physical SNES testing has not been performed. The canonical ROM is published only after the current source and cartridge receipts pass verification.
