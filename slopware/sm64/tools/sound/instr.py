"""From the original's samples and notes to the SNES's: shorter samples in BRR, hardware envelopes."""
import ctypes
import os

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.expanduser('~/sm64sa1/sound/')
_so = OUT + 'brr.so'
if not os.path.exists(_so) or os.path.getmtime(_so) < os.path.getmtime(HERE + '/brr.c'):
    t = _so + str(os.getpid())
    assert os.system('gcc -O2 -shared -fPIC -o %s %s/brr.c' % (t, HERE)) == 0
    os.replace(t, _so)
_lib = ctypes.CDLL(_so)


def encode(x, loop):
    x = np.ascontiguousarray(np.clip(x, -32700, 32700), np.float32)
    out = np.zeros(len(x) // 16 * 9, np.uint8)
    _lib.brr_encode(x.ctypes.data_as(ctypes.c_void_p), len(x), loop, out.ctypes.data_as(ctypes.c_void_p))
    return out.tobytes()


def decode(b):
    a = np.frombuffer(b, np.uint8).copy()
    out = np.zeros(len(a) // 9 * 16, np.int16)
    _lib.brr_decode(a.ctypes.data_as(ctypes.c_void_p), len(a) // 9, out.ctypes.data_as(ctypes.c_void_p))
    return out


def resample(x, ratio, n):
    """x at places k / ratio, k < n, without aliases; beyond its end: zeros"""
    N = 1
    while N < len(x) + 4096:
        N *= 2
    if ratio < 1:
        f = np.fft.rfft(np.concatenate([x, np.zeros(N - len(x))]))
        c = ratio * (N / 2)
        w = np.clip((c - np.arange(len(f))) / (c * .08) + .5, 0, 1)
        x = np.fft.irfft(f * w, N)
    p = np.arange(n) / ratio
    i = np.floor(p).astype(int)
    fr = p - i
    i = np.clip(i, 0, len(x) - 3)
    a, b, c, d = x[np.maximum(i - 1, 0)], x[i], x[i + 1], x[i + 2]
    return b + .5 * fr * (c - a + fr * (2 * a - 5 * b + 4 * c - d + fr * (3 * (b - c) + d - a)))     # cubic


def looped(s, pcm, n):
    """the sample as it is played, n long"""
    if len(pcm) >= n or not s.count:
        return pcm[:n]
    L = s.end - s.start
    return np.concatenate([pcm, np.tile(pcm[s.start:s.end], (n - len(pcm)) // L + 1)])[:n]


def rms(x, w):
    c = np.concatenate([[0], np.cumsum(np.asarray(x, float) ** 2)])
    i = np.arange(len(x))
    a, b = np.maximum(i - w // 2, 0), np.minimum(i + w // 2 + 1, len(x))
    return np.sqrt((c[b] - c[a]) / (b - a) + 1)


def find_loop(x, lo, hi, shortest, longest):
    """(start, end): the end from lo to hi, so that what comes before both is most alike"""
    best = None
    w = min(shortest, 900)
    for e in np.linspace(lo, hi, 7).astype(int):
        a = x[e - w:e]
        ls = np.arange(shortest, min(longest, e - w - 1) + 1)
        if not len(ls):
            continue
        seg = x[e - w - ls[-1]:e]
        N = 1
        while N < len(seg) + w:
            N *= 2
        cc = np.fft.irfft(np.fft.rfft(seg, N) * np.conj(np.fft.rfft(a, N)), N)      # at k: seg[k:k + w] . a
        k = len(seg) - w - ls
        en = np.concatenate([[0], np.cumsum(seg ** 2)])
        r = cc[k] / np.sqrt((en[k + w] - en[k]) * (a @ a) + 1)
        j = int(np.argmax(r + .01 * ls / ls[-1]))
        if best is None or r[j] > best[0]:
            best = r[j], e - ls[j], e
    return best


_gauss = None


def gauss(f):
    """how much the DSP's interpolation leaves of a frequency (1: the sample's rate)"""
    global _gauss
    if _gauss is None:
        t = open(HERE + '/../../ref/snes_spc/snes_spc/SPC_DSP.cpp').read()
        t = t[t.index('gauss [512]'):]
        t = [int(x) for x in t[t.index('{') + 1:t.index('}')].replace('\n', ' ').split(',') if x.strip()]
        k = (np.arange(512) + .5) / 256 - 2
        F = np.linspace(0, .5, 65)
        _gauss = F, np.array([(np.array(t) * np.cos(2 * np.pi * q * k)).sum() for q in F]) / sum(t)
    return np.interp(f, *_gauss)


class Made:
    pass


def make(s, pcm, rate, seconds, freq, shortest=.09):
    """A sample for the SNES. rate: samples of ours for one of the original's; freq: how fast it is mostly played (1: 32000 Hz);
    seconds: how much of it is kept when it is played so. .brr, .loop (block or -1), .rate as it became, .tail(t): how loud the original
    is after what is kept, compared with there"""
    m = Made()
    pcm = pcm.astype(float)
    want = int(seconds * 32000 * freq)
    m.loop = -1
    m.level = None
    if s.count and s.end - s.start < 1.3 * shortest * 32000 * freq and s.end <= want * 1.2:        # its own loop is short
        a, e, x = s.start, s.end, pcm
    elif s.count and want < 60000:
        x = looped(s, pcm, max(want + 9000, s.end))
        sh = int(shortest * 32000 * freq)
        r = find_loop(x, max(int(want * .75), 2 * sh + 1200), max(want, 2 * sh + 1300), sh, int(.35 * 32000 * freq))
        a, e = r[1], r[2]
        # as loud at both ends, then one into the other
        lev = rms(x, 1601)
        x = x[:e].copy()
        g = np.ones(e)
        g[a:e] = np.minimum(lev[e] / lev[a:e], 2)
        g[max(0, a - 1200):a] = np.linspace(1, g[a], min(1200, a))
        x *= g
        n = min((e - a) // 2, a, 1500)
        f = np.sqrt(np.linspace(0, 1, n))
        cor = x[e - n:e] @ x[a - n:a] / np.sqrt((x[e - n:e] @ x[e - n:e]) * (x[a - n:a] @ x[a - n:a]) + 1)
        f = np.linspace(0, 1, n) if cor > .5 else f
        x[e - n:e] = x[e - n:e] * (np.linspace(1, 0, n) if cor > .5 else np.sqrt(np.linspace(1, 0, n))) + x[a - n:a] * f
        full = looped(s, pcm, max(e * 4, 90000))
        lv = rms(full, 3201)
        m.level = (e, lv / lv[min(a + (e - a) // 2, len(lv) - 1)] )
    else:
        a = None
        x = pcm[:min(len(pcm), want)].copy()
        n = min(400, len(x) // 4)
        if len(x) < len(pcm):
            n = min(3000, len(x) // 3)
        x[-n:] *= np.linspace(1, 0, n) ** 2
    if a is not None:
        L = max(16, round((e - a) * rate / 16) * 16)
        m.rate = L / (e - a)
        lead = a * m.rate
        pad = int(-lead // 1 % 16)
        first = int(np.ceil(lead)) + pad
        first += -first % 16
        n = first + L
        off = first - lead                                    # zeros first, so that the loop begins with a block
        y = np.zeros(n)
        ext = np.concatenate([x[:e], x[a:a + 4000] if e - a >= 4000 else np.tile(x[a:e], 4000 // (e - a) + 1)[:4000]])
        k0 = int(np.ceil(off))
        z = resample(np.concatenate([np.zeros(64), ext]), m.rate, n - k0 + int(64 * m.rate) + 2)
        p = np.arange(n) - off + 64 * m.rate
        i = np.clip(np.floor(p).astype(int), 0, len(z) - 2)
        y = np.where(p < 0, 0, z[i] * (1 - (p - np.floor(p))) + z[i + 1] * (p - np.floor(p)))
        m.loop = first // 16
    else:
        m.rate = rate
        n = int(np.ceil(len(x) * rate / 16)) * 16
        y = resample(x, rate, n)
        y[int(len(x) * rate):] = 0
    # the DSP's interpolation takes highs away: they are made louder first, as far as that goes
    pad = np.zeros(256)
    z = np.concatenate([pad, y, np.tile(y[m.loop * 16:], 256 // (n - m.loop * 16) + 1)[:256] if m.loop >= 0 else pad])
    f = np.fft.rfftfreq(len(z))
    y = np.fft.irfft(np.fft.rfft(z) * np.minimum(1 / gauss(f), 2.4), len(z))[256:256 + n]
    if m.loop < 0:
        y[-16:] *= np.linspace(1, 0, 16)
    pk = np.abs(y).max()
    m.gain = min(30000 / pk, 4.) if pk else 1       # louder in the sample, less in the volume: BRR's noise is less so
    m.brr = encode(y * m.gain, m.loop * 16 if m.loop >= 0 else -1)
    m.n = n
    return m


# ---------------------------------------------------------------- envelopes
PERIOD = [0, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80, 64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1]
_exp = [2047]
while _exp[-1] > 0:
    _exp.append(_exp[-1] - ((_exp[-1] - 1) >> 8) - 1)
_exp = np.array(_exp, float)


def fall(rate, level, t):
    """the exponential decrease from level, t samples on"""
    if rate == 0:
        return np.full(len(t), float(level))
    at = int(np.searchsorted(-_exp, -level))
    return _exp[np.minimum(at + (t / PERIOD[rate]).astype(int), len(_exp) - 1)]


def adsr_curve(ar, dr, sl, sr, t):
    r = 1 if ar == 15 else None
    ta = 2 if r else 64 * PERIOD[ar * 2 + 1]
    top = 2047.
    out = np.where(t < ta, top * t / ta, 0)
    k = t >= ta
    d = fall(dr * 2 + 16, top, t[k] - ta)
    lim = (sl + 1) * 256
    if sl < 7:
        n = np.count_nonzero(_exp > lim)
        td = n * PERIOD[dr * 2 + 16]
        q = t[k] - ta
        d = np.where(q < td, d, fall(sr, _exp[n], np.maximum(q - td, 0)))
    else:
        d = fall(sr, top, t[k] - ta)
    out[k] = d
    return out / 2047


GRID = np.unique(np.concatenate([np.arange(0, 12), np.geomspace(12, 2400, 48)]).astype(int))      # updates (240 a second) at which envelopes are compared
_all = None


def _curves():
    """every envelope the chip has, in dB, at GRID"""
    global _all
    if _all is None:
        f = OUT + 'adsr3.npz'
        if not os.path.exists(f):
            t = (GRID + .5) * 32000 / 240
            c, k = [], []
            for ar in range(5, 16):
                for sl in range(8):
                    for dr in (range(8) if sl < 7 else [7]):
                        for sr in range(32):
                            c.append(20 * np.log10(np.maximum(adsr_curve(ar, dr, sl, sr, t), .01)))
                            k.append((0x80 | dr << 4 | ar, sl << 5 | sr))
            t = OUT + 'adsr%d.npz' % os.getpid()
            np.savez(t, c=np.array(c, np.float32), k=np.array(k))
            os.replace(t, f)
        z = np.load(f)
        _all = z['c'], z['k']
    return _all


def fit(curve, weight):
    """curve: how loud, 0 to 1, at GRID (as far as it goes): the best (adsr1, adsr2, its top, error in dB)"""
    c, k = _curves()
    n = len(curve)
    pk = curve.max()
    want = 20 * np.log10(np.maximum(curve / pk, .01))
    e = ((c[:, :n] - want.astype(np.float32)) ** 2) @ weight.astype(np.float32)
    i = int(np.argmin(e))
    return int(k[i][0]), int(k[i][1]), pk, float(np.sqrt(e[i] / weight.sum()))


def release_rate(seconds):
    """GAIN: the exponential decrease that is at -24 dB after so long"""
    n = np.count_nonzero(_exp > 2047 * 10 ** (-24 / 20))
    return min(range(1, 32), key=lambda r: abs(np.log(n * PERIOD[r] / 32000 / max(seconds, .004))))
