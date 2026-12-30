"""python3 demos.py ROM.z64 OUTDIR DATA LEVEL|all: the title's demos of the original (game_init.c, run_demo_inputs), for game/game.c, demo_step.
raw: OUTDIR/N.raw as they are; pack: with OUTDIR/N.yaw, that tools/demo/record.c wrote, DATA/demoLEVEL.bin"""
import struct, sys
WHERE = ((26, 1412, 5747100), (1, 672, 5745572), (2, 1320, 5742652), (15, 988, 5741664), (6, 620, 5744952), (16, 980, 5743972), (29, 748, 5746244))    # assets.json: level (tools/levels.txt), length, place
what, romfile, out, data = sys.argv[1:5]
rom, total = open(romfile, 'rb').read(), 0
for n, (level, size, at) in enumerate(WHERE):
    raw = [struct.unpack_from('BbbB', rom, at + i) for i in range(4, size, 4)]          # the first is the level
    raw = raw[:next(i for i, e in enumerate(raw) if e[0] == 0)]
    s, x, y, b = bytearray(), 0, 0, 0
    for t, u, v, k in raw:
        assert not k & 0x1F
        if t == 1 and k == b and -8 <= u - x < 8 and -8 <= v - y < 8 and (u - x, v - y) != (-8, -8):
            s.append((u - x & 15) << 4 | v - y & 15)
        else:
            s += struct.pack('<BBbbB', 0x88, t, u, v, k)
        x, y, b = u, v, k
    s += bytes((0x88, 0, 0, 0, 0))
    if what == 'raw':
        open('%s/%d.raw' % (out, n), 'wb').write(s)
        continue
    yaws, runs = open('%s/%d.yaw' % (out, n), 'rb').read(), []
    assert len(yaws) >= sum(e[0] for e in raw)
    for q in yaws:
        if runs and runs[-1][1] == q and runs[-1][0] < 255:
            runs[-1][0] += 1
        else:
            runs.append([1, q])
    o = struct.pack('<H', 2 + len(s)) + s + b''.join(bytes(r) for r in runs)
    o += bytes(len(o) & 1)
    open('%s/demo%d.bin' % (data, level), 'wb').write(o)
    total += len(o)
    print('demo %d: %d steps, %d bytes, camera %d of them' % (n, sum(e[0] for e in raw), len(o), 2 * len(runs)))
print(total)
