# Gameplay integration

The regular and 50xOre game ROMs now use the same SPC engine and pre-emphasized
soundtrack as the audio laboratory. `python python/build.py` rebuilds the
source arrangements, BRR samples, engine, and both 256 KiB game ROMs. The
`--skip-assets` option skips graphics conversion only; audio is still rebuilt.
The game compiles `audio/host/audio.c` without laboratory hooks or debug UI.
Standalone laboratory ROMs remain available through `audio/build.py`.

`src/game_audio.c` sends intents from the main loop after `game_tick()` and
services acknowledgements using the monotonic NMI frame clock. It never waits
for a runtime acknowledgement. Failed control enqueues retry, expendable SFX
leave room for controls, and a recovered late acknowledgement forces a complete
scene/gain/depth/machine resynchronization. A dead SPC does not block gameplay.

| Gameplay state | Audio behavior |
| --- | --- |
| Playing | Current player row (`g.y >> 4`), music gain 32 |
| Title and shop | Surface music (My Street), gain 32 |
| Pause, controls, build menu | Keep current depth music running at gain 16; machines off |
| Death/rescue | Current depth music at gain 16; machines off; respawn returns to surface |
| Victory | Continue the depth soundtrack, gain 32; machines off; Start returns to title music |

Gameplay music gain is half the original integration level (about -6 dB).
SFX gain remains 64, including drill and jet loops.

Music proceeds My Street → 7basement → devhell1 → devhell2, with authored
transition bands at rows 96–143, 276–323, and 456–503. Ascending reverses the
transitions. Station travel and rescue use the new player position immediately, even
when the deepest-ever statistic remains unchanged. SPC transitions are gradual;
setting a new depth does not instantly replace all six music voices.

Powered drilling requests its loop while Y targets a solid tile, including an
unbreakable obstacle. Holding B with the Jet Booster requests the jet loop.
These flags originate in the actual gameplay action branches. Jet takes
precedence when both are active; releasing it restores held drilling. State
changes are sent immediately, and held state refreshes every 30 video frames.
Every non-play scene turns off machine loops. Normal jumping has a short SFX.

Eleven transient effects and two machine loops use compact project-authored
BRR grains with shaped pitch/volume sequences. Hit, break, purchase, shop,
ore, rescue, jump and core cues use IDs 0..7; equipment, blocked actions and
station travel use IDs 10..12. IDs 8/9 belong to machine state only. Repeated
powered-drill event 14 is represented by its held loop. All transient priorities
remain 4, allowing equal-priority replacement and machine resumption.
See [SFX.md](SFX.md) for the sound designs, API and native WAV previews.

The 62,181-byte upload occupies ROM banks `$04:8000` and `$05:8000`.
Graphics remain in bank 1 and lighting in bank 3; bank 2 is reserved. Boot
uploads the full payload while forced blank is enabled, so the initial black
screen lasts several seconds. Runtime commands use only the four APU ports.
Each game build verifies embedded payload bytes and writes a matching
`build/SNESDiggyGame[-50xOre]-build.json` with source and binary hashes.

## Verification

```powershell
C:\Python310\python.exe tests/run_tests.py
C:\Python310\python.exe scripts/run_mesen.py --mesen ~/Downloads/Mesen_2.1.0_Windows/Mesen.exe
C:\Python310\python.exe scripts/run_mesen.py --mesen ~/Downloads/Mesen_2.1.0_Windows/Mesen.exe --variant ore50x
C:\Python310\python.exe scripts/test_game_audio.py
C:\Python310\python.exe scripts/test_game_audio.py --variant ore50x
```

The audio scenario runs the actual game ROM, uses position/equipment fixtures
to reach depth bands, and drives real controller input for machines, menus,
station travel, retreat, victory, and replay. It checks live SPC state, timers, stack
guards, DMA blanking, queue health, and concurrent sound activity. Each run has
a unique directory under `build/game-audio-runs/`, binary hashes, a command
trace, and `transition.wav`, rendered by executing the SPC with that trace.
`build/latest-game-audio-{regular,ore50x}.txt` points to the latest passing run.
Captures remain unlistened; automated checks establish execution correctness,
not artistic acceptance.
