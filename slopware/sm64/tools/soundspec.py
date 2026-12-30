"""soundspec.py EFFECT...: for effects whose pitch slides, so that soundcheck.py's waveforms cannot agree: the spectrum over time (0.6 s) of the effect alone, looked for in
the recordings of the scripts that asked for it, and, as the control, of those that did not"""
import glob, json, os, re, sys, wave
import numpy as np
O = os.path.expanduser('~/sm64sa1/sound/out/')
ids = json.load(open(O + 'effects.json'))['ids']
E = np.unique(np.geomspace(2, 250, 25).astype(int))


def spec(name):
    w = wave.open(name)
    r = w.getframerate()
    a = np.frombuffer(w.readframes(-1), '<i2').reshape(-1, w.getnchannels()).astype(float).sum(1)
    a = np.interp(np.arange(int(len(a) * 16000 / r)) * r / 16000, np.arange(len(a)), np.convolve(a, np.ones(max(1, r // 16000)) / max(1, r // 16000), 'same'))
    a = np.concatenate([a, np.zeros(512)])
    f = np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(a, 512)[::160] * np.hanning(512))) ** 2
    return np.stack([f[:, x:y].sum(1) for x, y in zip(E, E[1:])], 1)


def best(ref, rec):         # how alike the two spectra are (correlation over all bands and moments, 60 dB deep), only where the recording is about as loud: other sounds may lie over it
    n = len(ref); e = np.concatenate([[0], np.cumsum(rec.sum(1))]); top = (0, 0); t = ref.sum(); floor = ref.max() * 1e-4
    x = np.log(ref + floor); x = x - x.mean(); x /= np.sqrt((x * x).sum())
    y = np.log(rec + floor)
    for i in np.flatnonzero(e[n:] - e[:-n] > t * .05):
        z = y[i:i + n]; z = z - z.mean(); c = (x * z).sum() / np.sqrt((z * z).sum() + 1e-9)
        if c > top[0]: top = (c, i)
    return top


recs = {}
for d in sorted(glob.glob('/dev/shm/sm64-snd-*')):
    asked = {int(m) for m in re.findall(r'^SOUND (\d+)', open(d + '/pc.log', errors='replace').read(), re.M)}
    recs[d.split('snd-')[1]] = (asked, spec(d + '/a.wav'))
for n in sys.argv[1:]:
    r = spec(O + 'fx-%s.wav' % n); loud = r.sum(1); s = np.flatnonzero(loud > loud.max() * .01)[0]; r = r[s:s + 60]
    r = r[:np.flatnonzero(r.sum(1) > loud.max() * .001)[-1] + 1]
    yes = {k: best(r, v[1]) for k, v in recs.items() if ids[n] in v[0]}; no = sorted((best(r, v[1])[0] for k, v in recs.items() if ids[n] not in v[0]), reverse=True)
    lv = lambda k, i: 10 * np.log10(recs[k][1][i:i + len(r)].sum() / r.sum())
    print('%-14s asked in %d: %s | not asked (%d): highest %.2f, median %.2f' % (n, len(yes), ' '.join('%s %.2f %+.0fdB' % (k, c, lv(k, i)) for k, (c, i) in sorted(yes.items(), key=lambda t: -t[1][0])[:22]), len(no), no[0], no[len(no) // 2]))
