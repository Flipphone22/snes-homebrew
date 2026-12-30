"""Provenance for the mandatory PCM-to-BRR Gaussian compensation paths."""
import re

POLICY = 'brrtools-treble-unity-v1+fixed-pitch-inverse-v1'

def inspect(log):
    matches = re.findall(r'gaussian: policy=brrtools-treble-unity-v1 frames=(\d+) peak=([\d.]+) headroom=([\d.]+)', log)
    assert matches, 'conversion has no Gaussian compensation evidence; regenerate its BRR'
    rows = [dict(frames=int(n), peak=float(p), headroom=float(h)) for n,p,h in matches]
    return dict(policy=POLICY, sources=len(rows), minimum_headroom=min(r['headroom'] for r in rows),
                headroom_reductions=sum(r['headroom'] < 1 for r in rows))
