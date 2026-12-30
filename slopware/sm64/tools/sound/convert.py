"""The original's music and effects for the SNES: streams and samples for snd/driver.c. In WSL, after log.sh and effects.sh:
convert.py ROM song N BYTES | effects BYTES. Writes ~/sm64sa1/sound/out/songN.bin, effects.bin (+ .json: what is in them)"""
import collections
import os
os.environ.setdefault('OPENBLAS_NUM_THREADS', '1')
import json
import math
import pickle
import struct
import sys

import numpy as np

import instr
import notes
import samples

TIMING, VOLUME, REST, TIMING2, VOLUME2, SLIDE, COPY, JUMP, END, RELEASE, TEMPO, PITCH, SWELL, TONE2 = 0x80, 0xC0, 0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB
OUT = notes.OUT + 'out/'
LOUD = 1.0                      # the original's loudness, times this
BRR_LIMIT = .97


# ---------------------------------------------------------------- samples and envelopes
LOOPS = {0x2E9F0, 0x65210, 0x47700, 0xACB0}     # a shimmer, rumble, rubble, spray: long, and without a loop in the original
BRIGHT = {0x2E9F0: .84, 0x1BFA0: .8, 0xBEC60: .42, 0xBC130: .25, 0xB9DF0: .35}          # at least this rate: bells, whose highest notes would lower it


def bandwidth(pcm):
    """share of the sample's own rate that holds 99.5% of what is heard of it"""
    if len(pcm) < 200:
        return 1.
    n = min(len(pcm), 32768)
    x = pcm[:n].astype(float)
    f = np.abs(np.fft.rfft(x * np.hanning(n))) ** 2
    w = np.arange(len(f)) / len(f)
    f = f * (w + .02)               # highs are heard more than their energy says
    c = np.cumsum(f) / f.sum()
    return max(.12, np.searchsorted(c, .985) / len(f) * 1.1)


class Bank:
    """the samples a set of notes needs, in so many bytes"""

    def __init__(self, S, ns, budget, most=3., whole=False, steps=False):
        self.S = S
        self.use = collections.defaultdict(list)
        for o in ns:
            self.use[o.sample].append(o)
        self.made = {}
        info = {}
        for k, l in self.use.items():
            f = np.array([float(o.freq[0]) for o in l])
            w = np.array([o.vel[0] * min(o.len, 120) for o in l]) + 1e-9
            order = np.argsort(f)
            c = np.cumsum(w[order]) / w.sum()
            mid = f[order][np.searchsorted(c, .5 if not whole else .3)]
            high = f[order][min(np.searchsorted(c, .8), len(f) - 1)]
            info[k] = mid, high, max(o.eaten[o.len - 1] for o in l), bandwidth(samples.pcm(S[k]))
        if steps:                       # a song: how high and how long by large steps, so that songs share samples, and the ROM has them once
            self.made, self.q = self.stepped(info, budget)
            self.order = sorted(self.made)
            return
        lo, hi, best = .02, most, None
        for _ in range(16):
            q = (lo * hi) ** .5 if _ else hi
            made = {}
            for k, (mid, high, eaten, bw) in info.items():
                rate = min(1., bw, 15000 * min(1, q ** .6) / (32000 * mid))
                rate = max(rate, 2200 / (32000 * mid)) if q > .1 else rate
                rate = max(rate, BRIGHT.get(k, 0))
                sec = eaten / (32000 * mid) + .01
                if whole and not S[k].count:
                    sec = min(sec, 2. if q > .1 else 20 * q)
                elif not S[k].count:
                    sec = min(sec, .9 * q ** .5)
                else:
                    sec = min(sec, .55 * q ** .5)
                made[k] = instr.make(S[k], samples.pcm(S[k]), rate, sec, mid)
            size = sum(len(m.brr) for m in made.values())
            if size <= budget:
                best = made
                lo = q
                if hi / lo < 1.03:
                    break
            else:
                hi = q
        assert best, 'no room'
        self.made = best
        self.q = lo
        self.order = sorted(best)

    LADDER = (.06, .1, .18, .32, .56, 1., 1.75)         # 3 was the last: only longer before they loop, and 30 KB in all

    def stepped(self, info, budget):
        """each sample at one of a few qualities: all as good as there is room, then the most heard one step better"""
        cache = notes.OUT + 'made/'
        os.makedirs(cache, exist_ok=True)

        def made(k, i):
            q = self.LADDER[i]
            mid, high, eaten, bw = info[k]
            mid = 2 ** (round(math.log2(mid) * 1.5) / 1.5)
            eaten = 2 ** (math.ceil(math.log2(max(eaten, 1)) * 2) / 2)
            rate = min(1., bw, 15000 * min(1, q ** .6) / (32000 * mid))
            rate = max(rate, 2200 / (32000 * mid), BRIGHT.get(k, 0))
            sec = min(eaten / (32000 * mid) + .01, (.55 if self.S[k].count else .9) * q ** .5)
            f = cache + '%x-%.5f-%.5f-%.5f' % (k, rate, sec, mid)
            if not os.path.exists(f):
                m = instr.make(self.S[k], samples.pcm(self.S[k]), rate, sec, mid)
                open(f + '.%d' % os.getpid(), 'wb').write(pickle.dumps(m))
                os.replace(f + '.%d' % os.getpid(), f)
            return pickle.loads(open(f, 'rb').read())
        size = lambda at: sum(len(made(k, i).brr) for k, i in at.items())
        n = max(i for i in range(len(self.LADDER)) if i == 0 or size({k: i for k in info}) <= budget)
        at = {k: n for k in info}
        assert size(at) <= budget, 'no room'
        heard = {k: sum(o.vel[0] * min(o.len, 120) for o in l) for k, l in self.use.items()}
        for k in sorted(info, key=lambda k: -heard[k]):
            if n + 1 < len(self.LADDER) and size({**at, k: n + 1}) <= budget:
                at[k] = n + 1
        return {k: made(k, i) for k, i in at.items()}, self.LADDER[n]

    def level(self, o):
        """how loud the original's sample is along the note, compared with ours"""
        m = self.made[o.sample]
        e = o.eaten[:o.len]
        if m.level:
            lv = m.level[1]
            v = lv[np.minimum(e.astype(int), len(lv) - 1)]
            return np.where(e < m.level[0], 1, np.minimum(v, 1.2))
        return np.ones(o.len)


