"""Pack the reference's numeric progression rules; no Flash code is embedded."""
from pathlib import Path
import json,math
ROOT=Path(__file__).resolve().parents[1]
FLAGS={'Unlock':'F_UNLOCK','FastFire':'F_FAST','RapidFire':'F_RAPID','DoubleDamage':'F_DOUBLE_DAMAGE','QuadDamage':'F_QUAD_DAMAGE','DoubleAmmo':'F_DOUBLE_AMMO','QuadAmmo':'F_QUAD_AMMO','LongShot':'F_LONG','InfinateRange':'F_INFINITE','WideShot':'F_WIDE','WiderShot':'F_WIDER','BigBang':'F_BIG','BiggerBang':'F_BIGGER','ClusterExplode':'F_CLUSTER'}
def build():
    rows=json.loads((ROOT/'assets/upgrade_rules.json').read_text())['milestones'];assert len(rows)==58
    lines=['/* Generated factual mechanics table. See assets/upgrade_rules.json. */','const Upgrade upgrade_rules[UPGRADE_COUNT]={']
    lines.extend(f' {{{r["multiplier"]},{r["weapon"]},{FLAGS[r["effect"]]}}},' for r in rows)
    lines.append('};')
    # Same shrinking curve, converted from the reference\'s 25 Hz to 30 Hz.
    times=[max(3,round(((101-i)**2.5/100000*(25*3-3)+3)*30/25)) for i in range(1,101)]
    lines.append('static const uint8_t combo_times[100]={'+','.join(map(str,times))+'};')
    (ROOT/'assets/progression.h').write_text('\n'.join(lines)+'\n')
if __name__=='__main__':build()
