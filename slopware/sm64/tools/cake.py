#!/usr/bin/env python3
"""cake.py GBA ROM OUT.lz [PREVIEW.png]: the end's picture (levels/ending, 316 x 228) as 256 colours and 128 x 92 points, packed by tools/lz.py: game/screens.c, screen_cake.
What it makes comes from your ROM: keep it to yourself."""
import json
import os
import struct
import subprocess
import sys

import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
gba, rom, out = sys.argv[1:4]
sys.path.insert(0, gba + '/tools')
import import_rom as I  # noqa: E402
W, H = 128, 92
b = open(rom, 'rb').read()
at = json.load(open(gba + '/sm64/assets.json'))['levels/ending/cake.png'][1]['us'][0]
raw = I.mio0_decode(b, at)
raw = np.frombuffer(bytes(raw), '>u2')[:48 * 1600].reshape(12, 4, 20, 80)[:, :, :19, :79].transpose(0, 2, 1, 3).reshape(228, 316)
rgb = np.stack([raw >> 11 & 31, raw >> 6 & 31, raw >> 1 & 31], -1) / 31.
ys, xs = np.linspace(0, 228, H * 8 + 1)[:-1].astype(int), np.linspace(0, 316, W * 8 + 1)[:-1].astype(int)
px = rgb[ys][:, xs].reshape(H, 8, W, 8, 3).mean((1, 3))
flat = px.reshape(-1, 3)
boxes = [flat]
while len(boxes) < 254:
    k = max(range(len(boxes)), key=lambda i: boxes[i].var(0).max() * len(boxes[i]) ** .7 if len(boxes[i]) > 1 else -1)
    q = boxes.pop(k)
    c = q[:, q.var(0).argmax()]
    m = c > c.mean()
    boxes += [q[m], q[~m]]
col = np.array([q.mean(0) for q in boxes])
for _ in range(8):
    a = ((flat[:, None] - col[None]) ** 2).sum(2).argmin(1)
    col = np.array([flat[a == i].mean(0) if (a == i).any() else col[i] for i in range(len(col))])
c5 = np.round(col * 31).astype(int)
a = ((flat[:, None] - c5[None] / 31) ** 2 * [.9, 1.4, .7]).sum(2).argmin(1)
data = struct.pack('<256H', 0, *[int(r) | int(g) << 5 | int(q) << 10 for r, g, q in c5], 0) + (a + 1).astype(np.uint8).tobytes()
open(out + '.raw', 'wb').write(data)
subprocess.run([sys.executable, os.path.dirname(os.path.abspath(__file__)) + '/lz.py', out + '.raw', out], check=True)
if len(sys.argv) > 4:
    from PIL import Image
    Image.fromarray((c5[a].reshape(H, W, 3) * 8).astype(np.uint8)).resize((512, 368), 0).save(sys.argv[4])
