# Reusable host API and game hookup

Include `audio/host/audio.h` and compile `audio/host/audio.c` into the SNES host.
The standalone ROM already uses this exact transport and `audio/engine/` player.
No gameplay, renderer, world or lighting structures are dependencies.

Call `audio_boot()` once during startup. It performs the bounded IPL upload,
initializes the SPC state and returns 1 on readiness, 0 on failure. Boot may
block; runtime commands do not. The payload contains explicit BSS initialization
and crosses cartridge banks using `AudioRom { bank, offset }`, not an ordinary
near pointer. The default laboratory payload placement is `$01:FF80`.
The game sets `AUDIO_ROM_BANK=4` and `AUDIO_ROM_OFFSET=0x8000` when compiling
the transport. Both macros must match the linker/asset placement.
Entry and upload length come from the generated `payload.h`.

After boot, enqueue intent and call `audio_service(frame)` regularly from one
host execution context, normally once per video frame. Use a wrapping 16-bit
monotonic frame clock. Do not call the nonreentrant queue/service code from both
main and NMI. The reusable code does no drawing, input polling or CPU stress.

```c
if (audio_boot()) {
    audio_set_scene(AUDIO_SCENE_WORLD);
    audio_set_depth(6);                 /* absolute world/HUD row */
}
/* In the regular host update, with values supplied by the eventual game: */
audio_service(frame);
```

`audio_enqueue(op,a,b)`, `audio_set_depth(row)`, `audio_set_scene(scene)`,
`audio_machine_state(flags)` and `audio_query(selector,index)` return queue
acceptance. They do not wait for, or return, SPC command acceptance. A full
16-entry unsent queue rejects new entries and increments `audio_overflow`.
One additional command can be in flight. `audio_queued` counts unsent entries.
`audio_idle()` returns 1 only when ready with neither queued work nor an
outstanding ACK. It is a nonblocking observation, useful for self-test completion.
Consecutive unsent depth requests replace the last depth target and increment
`audio_coalesced`; an intervening event or in-flight command is never replaced.

After service observes an ACK, `audio_completed` increments and `audio_status`
holds that command's result: 0 OK, 1 unknown opcode, 2 invalid argument/state,
3 SFX priority rejection. These counters wrap at 256. Read status after each
service call if individual command results matter. An SPC command error does
not disable subsequent valid commands. The host publishes at most one new
command per service call and never spins on a runtime ACK.

## Commands

The public constants in `protocol.h` are authoritative. Unused argument bytes
should be zero. The selected music IDs are 0 My Street, 1 7basement, 2 devhell1,
3 devhell2.

| Opcode | Arguments and effect |
| --- | --- |
| 1 PING | No arguments; restores heartbeat/version ports after a query |
| 2 PLAY_FIXTURE | `a=0`; starts the six-slot diagnostic chord |
| 3 STOP_MUSIC | Stops six music voices and cancels depth control; preserves effects/machines |
| 4 STOP_ALL | Stops music and both effect voices, clears pending effects and machine flags |
| 5 SFX | `a=0..7` or `10..12` one-shot effect ID, `b=0..255` priority |
| 6 LOOP | Legacy `a=0` off, `1` drill, `2` jet; uses the machine watchdog |
| 7 MUSIC_GAIN | `a=0..127`; default 64; independent of SFX |
| 8 SFX_GAIN | `a=0..127`; default 64; independent of music |
| 9 MUTE | `a` bits 0..5 mute physical music slots; tracker state continues |
| 10 PLAY_SONG | `a` music ID; restarts direct playback and cancels depth control |
| 11 PREPARE_SONG | `a` music ID, `b=0/1` unowned context; direct native mode only |
| 12 ASSIGN_SLOT | `a=0..5` slot, `b=0/1` prepared context; requests a silent fresh-note handoff |
| 13 SET_DEPTH | `a` low and `b` high byte of unsigned absolute world row |
| 14 QUERY | `a` selector, `b` index; latched reply described in `STATUS.md` |
| 15 MACHINE_STATE | `a` drill bit 0 / jet bit 1; jet takes precedence |
| 16 SET_SCENE | `a=0..5`; clears machine state, leaves music/transient policy to host |

