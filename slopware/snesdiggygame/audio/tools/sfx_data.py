"""Deterministic, project-authored SFX grains and eight-step sound designs.

No downloaded samples. Small shared BRR loops leave room for all four songs.
The normal build applies the same Gaussian compensation used by the music.
"""
import json
import math
import random
from pathlib import Path
from brr import encode, decode
from samples import pre_emphasize

ROOT = Path(__file__).resolve().parents[1]
NAMES = ('drill-hit', 'rock-break', 'purchase', 'shop-open', 'ore-pickup',
         'rescue', 'jump', 'core-recovered', 'drill-motor', 'jet',
         'equipment', 'blocked', 'station-travel')
# grain, envelope clock shift, eight pitches, eight target volume levels (0..8)
DESIGNS = [
    (1, 2, [3500,2800,2200,1800,1400,1100,900,700], [7,8,6,4,3,2,1,0]),
    (1, 3, [4300,3200,2500,2900,1800,1400,1000,800], [8,7,5,6,4,2,1,0]),
    (0, 3, [2143,2143,2700,2700,3211,3211,4286,4286], [6,6,7,6,7,5,3,0]),
    (0, 2, [1606,1606,2143,2143,2700,2700,2700,2700], [4,6,6,5,4,3,1,0]),
    (4, 3, [3211,3211,4286,4286,4286,4286,4286,4286], [7,8,7,6,4,3,1,0]),
    (0, 4, [2700,2548,2405,2143,1909,1606,1429,1072], [5,6,6,5,4,3,2,0]),
    (0, 2, [900,1100,1350,1600,1900,2100,2300,2450], [3,4,4,4,3,2,1,0]),
    (4, 4, [2143,2700,3211,4286,3211,4286,5400,6422], [6,7,7,8,6,7,5,0]),
    (2, 2, [1000,1020,990,1010,1000,1020,990,1010], [8]*8),
    (3, 2, [2048]*8, [8]*8),
    (5, 2, [1600,1500,1300,1200,1100,1000,900,800], [7,8,5,4,3,2,1,0]),
    (5, 2, [800,760,720,680,640,600,560,520], [4,5,4,3,2,1,0,0]),
    (0, 4, [1072,1350,1606,2143,2700,3211,4286,4286], [3,4,5,6,6,5,3,0]),
]


def generate():
    rng = random.Random(0xD166)
    noise = [rng.uniform(-1, 1) for _ in range(512)]
    def sine(n, harmonics):
        return [sum(a*math.sin(2*math.pi*k*i/n) for k,a in harmonics) for i in range(n)]
    grains = [sine(32, [(1,.72),(2,.18),(3,.1)]),
              [noise[i]*.55+noise[(i-1)%256]*.3+noise[(i-2)%256]*.15 for i in range(256)],
              sine(128, [(1,.38),(3,.22),(7,.17),(13,.1),(19,.06)]),
              [noise[i]*.6+noise[(i-1)%512]*.4 for i in range(512)],
              sine(32, [(1,.65),(3,.22),(7,.13)]),
              sine(64, [(3,.5),(7,.3),(13,.2)])]
    bank = bytearray();offsets=[];reports=[]
    for i, grain in enumerate(grains):
        mean=sum(grain)/len(grain);grain=[x-mean for x in grain]
        # Sustained motor/jet sit behind pickups; no global music-volume change.
        peak = (9500 if i==2 else 8000 if i==3 else 18000)
        pcm=[round(x*peak/max(map(abs,grain))) for x in grain]
        sample=dict(pcm=pcm,loop_type=1,loop_start=0,loop_length=len(pcm))
        sample,processing=pre_emphasize(sample,.7,.65)
        brr,loop=encode(sample['pcm'],0)
        assert loop==0 and len(brr)%9==0
        first=decode(brr);second=decode(brr,(first[-1],first[-2]))
        assert first==second, 'Loop must not depend on decoder history'
        offsets.append(len(bank));bank.extend(brr)
        reports.append(dict(grain=i,frames=len(pcm),bytes=len(brr),pre_emphasis=processing))
    lines=['/* Generated project-authored sound effects. */',
           '#define SFX_GRAINS 6', '#define SFX_COUNT 13']
    def emit(name, values, kind='uint8_t'):
        lines.append(f'static const {kind} {name}[]={{'+','.join(map(str,values))+'};')
    emit('sfx_brr',bank);emit('sfx_offsets',offsets,'uint16_t')
    emit('sfx_grain',[d[0] for d in DESIGNS]);emit('sfx_shift',[d[1] for d in DESIGNS])
    emit('sfx_pitches',[v for d in DESIGNS for v in d[2]],'uint16_t')
    emit('sfx_envelopes',[v for d in DESIGNS for v in d[3]])
    (ROOT/'build/sfx_data.h').write_text('\n'.join(lines)+'\n')
    (ROOT/'build/sfx-data-report.json').write_text(json.dumps(dict(
        source='Project-authored deterministic synthesis; no third-party sample recordings',
        brr_bytes=len(bank),grains=reports,effects=[dict(id=i,name=n,loop=i in (8,9),
        duration_ticks=0 if i in (8,9) else 8<<DESIGNS[i][1]) for i,n in enumerate(NAMES)]),indent=2)+'\n')
    print('Generated',len(NAMES),'SFX designs;',len(bank),'BRR bytes')


if __name__=='__main__':generate()
