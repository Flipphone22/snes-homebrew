#!/usr/bin/env python3
"""console.py NAME TAG OUTDIR LEVEL:PICTURE...: what the emulated console's screen shows of these pictures of a scripted run (test/play.sh NAME=.. first): PNGs of 256 x 184,
OUTDIR/TAG-LEVEL-PICTURE.png. The screenshot of several that shows the same as the PC's picture (view TAG's .pic) is taken; says how many points differ."""
import glob
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image

name, tag, out = sys.argv[1:4]
H64 = os.path.expanduser('~/sm64sa1')
sys.path.insert(0, 'tools')
src = open('tools/reference.py').read()
NAMES = eval(src[src.index('NAMES = (') + 8:src.index('.split()\nW,') + 8])
want = {}
for s in sys.argv[4:]:
    l, f = map(int, s.split(':'))
    want.setdefault(l, []).append(f)


def run(l):
    d = '/dev/shm/sm64-play-%s-%d' % (name, l)
    v = [int(x.split()[2]) for x in open(d + '/times.txt') if x[0] == 'V']
    at = {f: range(v[f + 1] - 2, v[f + 2] + 6) if f + 2 < len(v) else range(v[f], v[f] + 12) for f in want[l]}
    shots = sorted({x for r in at.values() for x in r})
    subprocess.run(['bash', 'test/play.sh', 'NAME=' + name, 'LEVELS=%d' % l, 'SHOTS=-shots ' + ','.join(map(str, shots))], capture_output=True, env=dict(os.environ, FRAMES='300'))
    files = {int(''.join(c for c in os.path.basename(x) if c.isdigit())): x for x in glob.glob(d + '/0*.p*')}
    for f in want[l]:
        pic = np.frombuffer(open('%s/view%s%d.pic' % (H64, tag, l), 'rb').read()[f * 11776:(f + 1) * 11776], np.uint8).reshape(92, 128)
        area = int(open('%s/view%s%d.log' % (H64, tag, l)).read().split('\n')[f].split()[7], 16)     # he may have gone to another
        p = '%s/%s/%s.' % (H64, 'data-pt9' if tag == '-pt9' else 'data', NAMES[area])
        pal = np.frombuffer(open(p + ('skypal' if os.path.exists(p + 'skypal') else 'pal'), 'rb').read()[:512], '<u2')
        rgb = np.stack([pal & 31, pal >> 5 & 31, pal >> 10 & 31], -1)[pic] * 255 // 31
        solid = pic[24:] < 224       # below the icons, not the sky
        best = None
        for x in at[f]:
            if x in files:
                im = np.array(Image.open(files[x]).convert('RGB')).astype(int)
                for top in (25, 26, 27, 28):
                    q = im[top:top + 184]
                    miss = (np.abs(q[48::2, ::2] - rgb[24:]).max(-1) > 12)[solid].mean()
                    if best is None or miss < best[0]:
                        best = miss, x, top, q
        Image.fromarray(best[3].astype(np.uint8)).save('%s/%s-%d-%d.png' % (out, tag or 'now', l, f))
        print(tag or 'now', l, f, 'frame', best[1], 'top', best[2], '%.2f%% of the points differ' % (best[0] * 100), len(files), flush=True)


with ThreadPoolExecutor(7) as ex:
    list(ex.map(run, want))