Normal game depth control should use `audio_set_depth()`. Low-level preparation
and slot assignment are for arrangement/debug use and are rejected while depth
control owns the slots. Never assume that a newly accepted depth target has
already become audible: progress, fresh-note waits and context retirement run
on the SPC's clock. All four sample/event banks currently remain resident;
QUERY_BANKS returns a real residency mask of 15. No runtime bank-transfer API is
required or implemented for this measured asset set.

## Suggested event mapping for later integration

- Supply the current absolute world/HUD row when it changes. Upward motion and
  reversals use the same API; a portal/rescue may request its destination row
  directly. Do not feed deepest-ever depth or camera coordinates.
- Call `audio_set_scene()` when the scene changes: world 0, shop 1, pause 2,
  rescue 3, title 4, victory 5. Every accepted scene call clears machine state;
  avoid repeatedly sending it as a substitute for a state refresh.
- Refresh current drill/jet flags periodically while operating, well within
  the 512-base-tick (two-second) watchdog. Send zero when operation stops.
  Only world allows nonzero flags. Returning to world requires a fresh request.
- For a surface/shop return, set the scene and request the surface depth.
  An already-running surface context is retained; direct PLAY_SONG would
  deliberately restart it. Opening a shop alone does not choose a song.
- Scene changes do not stop music automatically. Use STOP_MUSIC when desired,
  or MUSIC_GAIN zero to keep sequence clocks running silently. Restore the
  caller's previous gain on resume. Title/victory assets remain unselected.
- Enqueue effects with application-defined priorities. Current game effect IDs and sound designs are in `SFX.md`. Machine suspension,
  cooldown merging, release ramps and priority reservations are in `SFX.md`.

These are integration instructions only; this task has not changed game code.
Reserve host scratch/ROM placement deliberately when integrating. The standalone
load test's `$7E:4000..BFFF` DMA area is harness-only and must not be copied into
the game's memory map without a separate allocation decision.

## ACKs, status and recovery

CPU writes arguments to APUIO2/3, opcode to APUIO1, then publishes a new wrapping
token to APUIO0. All four stay stable until ACK. SPC replies in the opposite
direction with consumed token, command status, live 256 Hz tick and protocol
version 1. CPU writes cannot be read back as SPC reply values.

QUERY replaces reply ports 2/3 with latched data until the next ordinary command.
The SPC clock still advances. The host copies the reply before publishing the
next command, then increments `audio_queries`. Read `audio_reply_selector`,
`audio_reply_index`, `audio_reply_lo` and `audio_reply_hi` when that counter
changes. Multiple queries are not an atomic global snapshot. See `STATUS.md`.

An unacknowledged command reaches its deadline after 30 frame-clock units when
service runs. Timeout clears the unsent queue, increments `audio_timeouts` and
sets `audio_ready=0`. A late matching ACK can be consumed by `audio_recover()`
without replaying the command. Recovery returns 1 on success. It does not reset
an unresponsive SPC; a dead-engine reset strategy is not part of this transport.
Handle loss of readiness explicitly rather than continuously enqueueing into it.

Production hosts should omit `AUDIO_TEST_HOOKS`, which exposes only the harness's
ACK-corruption injection byte. The separate WRAM `debug[]` mailbox, controller
UI, load presets and emulator trace symbols are not part of the four-port wire
protocol. Keep them out of future gameplay-facing flows.

## Reproduction

From the project directory:

```powershell
C:\Python310\python.exe audio/build.py --host vbcc
C:\Python310\python.exe audio/test.py --no-build
C:\Python310\python.exe audio/test.py --no-build --host vbcc
```

Both host options use the custom llvm-mos SPC compiler and the same payload.
The installed compiler/SDK requirements, exact local paths, binary hashes and
configuration provenance are documented in `README.md` and the build reports.
No shared compiler installation or Celeste reference source is modified.

The gameplay adapter and its policy are documented in [GAMEPLAY.md](GAMEPLAY.md).