def envelope(bank, group, per_tick):
    """(adsr1, adsr2, gain, top) for notes alike"""
    o = max(group, key=lambda o: min(o.held, o.len))
    n = max(2, min(o.held, o.len))
    c = np.maximum.accumulate(o.env[:n]) if n < 3 else o.env[:n]
    c = np.clip(c, 0, 1) ** 2 * bank.level(o)[:n]
    i = instr.GRID[instr.GRID < n]
    lens = np.array([min(q.held, q.len) for q in group])
    w = np.array([(lens > k).mean() + .02 for k in i]) * np.gradient(i.astype(float) + 1) ** .5 if len(i) > 1 else np.ones(1)
    v = c[i]
    if v.max() <= 0:
        v = v + 1e-3
    a1, a2, top, err = instr.fit(v, w)
    # let go: seconds until -24 dB
    rel = [q for q in group if q.held + 2 < len(q.env)]
    if rel:
        q = max(rel, key=lambda q: len(q.env) - q.held)
        e = np.maximum(q.env[q.held:], 0)
        s = e[0] if e[0] > 0 else 1
        k = np.searchsorted(-e, -s * .25)
        sec = max(k, .5) / 240
    else:
        sec = .02
    return a1, a2, 0xA0 | instr.release_rate(sec), top, err


# ---------------------------------------------------------------- voices
def allocate(ns, tick, voices=8, wrap=None):
    """a voice for each note: .v, or None when it is not heard anyway"""
    free = [0] * voices
    owner = [None] * voices
    current = [None] * voices
    lost = 0
    for o in ns:
        me = o.chan, o.layer, o.sample
        peak = float(o.amp[:max(1, min(o.len, 60))].max())
        ready = [v for v in range(voices) if free[v] <= o.t0]
        same = [v for v in ready if owner[v] == me]
        near = [v for v in ready if owner[v] and owner[v][:1] == me[:1]]
        if same:
            v = same[0]
        elif near:
            v = min(near, key=lambda v: free[v])
        elif ready:
            v = min(ready, key=lambda v: free[v])
        else:
            def left(v):
                c = current[v]
                k = o.t0 - c.t0
                a = c.amp[k:c.len]
                fresh = 4 if k < 24 else 1
                return float(a[:48].mean()) * fresh * (1 + min(len(a), 48) / 48) if len(a) else 0
            v = min(range(voices), key=left)
            if left(v) > peak * 1.2 and current[v].t0 >= o.t0 - 1:
                o.v = None
                lost += 1
                continue
            if left(v) > .3 * peak:
                lost += 1
            current[v].cut = o.t0
        o.v = v
        o.cut = None
        owner[v] = me
        current[v] = o
        free[v] = o.t0 + o.len
    loud = [sum(float(o.amp[:o.len].sum()) for o in ns if o.v == v) for v in range(voices)]
    order = sorted(range(voices), key=lambda v: -loud[v])
    for o in ns:
        if o.v is not None:
            o.v = order.index(o.v)
    return lost


class Tables:
    def __init__(self):
        self.tones, self.ins, self.times, self.vols = {}, {}, collections.Counter(), collections.Counter()


def pitch_of(freq, m):
    return int(np.clip(round(freq * m.rate * 4096), 1, 0x3FFF))


