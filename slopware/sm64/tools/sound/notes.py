"""What tools/sound/notelog.c wrote, as notes"""
import os

import numpy as np

OUT = os.path.expanduser('~/sm64sa1/sound/')
D = np.dtype([('t', '<u4'), ('note', 'u1'), ('fresh', 'u1'), ('chan', 'u1'), ('layer', 'u1'), ('sample', '<u4'), ('freq', '<f4'), ('vel', '<f4'), ('pan', '<f4'), ('tuning', '<f4'),
              ('adsr', '<i2'), ('reverb', 'u1'), ('state', 'u1'), ('inst', 'u1'), ('bank', 'u1'), ('release', '<u2'), ('sustain', '<u2'), ('x', '<u2'), ('env', '<u4')])
UPDATE = 32000 / 240


def pan_table():
    """gDefaultPanVolume of the decomp: left; the right one is it backwards"""
    s = open(os.path.expanduser('~/sm64sa1/gba/sm64/src/audio/data.c')).read()
    s = s[s.index('gStereoPanVolume[128]' if False else 'gDefaultPanVolume[128]'):]
    s = s[s.index('{') + 1:s.index('}')]
    return np.array([float(x.strip().rstrip('f')) for x in s.split(',') if x.strip()])


PAN = pan_table()


class Note:
    pass


def read(name, S, until=None):
    """(notes, tick of each update, tempo of each update, the ticks of the jumps back). A note: .t0 .t1 .t2: updates when it begins, is let go, is heard no more; .amp .freq: for each update"""
    a = np.fromfile(OUT + name + '.log', D)
    e, n = a[a['note'] == 255], a[a['note'] < 255]
    if until:
        n = n[n['t'] < until]
    out = []
    for k in range(32):
        m = n[n['note'] == k]
        if not len(m):
            continue
        c = np.append(np.flatnonzero((m['fresh'] == 1) | (np.diff(m['t'], prepend=-9) > 1)), len(m))
        for i, j in zip(c, c[1:]):
            q = m[i:j]
            o = Note()
            o.t0 = int(q['t'][0])
            held = np.flatnonzero(q['layer'] == 255)
            o.held = int(held[0]) if len(held) else len(q)
            o.env = q['adsr'] / 32700.
            o.amp = q['vel'] * (q['adsr'] * 4.3498e-5) ** 2 / 32768
            o.vel = q['vel'] * 2.023 / 32768                # with the envelope at the top
            o.freq = q['freq']
            o.sample, o.chan, o.layer, o.envid = int(q['sample'][0]), int(q['chan'][0]), int(q['layer'][0]), int(q['env'][0])
            o.release, o.sustain, o.reverb = int(q['release'][0]), int(q['sustain'][0]), int(q['reverb'][0])
            i = int(q['pan'][0] * 127.5) & 127
            o.left, o.right = PAN[i], PAN[127 - i]
            o.fast = bool(o.held < len(q) and o.held + 1 < len(q) and o.env[o.held + 1] < o.env[o.held] - .2)
            if o.sample >= 1 << 31:
                o.freq = o.freq * (64 / max(o.sample >> 8 & 255, 1))
                o.sample = 0x80000080
            s = S.get(o.sample)
            o.eaten = np.cumsum(o.freq) * UPDATE
            o.len = len(q)
            if s and not s.count:
                o.len = min(o.len, int(np.searchsorted(o.eaten, s.end)) + 1)
            loud = np.flatnonzero(o.amp[:o.len] > .004)
            o.len = int(loud[-1]) + 1 if len(loud) else 0
            if o.len and o.chan < 255:
                out.append(o)
    out.sort(key=lambda o: (o.t0, -o.vel[0]))
    j = e[e['fresh'] == 1]
    return out, e['env'].astype(int), e['freq'], j['env'].astype(int), j['t'].astype(int)


def render(notes, S, samples, seconds, rate=32000):
    """what the original's would sound like, without reverb: stereo"""
    from instr import looped
    out = np.zeros((int(seconds * rate) + 40000, 2))
    for o in notes:
        if o.sample not in S or o.t0 / 240 > seconds:
            continue
        n = int(o.len * UPDATE)
        t = np.arange(n) / UPDATE
        f = np.interp(t, np.arange(o.len), o.freq[:o.len])
        p = np.cumsum(f)
        x = looped(S[o.sample], samples.pcm(S[o.sample]), int(p[-1]) + 3).astype(float)
        p = np.minimum(p, len(x) - 2)
        i = p.astype(int)
        y = (x[i] * (1 - (p - i)) + x[i + 1] * (p - i)) * np.interp(t, np.arange(o.len) + 1, o.amp[:o.len])
        a = int(o.t0 * UPDATE)
        y = y[:len(out) - a]
        out[a:a + n, 0] += y * o.left
        out[a:a + n, 1] += y * o.right
    return out[:int(seconds * rate)]
