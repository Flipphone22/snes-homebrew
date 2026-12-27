# SPC700 runtime implementation notes

`main.c` owns boot, the command service, the 256 Hz scheduler and SFX fixtures.
`native.inc` owns tracker row/effect processing, two logical song contexts,
physical-slot selection and silent handoff ramps. This is the same engine in
both host ROMs and every generated SPC snapshot.

The installed custom llvm-mos backend emits expensive generic pointer arithmetic
and register spills for some channel operations. Small assembly routines handle
those hot operations; the shared compiler installation is unchanged. Their
results are checked against the independent FT2-derived reference and actual
DSP writes by `native_test.py`. `context_test.py` additionally checks independent
tempos, silent ownership transfers, fresh incoming notes and timer backlog.

## Calling conventions

An 8-bit first argument is in A, an 8-bit second argument in X, and an 8-bit
third argument in direct-page register rc2 (`$02`). A 16-bit first argument or
result uses A/X, low byte first. rc2 through rc19 are caller-clobbered; rc20 and
above must be preserved. `$00/$01` are the compiler software-stack pointer.

| Routine | Arguments | Result / writes | Scratch |
| --- | --- | --- | --- |
| `native_envelope` | voice, instrument, render | envelope byte; age and release fade | rc2..rc13 |
| `native_vibrato` | voice, instrument, render | signed period offset; sweep and phase | rc2..rc13 |
| `native_mix` | voice, envelope | logical left/right gains | rc2..rc6 |
| `native_pitch` | linear period word | interpolated DSP pitch word | rc2..rc11 |
| `native_channel` | voice, instrument | rendered logical channel state | rc2..rc17 |
| `native_silent` | voice, instrument | automation state; zero logical gains | rc2..rc15 |
| `native_output` | slot, voice, key-on | DSP registers and slot gain caches | rc2..rc10 |
| `native_render_all` | none | six physical slots for the working context; merged-part choice and fresh notes | rc2..rc13 |
| `native_fade_tick` | none | simple gain ramps; dispatches reuse/fresh waits to `native_fade_slow` | rc2..rc9 fast path; C ABI on fallback |
| `native_fade_volume` | slot | cached bus gains times current depth gain to DSP | rc2..rc7 |
| `native_drain_tick` | none | one-step downward gains for the six slots in depth drain state | rc2..rc9 |
| `native_save` | none | save current working context | A/X/Y only |
| `native_select` | context | save/load working context | rc2, A/X/Y |

`channel.s` keeps voice/instrument in rc14/rc15 across its helper calls. Its
helpers must continue to preserve those two caller-clobbered registers.
`native_select` keeps its target in rc2 across `native_save`. These internal
agreements are stricter than the public C calling convention.
`native_render_all` keeps its slot and candidate sources in rc11..rc13 across
`native_output`; the latter must preserve those registers. Its choice of the
alternating merged part, fallback for a silent member, fresh-note acquisition,
pending trigger consumption and key-on decision match the original C routine.
The standalone FT2 reference checks both logical state and physical DSP writes.

`native_fade_tick` preflights active ramps before changing any gain. Stable
owners without a reuse delay or fresh-note wait use a compact assembly loop.
Other cases use the C `native_fade_slow` path. The profiling interval includes
the preflight and whichever path runs. Both paths mark `native_needed_dirty`
when a gain reaches zero, so the next base update can park a silent part.
`native_drain_tick` keeps its slot index and remaining mask in rc8/rc9 across
`native_fade_volume`, which must preserve those two registers. It runs only in
depth state 3, where all targets retain their current contexts and request zero
gain. Downward ramps do not need to wait for a fresh note or oscillator reuse.
Context retirement and the subsequent silence delay still belong to `depth.inc`.

## Arithmetic and state

Envelope age is 16 bits. Loop wrap occurs before lookup; sustain suppresses age
advance until release; fadeout saturates at zero. Unowned channels advance the
same state without fetching a rendered envelope value or calculating pitch.
Parts whose current and target depth gains are both zero also take this silent
path. They stop writing the DSP, but continue tracker effects, envelope age,
release fade and vibrato phase. A later gain leg re-enables rendering and waits
for a fresh source note, including when a reversal retained the same context.

Automatic vibrato keeps FT2's sweep behavior, including release during a sweep.
The signed offset is `floor(wave * amplitude / 16384)` with an 8.8 amplitude;
negative products round downward. Manual vibrato and tracker effect memory
and slides remain in C. The pitch lookup accepts the runtime's bounded 0..7680 linear
period and interpolates at one period unit. An unchanged effective period
reuses the previous pitch result.

Gain stages retain the original integer rounding: envelope and global volume
use `(a*b+32)>>6`; release fade uses `(a*b+64)>>7`. Panning uses a 256-byte square-root
lookup derived from FT2, normalized to unity at center, followed by the same
rounded /128 scale. The common centered case retains its fast path. The music bus uses
its command-time lookup cache and defaults to 64 (unity logical gain). Physical-slot depth gain is separate and uses
`(a*b+32)>>6`. Muting does not pause the tracker.

Context cursors are absolute addresses into the resident native event data.
They are not file offsets. Pattern-loop cursors use the same representation.
All four sample banks remain resident, so a context handoff never overwrites
a sample being read by the DSP.

The four-bit hardware timer counter is read after each base update. Pending
base ticks live in a 16-bit software counter; the emulator tests check both
lost hardware ticks and maximum accumulated debt. Avoid restoring a loop that
drains a whole timer batch before reading the hardware counter again.

`depth.inc` owns the high-level row target and slot requests. Its `depth_running`
flag stops policy work while a held target is settled; the tracker and any
pending fresh-note fade still advance. `native_fade_tick` owns the 128 Hz gain
steps and ownership checks. Its assembly volume helper avoids generic pointer
math and software-stack spills when six slots fade together during a teleport.
`sfx.inc` advances only busy effect voices; settled machine loops skip their
voice updates while their watchdog continues. Its cached volume path avoids
the generic music-volume routine's stack work. See `../SFX.md` for allocation,
cooldown, priority reservations, scene resets and watchdog behavior.

Retain volatile sequencer state and the zero-note test before the volatile
instrument load in `native_trigger`: the installed backend has known NZ-flag
hazards around `POP A`, which does not set SPC700 condition flags.
