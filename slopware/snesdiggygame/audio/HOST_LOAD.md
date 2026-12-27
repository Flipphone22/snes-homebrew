# Configurable host load

See [FIDELITY.md](FIDELITY.md) for current-build results. The detailed run
measurements below retain the earlier subsystem revision identified by their
run paths.

Hold Select and tap Start to cycle the standalone ROM's load preset. The bottom
line shows the current mode in hexadecimal. A plain Start still runs the short
command self-test. The controls operate on the real host transport and SPC
engine; they do not substitute a simulated player.

| Mode | CPU iterations per update | DMA bytes per update | Minimum service interval |
| --- | ---: | ---: | ---: |
| 0 off | 0 | 0 | 1 host frame count |
| 1 CPU | 64 | 0 | 1 |
| 2 CPU + DMA | 256 | 8,192 | 4 |
| 3 heavy + delayed service | 768 | 32,768 | 16 |

Each CPU iteration updates a volatile checksum. DMA channel 1 copies actual
cartridge bytes from `$02:8000` through the WRAM port to `$7E:4000`. At maximum
size it ends at `$7E:BFFF`, outside the harness's C globals and stacks. This
transfer consumes real SNES CPU bus time. It does not write APU ports or pretend
to stream an audio bank: the four music banks already reside in SPC RAM.

Load runs after the frame's small VRAM updates. The heavy preset deliberately
crosses video frames. LLVM uses its NMI frame clock; vbcc's polling host counts
completed frame waits. An elapsed-count comparison schedules audio service,
so a skipped frame cannot permanently miss an exact service multiple. The
vbcc load path discards a stale NMI flag before waiting for the next VBlank.
This keeps subsequent display writes inside VBlank after a long workload.
The heavy preset slows control and status responses; SPC music, effect fades,
depth smoothing and watchdogs retain their own clock.

Automation can write preset 0..3 to WRAM `debug[10]`. The exported symbols
`host_load_mode`, `host_load_cpu_iterations`, `host_load_dma_bytes`, and
`host_service_stride` describe the selected configuration. `host_load_busy`,
`host_load_frames`, `host_load_dma_count`, `host_load_checksum`, and
`host_service_calls` expose execution and wrapping counters. `debug[8]` still
pauses audio service completely without pausing the workload or SPC.

```powershell
C:\Python310\python.exe audio/build.py --host vbcc
C:\Python310\python.exe audio/depth_test.py --load
C:\Python310\python.exe audio/depth_test.py --load --host vbcc
```

For later changes limited to the SNES harness, `audio/build.py --host-only
--host vbcc` rebuilds both host ROMs while preserving the existing SPC binary.
It checks that the upload payload agrees with the linked SPC image and its
recorded digest before using it. Omit `--host-only` after SPC, converter or
arrangement changes. `audio/test.py` includes the load case in the full suite.

## Execution evidence

The test drives real controller chords, measures CPU occupancy, checks DMA
configuration and every byte of the maximum-size transfer, and protects both
ends of the scratch range. Native music keeps two contexts running. It also
triggers an effect, opens the query page, pauses host service for 150 video
frames, checks autonomous watchdog expiry, and delivers a queued depth jump
after service resumes. It checks the live SPC base clock against elapsed SPC
cycles, software debt, the stack guard and active-picture VRAM writes.
It also runs the visible command self-test while heavy load remains enabled.
The self-test remembers observed heartbeat movement across counter wraps and
waits for an empty queue with no outstanding ACK before displaying PASS.

The load revision passed in `build/depth-runs/7324d1ee022b4c9095fbed62dd03d7eb/`
(LLVM host) and `d7c5d6996b414962b164bda596107497/` (vbcc). Workload maxima in
master-clock cycles were:

| Preset | LLVM | vbcc |
| --- | ---: | ---: |
| CPU | 49,524 | 19,066 |
| CPU + DMA | 270,646 | 143,496 |
| Heavy | 878,570 | 495,832 |

At the emulator's 21,477,270 Hz master clock, the heavy work occupies 40.91 ms
and 23.09 ms respectively, excluding the following frame wait. The runs execute
266/399 heavy transfers. They lose no SPC clock ticks, write no VRAM during
active picture, corrupt no guard bytes, and have no queue overflow or timeout.
Maximum pending SPC ticks are four/five, and maximum hardware timer reads are
four on both hosts. These are measured cases, not a bound on every possible
song phase or future asset.

This test exposed a 17-tick backlog in the earlier generic six-slot drain.
`native_drain_tick` now applies the same downward one-step gains using a compact
loop and cached music volumes. The drain cannot transfer ownership; the depth
controller still waits for all gains to reach zero before releasing contexts.
Each load case observes 64 drain updates; their maximum is 2,578 SPC half-cycles
(1.259 ms). Normal per-slot handoffs retain their fresh-note and reuse waits.

Each run contains machine-readable metrics, PPU screenshots, the exact SPC
snapshot, recorded host-port writes and an actual SPC/S-DSP `transition.wav`.
The WAVs have not been listened to. `build/latest-load-run-<host>.txt` points
to the latest successful run.