def segments(p, tol):
    """p[0..n]: straight lines through it: [(first, value, slope for each)]"""
    out, i, n = [], 0, len(p)
    while i < n - 1:
        j = n - 1
        while j > i + 1:
            s = round((p[j] - p[i]) / (j - i))
            if np.abs(p[i] + s * np.arange(j - i + 1) - p[i:j + 1]).max() <= tol * p[i:j + 1].min():
                break
            j = i + max(1, (j - i) * 3 // 4)
        out.append((i, int(p[i]), int(round((p[j] - p[i]) / (j - i)))))
        i = j
    return out


def quant(v):
    return 0 if v < .4 else max(1, int(round(2 ** (round(np.log2(v) * 5) / 5))))


def voice_events(ns, bank, envs, tick, loop, end, slides=True, tempo=None):
    """what a voice does: [(tick, order, event)]; event: ('note', tone, gate, vol) ..."""
    out = []
    ns = [o for o in ns if tick[o.t0] < end]
    for i, o in enumerate(ns):
        a = int(tick[o.t0])
        b = int(tick[ns[i + 1].t0]) if i + 1 < len(ns) else end
        if b <= a:
            continue
        m = bank.made[o.sample]
        e = envs[o.sample, o.envid, o.release if o.held < o.len + 24 else -1]
        k = o.vel[0] * e[3] * 128 * LOUD / m.gain
        vol = min(127, quant(k * o.left)), min(127, quant(k * o.right))
        p0 = pitch_of(o.freq[min(1, len(o.freq) - 1)], m)
        gate = int(tick[min(o.t0 + min(o.held, len(o.freq)), len(tick) - 1)]) - a
        gate = max(1, gate)
        audible = int(tick[min(o.t0 + o.len, len(tick) - 1)]) - a
        hold = gate if gate < 256 else 0
        if gate >= b - a and i + 1 < len(ns):
            hold = 0 if b - a > 255 else min(255, b - a)                     # the next note takes over: any gate will do
        tone = p0, (o.sample, e[0], e[1], e[2], o.reverb > 0)
        out.append((a, 1, ('note', tone, hold, vol)))
        if gate >= 256 and a + gate < b:
            out.append((a + gate, 0, ('release',)))
        # slides and swells
        n = min(o.len, int(np.searchsorted(tick, b)) - o.t0)
        ts = tick[o.t0:o.t0 + n] - a
        u, first = np.unique(ts, return_index=True)
        if len(u) > 1:
            p = np.array([pitch_of(o.freq[min(j + 1, len(o.freq) - 1)], m) for j in first], float)
            if np.abs(p / p0 - 1).max() > .006:
                full = np.interp(np.arange(u[-1] + 1), u, p)
                now, sl = p0, 0
                for (s, val, d) in segments(full, .012 if slides else .02):
                    if s == 0:                      # the note itself waits a tick first
                        s, val, now = 1, val + d, p0
                    if abs(now - val) > .02 * val:
                        out.append((a + s, 2, ('pitch', val)))
                        out.append((a + s, 3, ('slide', d)))
                    elif d != sl:
                        out.append((a + s, 3, ('slide', d)))
                    now, sl = full[min(s, len(full) - 1)], d
                    nxt = s
                if sl:
                    out.append((a + int(u[-1]), 3, ('slide', 0)))
            was = o.vel[0]
            for j in first[1:]:
                if abs(o.vel[j] - was) > .16 * was and tick[o.t0 + j] - a > 0:
                    was = o.vel[j]
                    k = was * e[3] * 128 * LOUD / m.gain
                    out.append((a + int(ts[j]), 4, ('vol', (min(127, quant(k * o.left)), min(127, quant(k * o.right))))))
        o.ends = a + audible
    out = [x for x in out if x[0] < end]
    return out


def fewer(voices, most):
    """tones that differ only in pitch, and the least, are made one, until there are no more than that"""
    used = sorted({e[2][1] for ev in voices for e in ev if e[2][0] == 'note'}, key=lambda t: (repr(t[1]), t[0]))
    to, worst, n = {}, 1., len(used)
    while n > most:
        now = sorted({to.get(t, t) for t in used}, key=lambda t: (repr(t[1]), t[0]))
        ratio, a, b = min((b[0] / a[0], a, b) for a, b in zip(now, now[1:]) if a[1] == b[1] and a[0] > 0)
        for t in used:
            if to.get(t, t) == b:
                to[t] = a
                worst = max(worst, max(t[0], a[0]) / min(t[0], a[0]))
        n -= 1
    if to:
        print('%d tones were made %d; the furthest is %.1f%% off' % (len(used), n, 100 * worst - 100))
    for ev in voices:
        for i, (t, o, e) in enumerate(ev):
            if e[0] == 'note' and e[1] in to:
                ev[i] = (t, o, (e[0], to[e[1]]) + e[2:])


def assemble(voices, own, loop, end, tempo=None):
    """voices: lists of events: (tables, streams with their places still open). A stream: [bytes], with the loop's start.
    own: (OWN, for each voice whose tones it has, None: everybody's): the first OWN tones are others for each of these; then tones is {whose: them}"""
    tones, vols, times = {}, collections.Counter(), collections.Counter()
    streams = []
    loops = loop if isinstance(loop, list) else [loop] * len(voices)
    ends = end if isinstance(end, list) else [end] * len(voices)
    first, whose = own or (0, [None] * len(voices))
    sets = collections.defaultdict(dict)
    for ev, loop, end, who in zip(voices, loops, ends, whose):
        tones = sets[who]
        ev = sorted(ev, key=lambda x: (x[0], x[1]))
        if loop is not None:
            ev = sorted(ev + [(loop, -1, ('loop',))], key=lambda x: (x[0], x[1]))
        streams.append(ev)
        cur = None
        for i, (t, _, e) in enumerate(ev):
            if e[0] == 'note':
                nx = next((q[0] for q in ev[i + 1:] if q[0] > t), end)
                nx = min(nx, next((q[0] for q in ev[i + 1:] if q[2][0] == 'loop'), end))
                w = min(255, nx - t)
                tones.setdefault(e[1], len(tones) + (first if who is None else 0))
                times[w, e[2]] += 1
                if e[3] != cur:
                    vols[e[3]] += 1
                cur = e[3]
            elif e[0] == 'vol':
                vols[e[1]] += 1
                cur = e[1]
    assert all(len(t) <= (256 - first if w is None else first) for w, t in sets.items()), {w: len(t) for w, t in sets.items()}
    T = [k for k, n in times.most_common(64) if n > 1]
    V = [k for k, n in vols.most_common(48) if n > 1]
    ti, vi = {k: i for i, k in enumerate(T)}, {k: i for i, k in enumerate(V)}
    coded = []
    for ev, end, who in zip(streams, ends, whose):
        tones = sets[who]
        out, at_loop = [], None
        now, time, vol = 0, None, None
        i = 0

        def until(t):
            nonlocal now
            while now < t:
                n = min(255, t - now)
                out.append(bytes([REST, n]))
                now += n
        for i, (t, _, e) in enumerate(ev):
            if t > now:
                until(t)
            if e[0] == 'loop':
                at_loop, time, vol = len(out), None, None
            elif e[0] == 'note':
                nx = ev[i + 1][0] if i + 1 < len(ev) else end
                nx = next((q[0] for q in ev[i + 1:] if q[0] > t), end)
                w = min(255, nx - t)
                if e[3] != vol:
                    vol = e[3]
                    out.append(bytes([VOLUME | vi[vol]]) if vol in vi else bytes([VOLUME2, vol[0], vol[1]]))
                if (w, e[2]) != time:
                    time = w, e[2]
                    out.append(bytes([TIMING | ti[time]]) if time in ti else bytes([TIMING2, w & 255, e[2]]))
                k = tones[e[1]]
                out.append(bytes([k]) if k < 128 else bytes([TONE2, k]))
                now = t + w
            elif e[0] == 'vol':
                if e[1] != vol:
                    vol = e[1]
                    out.append(bytes([VOLUME | vi[vol]]) if vol in vi else bytes([VOLUME2, vol[0], vol[1]]))
                    out.append(bytes([SWELL]))
            elif e[0] == 'slide':
                out.append(bytes([SLIDE]) + struct.pack('<h', e[1]))
            elif e[0] == 'pitch':
                out.append(bytes([PITCH]) + struct.pack('<H', e[1]))
            elif e[0] == 'release':
                out.append(bytes([RELEASE]))
            elif e[0] == 'tempo':
                out.append(bytes([TEMPO, e[1]]))
        until(end)
        coded.append((out, at_loop))
    return sets if own else sets[None], T, V, coded


def compress(coded):
    """What was there before is played from there. Returns [(bytes with places relative to all, ...)]: one block, starts and loops"""
    mem = bytearray()
    fix = []
    literal = []                    # (event, place, block number): events that stand there as themselves
    index = collections.defaultdict(list)
    starts = []
    block = 0
    for out, at_loop in coded:
        starts.append(len(mem))
        block += 1
        loop_at = None
        i = 0
        while i < len(out):
            if i == at_loop:
                loop_at = len(mem)
                block += 1
            best = 0, None
            lim = min(len(out), at_loop if at_loop is not None and i < at_loop else len(out))
            key = tuple(out[i:i + 3])
            if len(key) == 3 and i + 3 <= lim:
                for j in index[key][-400:]:
                    n = 0
                    while i + n < lim and n < 254 and j + n < len(literal) and literal[j + n][2] == literal[j][2] and literal[j + n][0] == out[i + n]:
                        n += 1
                    size = sum(len(x) for x in out[i:i + n])
                    if size > best[0]:
                        best = size, (j, n)
            if best[0] > 5:
                j, n = best[1]
                fix.append(len(mem) + 1)
                mem += bytes([COPY]) + struct.pack('<H', literal[j][1]) + bytes([n + 1])
                i += n
                block += 1
            else:
                literal.append((out[i], len(mem), block))
                k = len(literal) - 3
                if k >= 0 and literal[k][2] == block:
                    index[tuple(x[0] for x in literal[k:])].append(k)
                mem += out[i]
                i += 1
        if at_loop is not None:
            if loop_at is None:
                loop_at = len(mem)
            fix.append(len(mem) + 1)
            mem += bytes([JUMP]) + struct.pack('<H', loop_at)
        else:
            mem += bytes([END])
        block += 1
    return mem, starts, fix


def tables(base, tones, T, V, bank, first, head, more=()):
    """(bytes from base + head on, the struct Set, directory entries); more: tones whose instruments are to be there, too"""
    ins, same = {}, {}
    said = lambda i: bytes([bank.made[i[0]].number if first is None else first + bank.order.index(i[0]), i[1], i[2], i[3], int(i[4])])
    for (p, i) in list(tones) + list(more):
        ins.setdefault(i, same.setdefault(said(i), len(same)))      # those of different blobs have the same places for their samples
    assert len(same) <= 256, len(same)
    body = bytearray()
    ptr = []

    def put(b):
        ptr.append(base + head + len(body))
        body.extend(b)
    order = [next(iter(tones))] * min(tones.values()) + sorted(tones, key=lambda t: tones[t])       # OWN places for a blob's
    put(bytes(p & 255 for p, i in order))
    put(bytes(p >> 8 for p, i in order))
    put(bytes(ins[i] for p, i in order))
    put(bytes(w & 255 for w, g in T))
    put(bytes(g for w, g in T))
    put(bytes(v[0] for v in V))
    put(bytes(v[1] for v in V))
    put(b''.join(same))
    return body, struct.pack('<8H', *ptr), ins


def directory(bank, at, wrap=None):
    """wrap: where it goes on after PART bytes"""
    d, body = bytearray(), bytearray()
    for k in bank.order:
        m = bank.made[k]
        if wrap and len(body) < PART < len(body) + len(m.brr):
            body += bytes(PART - len(body))
        p = at + len(body) if not wrap or len(body) < PART else wrap + len(body) - PART
        d += struct.pack('<HH', p, p + max(m.loop, 0) * 9)
        body += m.brr
    return d, body


SONG_TICK = 8000.
EFFECTS = 0x8B0
DRIVER = 0x360
FIRST_SONG_SAMPLE = 66


JINGLE, JINGLE_ROOM = 0xFA80, 0x540             # its streams, behind the echo; its samples come to the echo's memory and slot B
ECHO = 0xE800
PART = 4095                     # of its memory: three bytes are sent at a time
FIRST_JINGLE_SAMPLE = 78


def song(rom, q, base, size, once=False):
    """once: a jingle: size is for its samples, which go to the echo's memory and slot B, 4096 each"""
    S = samples.load(rom)
    ns, tick, tempo, jt, ju = notes.read('song%d' % q, S)
    if once:
        T0, loop = int(tick[min(len(tick) - 1, max(o.t0 + o.len for o in ns))]) + 2, None
        ju = [len(tick)]
        base, room = JINGLE, JINGLE_ROOM
    elif len(jt) < 2:               # it ends: then a second of nothing, again and again
        loop = int(tick[min(len(tick) - 1, max(o.t0 + o.len for o in ns))]) + 4
        T0 = loop + 96
        ju = [min(len(tick) - 1, int(np.searchsorted(tick, loop)) + 2)] * 2
    else:
        T0, per = int(jt[0]), int(jt[1] - jt[0])
        loop = T0 - per
    ns = [o for o in ns if tick[o.t0] < T0 and o.sample in S]
    lost = allocate(ns, tick)
    heard = [o for o in ns if o.v is not None]
    budget = size
    for attempt in range(8):
        bank = Bank(S, heard, budget, steps=not once)
        groups = collections.defaultdict(list)
        for o in heard:
            groups[o.sample, o.envid, o.release if o.held < o.len + 24 else -1].append(o)
        envs = {k: envelope(bank, l, tick) for k, l in groups.items()}
        voices = [voice_events([o for o in heard if o.v == v], bank, envs, tick, loop, T0) for v in range(8)]
        # tempo: in the first voice
        e = tempo[:int(ju[0])]
        div = [int(round(SONG_TICK * notes_per(x))) for x in e]
        first = div[min(12, len(div) - 1)]
        was = first
        for u in range(12, len(div)):
            if div[u] != was:
                was = div[u]
                voices[0].append((int(tick[u]), -2 if once or tick[u] < loop else 5, ('tempo', was)))
        if not once and (was != first or any(x[2][0] == 'tempo' for x in voices[0])):
            u = int(np.searchsorted(tick, loop))
            voices[0].append((loop, 5, ('tempo', div[min(u, len(div) - 1)])))
        tones, T, V, coded = assemble(voices, None, loop, T0)
        mem, starts, fix = compress(coded)
        head = 16 + 16 + 4 + 8
        if once:                                    # in the order they are needed
            bank.order.sort(key=lambda k: min(o.t0 for o in heard if o.sample == k))
        body, st, ins = tables(base, tones, T, V, bank, FIRST_JINGLE_SAMPLE if once else FIRST_SONG_SAMPLE, head)
        at = base + head + len(body)
        for f in fix:
            struct.pack_into('<H', mem, f, struct.unpack_from('<H', mem, f)[0] + at)
        full = at - base + len(mem) + sum(len(bank.made[k].brr) for k in bank.order) - size
        if not once and full > 0 and attempt < 7:
            budget -= full + 40 * (attempt + 1)
            continue
        d, brr = directory(bank, ECHO, SLOT_B) if once else directory(bank, at + len(mem))
        rev = np.average([o.reverb for o in heard], weights=[o.vel[0] * o.len for o in heard])
        reach = [o.reverb for o in heard if o.reverb]
        r = np.mean(reach) if reach else 0
        echo = 0 if once else int(min(60, r * 1.1))
        h = st + struct.pack('<8H', *[at + s if len(c[0]) else 0 for s, c in zip(starts, coded)]) + bytes([first, 127, echo, 77 if r else 0]) + bytes([0x34, 0x33, 0, 0, 0, 0, 0, 0])
        img = h + body + mem + brr
        if once:
            assert len(img) - len(brr) <= room and len(bank.order) <= 88 - FIRST_JINGLE_SAMPLE, (len(img) - len(brr), len(bank.order))
            if len(brr) > 8192:
                budget -= len(brr) - 8192 + 60
                continue
            t0 = min(o.t0 for o in heard)           # it can begin when what is left comes in time, at 9 KB a second
            begin, sent = 0, 0
            for k in bank.order:
                sent += len(bank.made[k].brr)
                begin = max(begin, sent - int(9000 * (min(o.t0 for o in heard if o.sample == k) - t0) / 240))
            json.dump(dict(begin=begin, split=len(img) - len(brr)), open(OUT + 'song%d.cut' % q, 'w'))
            break
        if len(img) <= size:
            break
        budget -= len(img) - size + 40 * (attempt + 1)
    os.makedirs(OUT, exist_ok=True)
    open(OUT + 'song%d.bin' % q, 'wb').write(img)
    open(OUT + 'song%d.dir' % q, 'wb').write(d)
    info = dict(song=q, bytes=len(img), streams=len(mem), raw=sum(len(b) for c in coded for b in c[0]), tables=len(body), brr=len(brr), notes=len(heard), dropped=lost, tones=len(tones), ins=len(ins), times=len(T), vols=len(V), quality=round(bank.q, 2), tempo=first,
                samples=[(hex(k), len(bank.made[k].brr), round(bank.made[k].rate, 2), bank.made[k].loop >= 0) for k in bank.order], envs={hex(k[0]): round(float(v[4]), 1) for k, v in envs.items()}, seconds=float(ju[0] / 240), loop=float(np.searchsorted(tick, loop) / 240) if loop else 0)
    json.dump(info, open(OUT + 'song%d.json' % q, 'w'))
    print({k: v for k, v in info.items()}, flush=True)


FX_TICK = 8000 / 67.
MOST = dict(CASTLE_WARP=3, PIPE_IN=3, PIPE_OUT=3, SHOCKED=1)


SLOT_B = EFFECTS + 0x6F50 - 0x1000


def effect_list():
    """(name, bank, number) of each: a TERRAIN one is eight, NAME, NAME+1.."""
    out = []
    for l in open(instr.HERE + '/effects.txt'):
        f = l.split('#')[0].split()
        if f:
            for k in range(8 if 'TERRAIN' in f else 1):
                out.append((f[0], k, int(f[1]), int(f[2], 16) + k, 'LOOP' in f, int(next((x[1:] for x in f if x[0] == '!'), 1))))
    return out


OWN = 52         # tones that come with a blob for slot B
SLOTS = dict(A=(60, 0x1200), B=(63, 0x1000))      # effects' samples that come when they are asked for: the first of 3 samples in the directory, bytes


def effects(rom, size):
    S = samples.load(rom)
    for k in LOOPS:
        S[k].count = 1
    each, slot, cut, less = [], {}, {}, {}
    for l in open(instr.HERE + '/effects.txt'):
        f = l.split('#')[0].split()
        if f:
            slot[f[0]] = next((x[1] for x in f if x[0] == '@'), None)
            less[f[0]] = {int(x[1:], 16) for x in f if x[0] == '-'}      # not these samples: they are in the other slot
            cut[f[0]] = int(next((x[3:] for x in f if x[:3] == 'CUT'), 0))
    for name, k, b, num, loop, rank in effect_list():
        ns, tick, tempo, jt, ju = notes.read('sfx-%d-%d' % (b, num), S)
        ns = [o for o in ns if o.sample in S and o.sample not in less[name]]
        if not ns:
            print(name, 'is silent', len(notes.read('sfx-%d-%d' % (b, num), S)[0]))
            continue
        first = ns[0].t0
        for o in ns:
            o.t0 -= first
        if cut[name]:
            ns = [o for o in ns if o.t0 < cut[name]]
        ends = max(o.t0 + o.len for o in ns)
        stop = None
        if loop:
            stop = 480                                              # what goes on for ever: two seconds of it, then its sample's loop, or again
            ns = [o for o in ns if o.t0 < stop]
        allocate(ns, None, MOST.get(name, 3 if name == 'HEAVY_LANDING' else 2))
        ns = [o for o in ns if o.v is not None]
        t = (np.arange(8000) * FX_TICK / 240 + 1e-6).astype(int)
        for o in ns:
            if loop and o.t0 + o.len >= 1400 - first - 40:
                o.held = 10 ** 6                                    # never let go
        each.append((name, k, loop, rank, ns, t, stop or ends))
    stay = {o.sample for e in each if not slot[e[0]] for o in e[4]}
    blobs = collections.OrderedDict()
    for i, e in enumerate(each):
        need = frozenset(o.sample for o in e[4]) - stay
        assert len(need) <= 3 and (slot[e[0]] or not need), e[0]
        if not need and slot[e[0]] == 'B':
            need = frozenset([e[0]])                                # its samples are there: only what it plays is sent. A name among the samples: they are numbers
        if need:
            blobs.setdefault((slot[e[0]], need), []).append(i)
    comes = {i for l in blobs.values() for i in l}
    real = lambda need: frozenset(k for k in need if not isinstance(k, str))
    place3 = {}                                                     # each of these samples has one of its slot's 3 places, and no blob needs two at the same one
    with_ = collections.defaultdict(set)
    where3 = {}
    for (sl, need) in blobs:
        for k in real(need):
            assert where3.setdefault(k, sl) == sl, (hex(k), [(each[i][0], q) for (q, n), l in blobs.items() if k in n for i in l])
            with_[k] |= real(need) - {k}

    def colour():
        left = [k for k in with_ if k not in place3]
        if not left:
            return True
        k = min(left, key=lambda k: (-len({place3[j] for j in with_[k] if j in place3}), -len(with_[k]), k))
        for x in range(3):
            if all(place3.get(j) != SLOTS[where3[k]][0] + x for j in with_[k]):
                place3[k] = SLOTS[where3[k]][0] + x
                if colour():
                    return True
                del place3[k]
        return False
    assert colour(), 'three places are not enough for the samples: ' + str([sorted(map(hex, real(n))) for _, n in blobs if len(n) > 1])
    room = size - sum(z for _, z in SLOTS.values())
    budget = room - 4000

    class All:                                                      # every sample there is, resident or not
        made, order = {}, []
        level = Bank.level
    over = collections.Counter()
    ready = {}
    for attempt in range(8):
        if attempt == 0 or any(ready[k] != over[k] for k in blobs):
            done = set()
            for (sl, need), l in sorted(blobs.items(), key=lambda x: (-over[x[0]], -len(x[0][1]))):        # a sample is made once, for the most crowded
                ready[sl, need] = over[sl, need]
                todo = real(need) - done
                if todo:
                    ns = [o for (_, n), m in blobs.items() for i in m for o in each[i][4] if o.sample in todo]
                    b = Bank(S, ns, SLOTS[sl][1] - 200 - over[sl, need] - sum(len(All.made[k].brr) for k in need & done), .8, True)
                    for k in todo:
                        All.made[k] = b.made[k]
                        All.made[k].number = place3[k]
                        done.add(k)
        bank = Bank(S, [o for e in each for o in e[4] if o.sample in stay], budget)
        for j, k in enumerate(bank.order):
            bank.made[k].number = j
        All.made.update(bank.made)
        al = All()
        groups = collections.defaultdict(list)
        for e in each:
            for o in e[4]:
                groups[o.sample, o.envid, o.release if o.held < o.len + 24 else -1].append(o)
        envs = {k: envelope(al, l, None) for k, l in groups.items()}
        voices, whose, loops, lens = [], [], [], []
        for i, (name, k, loop, rank, ns, t, ends) in enumerate(each):
            again = loop and len(ns) > 3
            for v in range(1 + max(o.v for o in ns)):
                l = [o for o in ns if o.v == v]
                end = int(t[ends]) + 1
                voices.append(voice_events(l, al, envs, t, None, end))
                whose.append(i)
                lens.append(end)
                loops.append((int(t[ends // 2]) if again else end - 1) if loop else None)
        own = {i: n for n, ((sl, _), l) in enumerate(blobs.items()) if sl == 'B' for i in l}
        whose_tones = [own.get(i) for i in whose]
        for w in set(whose_tones):
            fewer([v for v, q in zip(voices, whose_tones) if q == w], 256 - OWN if w is None else OWN)
        sets, T, V, coded = assemble(voices, (OWN, whose_tones), loops, lens)
        tones = sets[None]
        body, st, ins = tables(EFFECTS, tones, T, V, al, None, 18, [t for w, s in sets.items() if w is not None for t in s])
        def chunk(l):       # what a blob writes over the first tones: low, high, instrument
            t = sets[own[l[0]]] if l[0] in own else {}
            t = sorted(t, key=lambda k: t[k])
            return [bytes(p & 255 for p, i in t), bytes(p >> 8 for p, i in t), bytes(ins[i] for p, i in t)]

        def streams(which, at, front=False):
            """these effects at `at`: (bytes, {effect: the place of what describes it})"""
            mine = [j for i in which for j, w in enumerate(whose) if w == i]
            mem, starts, fix = compress([coded[j] for j in mine])
            heads, before = b'', sum(2 + 2 * whose.count(i) for i in which) if front else 0       # a blob's descriptions come first: most of them then have the same places, and the driver has 128
            begin, at = at, at + before
            for f in fix:
                struct.pack_into('<H', mem, f, struct.unpack_from('<H', mem, f)[0] + at)
            where, seen = {}, {}
            for i in which:
                s = [at + starts[mine.index(j)] for j in mine if whose[j] == i]
                key = (each[i][3],) + tuple(tuple(coded[j][0]) for j in mine if whose[j] == i)
                if key not in seen:
                    head = bytes([each[i][3], len(s)]) + b''.join(struct.pack('<H', x) for x in s)
                    seen[key] = begin + len(heads) if front else at + len(mem)
                    if front:
                        heads += head
                    else:
                        mem += head
                where[i] = seen[key]
            return heads + bytes(before - len(heads)) + mem, where
        at = EFFECTS + 18 + len(body)
        mem, where = streams([i for i in range(len(each)) if i not in comes], at)
        place, base, sent = dict(where), EFFECTS + room, []
        for name, (_, z) in SLOTS.items():
            for (sl, need), l in blobs.items():
                if sl == name:
                    m, w = streams(l, base, True)
                    place.update(w)
                    d = bytearray(12)
                    for k in sorted(real(need)):
                        q = All.made[k]
                        struct.pack_into('<HH', d, 4 * (q.number - SLOTS[sl][0]), base + len(m), base + len(m) + max(q.loop, 0) * 9)
                        m += q.brr
                    m += bytes(-len(m) % 3)
                    if len(m) > z:
                        over[sl, need] += len(m) - z + 20
                        print(' '.join(sorted({each[i][0] for i in l})), 'over by', len(m) - z, 'streams', len(m) - sum(len(All.made[k].brr) for k in real(need)))
                    sent.append((sl, base, bytes(d), bytes(m), l, [(struct.unpack_from('<H', st, 2 * q)[0], c + bytes(-len(c) % 3)) for q, c in enumerate(chunk(l)) if c]))
            base += z
        places = sorted(set(place.values()), key=lambda x: min(i for i in place if place[i] == x))
        blob_of = {i: n for n, x in enumerate(sent) for i in x[4]}
        # two effects at the same place of a slot are different ones
        keys, ids = [], {}
        for i, e in enumerate(each):
            key = place[i], blob_of.get(i, 255)
            if key not in keys:
                keys.append(key)
            ids[e[0] + ('+%d' % e[1] if e[1] else '')] = keys.index(key)
        at_ = sorted({k[0] for k in keys})
        index = struct.pack('<%dH' % len(at_), *at_)
        at += len(mem)
        d, brr = directory(bank, at + len(index))
        img = st + struct.pack('<H', at) + body + mem + index + brr
        if len(img) <= room and all(ready[k] == over[k] for k in blobs):
            break
        if len(img) > room:
            budget -= len(img) - room + 40 * (attempt + 1)
    assert len(img) <= room and all(ready[k] == over[k] for k in blobs) and len(at_) <= 128 and len(keys) < 500 and len(sent) < 250 and len(bank.order) <= 60, (len(img), len(at_), len(keys), len(bank.order))
    os.makedirs(OUT, exist_ok=True)
    open(OUT + 'effects.bin', 'wb').write(img)
    open(OUT + 'effects.dir', 'wb').write(d)
    for n, x in enumerate(sent):
        open(OUT + 'blob%d.tones' % n, 'wb').write(b''.join(struct.pack('<HH', a, len(c)) + c for a, c in x[5]))
        open(OUT + 'blob%d.bin' % n, 'wb').write(x[2] + x[3])       # 12 bytes for the directory, then what goes to the slot
    json.dump(dict(ids=ids, blob=[k[1] for k in keys], driver=[at_.index(k[0]) for k in keys], sent=[(x[0], x[1], 0x200 + 4 * SLOTS[x[0]][0], len(x[3])) for x in sent]), open(OUT + 'effects.json', 'w'))
    print(dict(bytes=len(img), room=room, streams=len(mem), tables=len(body), brr=len(brr), quality=round(bank.q, 2), effects=len(keys), places=len(at_), tones=len(tones), ins=len(ins), blobs=len(sent), blob_bytes=sum(len(x[3]) for x in sent)))
    print('stay', [(hex(k), len(bank.made[k].brr), round(bank.made[k].rate, 2)) for k in bank.order])
    print('sent', [(each[x[4][0]][0], x[0], len(x[3]), [round(All.made[k].rate, 2) for k in sorted({o.sample for o in each[x[4][0]][4]} - stay)]) for x in sent])


ACC = 14360.                    # a tick each time the tempo, added up 240 times a second, gets here


def notes_per(tempo):
    """seconds a tick"""
    return ACC / (tempo * 240.)


def spc(name, driver, parts, listen):
    """a file for players and emulators"""
    ram = bytearray(65536)
    d = open(driver, 'rb').read()
    ram[DRIVER:DRIVER + len(d)] = d
    k = int(open(driver + '.listen').read(), 0)
    ram[k:k + 3] = bytes(listen)
    for at, b in parts + [(0xF800, open(driver + '.far', 'rb').read())]:
        ram[at:at + len(b)] = b
    h = bytearray(256)
    h[:0x25] = b'SNES-SPC700 Sound File Data v0.30\x1a\x1a\x1a\x1e'
    struct.pack_into('<HBBBBB', h, 0x25, DRIVER, 0, 0, 0, 2, 0xFD)
    regs = bytearray(128)
    regs[0x6C] = 0xE0
    open(name, 'wb').write(h + ram + regs + bytes(64) + bytes(64))


if __name__ == '__main__':
    rom = sys.argv[1]
    if sys.argv[2] == 'song':
        song(rom, int(sys.argv[3]), int(sys.argv[4], 0), int(sys.argv[5], 0))
    elif sys.argv[2] == 'jingle':                  # ROM jingle N BYTES
        song(rom, int(sys.argv[3]), 0, int(sys.argv[4], 0), True)
    elif sys.argv[2] == 'effects':
        effects(rom, int(sys.argv[3], 0))
    elif sys.argv[2] == 'spc':                     # ROM spc DRIVER SONG BASE [EFFECT]
        q = int(sys.argv[4])
        parts = [(int(sys.argv[5], 0), open(OUT + 'song%d.bin' % q, 'rb').read()), (0x200 + 4 * FIRST_SONG_SAMPLE, open(OUT + 'song%d.dir' % q, 'rb').read())] if q else []
        fx = -1
        if os.path.exists(OUT + 'effects.bin'):
            parts += [(EFFECTS, open(OUT + 'effects.bin', 'rb').read()), (0x200, open(OUT + 'effects.dir', 'rb').read())]
        if len(sys.argv) > 6:
            j = json.load(open(OUT + 'effects.json'))
            fx = j['ids'][sys.argv[6]]
            b = j['blob'][fx]
            if b != 255:
                x = open(OUT + 'blob%d.bin' % b, 'rb').read()
                t = open(OUT + 'blob%d.tones' % b, 'rb').read()      # the instruments it brings, as in finish
                while t:
                    at, z = struct.unpack('<HH', t[:4])
                    parts.append((at, t[4:4 + z]))
                    t = t[4 + z:]
                parts += [(j['sent'][b][2], x[:12]), (j['sent'][b][1], x[12:])]
            fx = j['driver'][fx]                   # the driver's own number, as snes/sound.s says it
        spc(OUT + ('song%d.spc' % q if fx < 0 else 'fx-%s.spc' % sys.argv[6]), sys.argv[3], parts, [q > 0, fx >= 0, max(fx, 0)])
    elif sys.argv[2] == 'finish':                  # ROM finish DRIVER DATADIR GAMEDIR SNESDIR: files for tools/pack.py, tables for both processors
        driver, data, game, snes = sys.argv[3:7]

        files = {}

        def packets(name, *parts, begin=None, order=None):
            """for the console: so many times three bytes, 0, where to, themselves; or, 2 bytes instead of 0: where they are; 0. + 128: the effect can begin: the rest comes faster than it is played"""
            files[name] = [(at, bytes(x) + bytes(-len(x) % 3)) for at, x in parts], begin, order

        def written():
            known, refs, saved = collections.defaultdict(list), [], 0
            for name, (parts, begin, order) in files.items():
                b, begun = bytearray(), begin is None
                for at, x in parts:
                    i = 0
                    while i < len(x):
                        best = 0, None
                        for f, p, end in known.get(x[i:i + 12], ()):
                            src = b if f == name else done[f]
                            n = 12
                            while n < 60 and p + n < end and i + n < len(x) and src[p + n] == x[i + n]:
                                n += 1
                            if n // 3 * 3 > best[0]:
                                best = n // 3 * 3, (f, p)
                        n = min(60, len(x) - i)
                        if best[0] < 24:                    # up to where something known begins
                            best = 0, None
                            for k in range(3, n, 3):
                                if any(p + 24 <= end and (b if f == name else done[f])[p:p + 24] == x[i + k:i + k + 24] for f, p, end in known.get(x[i + k:i + k + 12], ())):
                                    n = k
                                    break
                        n = best[0] or n
                        now = not begun and (at + i if not order else at + i - ECHO if ECHO <= at + i < ECHO + 4096 else at + i - SLOT_B + PART if SLOT_B <= at + i < SLOT_B + 4096 else -99) + n >= begin
                        begun |= now
                        b += struct.pack('<BBH', n // 3 | now << 7, 1 if best[0] else 0, at + i)
                        if best[0]:
                            refs.append((name, len(b)) + best[1])
                            b += bytes(2)
                            saved += n - 2
                        else:
                            k = len(b)
                            b += x[i:i + n]
                            for p in range(k, k + n - 23):
                                known[bytes(b[p:p + 12])].append((name, p, k + n))
                        i += n
                b += b'\0\0'
                done[name] = b
                open(data + '/' + name, 'wb').write(b)
            json.dump(refs, open(data + '/sound.refs.inc', 'w'))
            print('there already:', saved, 'bytes', len(refs))
        done = {}
        read = lambda n: open(OUT + n, 'rb').read()
        j = json.load(open(OUT + 'effects.json'))
        songs = [l.split() for l in open(instr.HERE + '/songs.txt') if l[0] != '#']
        packets('sound.effects', (0xF800, open(driver + '.far', 'rb').read()), (0x200, read('effects.dir')), (EFFECTS, read('effects.bin')))
        for n, l in enumerate(songs):
            packets('sound.song%d' % n, (0x200 + 4 * FIRST_SONG_SAMPLE, read('song%s.dir' % l[0])), (int(sys.argv[7], 0), read('song%s.bin' % l[0])))
        for n, x in enumerate(j['sent']):
            b = read('blob%d.bin' % n)
            starts = [a for a in struct.unpack('<6H', b[:12])[::2] if x[1] <= a < x[1] + len(b)]
            t, tones = read('blob%d.tones' % n), []
            while t:
                a, z = struct.unpack('<HH', t[:4])
                tones.append((a, t[4:4 + z]))
                t = t[4 + z:]
            packets('sound.blob%d' % n, *tones, (x[2], b[:12]), (x[1], b[12:]), begin=min(max(starts + [0]) + 480 if starts else 1 << 20, x[1] + len(b) - 12))
        jingles = [l.split() for l in open(instr.HERE + '/jingles.txt') if l[0] != '#']      # numbers after the effects', their data after the others'
        for n, l in enumerate(jingles):
            b, cut = read('song%s.bin' % l[1]), json.load(open(OUT + 'song%s.cut' % l[1]))
            packets('sound.blob%d' % (n + len(j['sent'])), (0x200 + 4 * FIRST_JINGLE_SAMPLE, read('song%s.dir' % l[1])), (JINGLE, b[:cut['split']]), (ECHO, b[cut['split']:][:PART]), (SLOT_B, b[cut['split'] + PART:]), begin=min(cut['begin'], len(b) - cut['split'] - 12), order=(ECHO, SLOT_B))
            j['blob'].append(n + len(j['sent']))
        jingle0 = len(j['blob']) - len(jingles)
        written()
        open(data + '/sound.driver', 'wb').write(open(driver, 'rb').read())
        # the original's numbers (bank, sound) to ours: 255 none;
        t = [511] * 1024
        flat = {}
        for name, k, b, num, loop, rank in effect_list():
            i = j['ids'].get(name + ('+%d' % k if k else ''))
            if i is None:
                continue
            flat[name, k] = i
            if b < 8:                              # Mario's own code asks for no others
                t[b * 128 + num] = i
        same = {'WAHA': (2, 0x2C, 'WAHA2', 1), 'YIPPEE': (2, 0x2D, 'YIPPEE2', 1), 'WAH2': (2, 0x07, 'POUND_WAH', 1)}
        for b, num, name, n in same.values():
            for k in range(n):
                t[b * 128 + num + k] = flat[name, k]
        loops = sorted({flat[name, k] for name, k, b, num, loop, rank in effect_list() if loop and (name, k) in flat})
        h = '// From tools/sound/convert.py: effects\n#pragma once\nenum { ' + ', '.join('SND_%s = %d' % (n, i) for (n, k), i in flat.items() if k == 0) + ''.join(', SND_%s = %d' % (l[0], jingle0 + n) for n, l in enumerate(jingles)) + ' };\n'
        h += '#define SOUND_NUMBERS { %s }\n' % ', '.join(map(str, t))
        h += '#define SOUND_LOOPS { %s }\n' % ', '.join(str(int(i in loops)) for i in range(len(j['blob'])))
        of = {a: n + 1 for n, l in enumerate(songs) for a in l[1:] if a.islower()}
        h += ''.join('#define SONG_%s %d\n' % (a, n + 1) for n, l in enumerate(songs) for a in l[1:] if a.isupper())
        names = [l.split()[0] for l in open(instr.HERE + '/../levels.txt') if l[0] != '#']
        assert not set(of) - set(names), set(of) - set(names)
        h += '#define SOUND_SONGS { %s }\n' % ', '.join(str(of.get(a, 0)) for a in names)
        open(game + '/sounds.h', 'w', newline='\n').write(h)
        slots = sorted(SLOTS)
        j['sent'] += [('B',)] * len(jingles)
        assert jingle0 + len(jingles) < 511
        open(data + '/sound.inc', 'w', newline='\n').write('; From tools/sound/convert.py\nDRIVER_AT = $%04X\nJINGLES = %d\n.macro EFFECT_BLOBS\n    .byte %s\n.endmacro\n.macro BLOB_SLOTS\n    .byte %s\n.endmacro\n.macro EFFECT_DRIVER\n    .byte %s\n.endmacro\n' % (
            DRIVER, jingle0, ', '.join(map(str, j['blob'])), ', '.join(str(2 * slots.index(x[0])) for x in j['sent']), ', '.join(str(x & 255) for x in j['driver'] + list(range(jingle0, jingle0 + len(jingles))))))
        print(len(songs), 'songs', len(j['blob']), 'effects', len(j['sent']), 'sent;', sum(os.path.getsize(data + '/' + f) for f in os.listdir(data) if f.startswith('sound.')) >> 10, 'KB')
