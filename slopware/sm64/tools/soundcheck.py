"""soundcheck.py REQUESTS WAV EFFECTDIR effects.json: is each effect that the game asked for in what the console played? (a build without music)"""
import json
import os
import re
import sys
import wave
import numpy as np


def read(name):
    w = wave.open(name)
    a = np.frombuffer(w.readframes(-1), '<i2').reshape(-1, w.getnchannels()).astype(float).sum(1)
    n = int(len(a) * 16000 / w.getframerate())      # both to 16 kHz, smoothed first
    k = np.hanning(9 if w.getframerate() > 40000 else 7)
    a = np.convolve(a, k / k.sum(), 'same')
    return np.interp(np.arange(n) * w.getframerate() / 16000, np.arange(len(a)), a)


ids = {v: k for k, v in json.load(open(sys.argv[4]))['ids'].items()}
asked = {}
for l in open(sys.argv[1], errors='replace'):
    m = re.match(r'SOUND (\d+) (\d+)', l)
    if m:
        asked.setdefault(int(m.group(1)), []).append(int(m.group(2)))
y = read(sys.argv[2])
size = 1 << int(np.ceil(np.log2(len(y) + 8000)))
Y = np.fft.rfft(y, size)
power = np.concatenate([[0], np.cumsum(y * y)])
out = []
for n, loud in sorted(asked.items()):
    f = '%s/fx-%s.wav' % (sys.argv[3], ids[n])
    if not os.path.exists(f):
        out.append('%s x%d ?' % (ids[n], len(loud)))
        continue
    x = read(f)
    s = np.flatnonzero(np.abs(x) > np.abs(x).max() * .05)[0]
    x = x[s:s + 2400]                               # its first 150 ms
    c = np.fft.irfft(Y * np.conj(np.fft.rfft(x, size)), size)[:len(y) - len(x)]
    e = np.sqrt((power[len(x):len(x) + len(c)] - power[:len(c)]) * (x * x).sum()) + 1e5
    c = c / e
    best = c.max()
    k = int(c.argmax())
    out.append('%s x%d %.2f at %.1fs, %+.0f dB' % (ids[n], len(loud), best, k / 16000, 10 * np.log10((power[k + len(x)] - power[k] + 1) / (x * x).sum())))
print('; '.join(out))
