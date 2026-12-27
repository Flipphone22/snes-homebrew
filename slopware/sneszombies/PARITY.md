# Design and reference history

Reference: [Sean Cooper's original Newgrounds submission](https://www.newgrounds.com/portal/view/378950) and its [publisher-hosted Flash build](https://chat.kongregate.com/game_files/0000/0739/boxhead-2play-rooms.swf?kongregate_game_version=1362440964). The latter was inspected locally to resolve factual thresholds, capacities, upgrade flags, difficulty starts and room names. Research files stay under ignored build/reference and are not cartridge inputs. The factual table assets/upgrade_rules.json includes the reference hash. SNES implementations, layouts, art and audio were authored for this project.

The promotion describes 10 weapons, 18 rooms and 90-plus upgrades. The inspected build's explicit CUpgrades table contains **58 milestone entries**, ending at  x 125; this demake implements those entries. Durations are adjusted from the Flash build's 25 Hz rules for a 30 Hz SNES target. Damage, travel distances and placements are scaled to the smaller coordinate system.

| Prior downgrade | Change |
| --- | --- |
| 9 weapons, no charge packs | All 10 categories, owned pack detonation at  x 55 |
| Low invented thresholds, no upgrade tree | Reference thresholds and 58 functional milestones, with chart |
| Fixed five-second combo | Kill multiplier, shrinking timeout and brief multikill counter |
| Four room choices | 18 connected interpretations with paged minimaps |
| Fixed characters/settings | Four palettes, difficulty/speed/combat options and custom controls |
| No persistence | Checksummed battery SRAM for settings and records |
| One grenade throw strength | Hold/release throw strength and visible arc |
| Repeated rail damage on one enemy | Each piercing shot tracks its previous hits |
| Fast diagonal movement | Normalized player diagonals |
| Respawn far from scrolling survivor | Fallen partner returns near the survivor |
| Pause/game over advancing time | Simulation clock freezes |
| Scanning the map for armed explosives | Event queue for barrel/charge chains |
| C drawing loop for every zombie | Native batch renderer, compiled sprite stamps and FastROM execution |
| Blood stains displayed as black squares | Correct second terrain-row indexing, verified against source pixels |
| Low frame rate in early waves | Native actor/projectile/HUD/steering/pathfinding routines, cached collision and animation, partial map/composite uploads |
| Enemies stopped short of walls without attacking | Attack probe covers the movement/collision footprint |

Remaining adaptations: rooms share a 512 x 384 world size and use original layouts inspired by each room concept. Enemy AI/animation are simplified, co-op progression is shared, sprite fetching rotates whole actors when rows fill, and large crowds cause slowdown. There is no online leaderboard, soundtrack, imported Flash artwork or exact Flash physics. Saves store records/preferences, not mid-run states.

The project is now branded **SNES Zombies**. Reference-derived weapon progression remains, while wave pacing is deliberately redesigned: opening packs, paired reinforcement, growing concurrent crowds and overlapping wave transitions. Terrain blood has four accumulating densities with two patterns per density. A graphical HUD replaces most label text with icons and gauges. There is no feature-count banner on the title screen. Character names are Sarge, Scout, Doc and Rook. This is an independent homebrew adaptation, not a claim of exact Boxhead parity.
