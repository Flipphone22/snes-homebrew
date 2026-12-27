# SNES Diggy Game

Dig for ore, upgrade your drill and recover the core deep beneath the surface.
This is a release candidate for the SNES, with a different mine each new game.

## Start playing

Open `SNESDiggyGame.sfc` in your SNES emulator. Allow several seconds for the
music to load, press Start, and wait for the mine to generate.

**There is no built-in saving.** Use your emulator's save states before closing
the game. Keep the same ROM when resuming; states from other builds may not work.

## Controls

| Button | Action |
| --- | --- |
| Left / Right | Walk |
| B | Jump; hold to fly with the Jet Booster |
| Y + direction | Mine; hold to keep drilling |
| Y alone | Mine ahead |
| Up / Down | Use ladders and elevators |
| Up at the shop or a station | Interact |
| X | Build menu |
| L / R | Select ladder, torch or elevator |
| A | Place equipment or confirm a menu choice |
| B in a menu | Cancel |
| Start | Pause, retreat or view controls |

## Your first trip

Mine nearby ore, return to the surface shop on the right, and press Up without
holding Y. Choose **SELL ORE**, refill your fuel, then buy upgrades and supplies.
The drill, jet and lamp share fuel. An empty tank stops drilling and flying;
walking, jumping, ladders and travel stations still work. Placed torches stay lit.

Use ladders to keep a route back. Later, the Jet Booster lets you fly while B is
held. Optional underground stations award fuel and credits when activated and
provide a shortcut to the surface. You do not have to activate every station.

A full pack keeps the more valuable ore. Falls are safe, but falling boulders
can trigger a rescue. If stuck, pause and choose **RETREAT TO SURFACE**. You keep
money and upgrades; your ore stays below in a pack you can recover.

Stronger drills open deeper rock layers. Your goal is the **core at depth 612**.
Mine it to finish the expedition immediately.

## About this build

The game uses NTSC timing and a 256 KiB ROM. Automated testing uses Mesen 2;
real-console compatibility and a full human campaign playthrough remain to be
checked. See [release notes](RELEASE_NOTES.md) for the current scope.

Art, music and code acknowledgements are in [CREDITS.txt](CREDITS.txt), with a
linked version in [CREDITS.md](CREDITS.md).
Keep the credits and `licenses/` directory with copies of the game.
