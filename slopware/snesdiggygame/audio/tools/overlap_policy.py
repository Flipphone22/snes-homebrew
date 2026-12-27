"""Validate authored sparse curves against the source-derived slot roles."""
import json
from pathlib import Path
from role_audit import audit as role_audit

ROOT=Path(__file__).resolve().parents[1]

def compile_policy():
    policy=json.loads((ROOT/'arrangements/overlap.json').read_text())
    depth=json.loads((ROOT/'arrangements/depth.json').read_text())
    assert policy['schema']==1 and policy['segment_steps']==64
    assert policy['entry_cue']=={'order':0,'row':0}
    # Re-read confirmed sources instead of trusting an old report.
    roles=role_audit()
    annotations=json.loads((ROOT/'arrangements/roles.json').read_text())['tracks']
    def tonal_slots(name):
        track=roles['tracks'][name];tonal=set(annotations[name]['tonal_instruments'])
        return [s['slot'] for s in track['slots'] if any(
            tonal.intersection(track['channels'][ch-1]['selected_instruments']) for ch in s['source_channels'])]
    down=[];up=[];reports=[]
    for pair,band in zip(policy['pairs'],depth['pairs'],strict=True):
        assert (pair['from'],pair['to'])==(band['from'],band['to'])
        outgoing=pair['lower_down'];incoming=pair['upper_up']
        assert len(outgoing)==len(incoming)==12
        assert sorted(s for s in outgoing if s is not None)==list(range(6))
        assert sorted(s for s in incoming if s is not None)==list(range(6))
        # Each oscillator must have reached silence before its other song's
        # gain can rise. Actual reuse also observes the DSP delay/new-note gate.
        for s in range(6):assert outgoing.index(s)+1<=incoming.index(s),(pair['from'],s,'overlapping physical voice')
        lower_tonal=tonal_slots(pair['from']);upper_tonal=tonal_slots(pair['to'])
        # Keep a half-second margin between the tonal groups for real gain
        # catch-up, reuse delays and reversals; percussion carries the bridge.
        tonal_gap=min(incoming.index(s)*64 for s in upper_tonal)-max((outgoing.index(s)+1)*64 for s in lower_tonal)
        assert tonal_gap>=64,(pair['from'],'insufficient separation between tonal groups')
        rows=[]
        for progress in range(769):
            lo=[max(0,min(64,(outgoing.index(s)+1)*64-progress)) for s in range(6)]
            hi=[max(0,min(64,progress-incoming.index(s)*64)) for s in range(6)]
            assert not(any(lo[s] for s in lower_tonal) and any(hi[s] for s in upper_tonal)),(pair['from'],progress,'unapproved tonal overlap')
            rows.append(dict(progress=progress,lower=lo,upper=hi))
        reports.append(dict(from_song=pair['from'],to_song=pair['to'],lower_tonal_slots=lower_tonal,
            upper_tonal_slots=upper_tonal,tonal_gap_steps=tonal_gap,curves=rows))
        down.extend(255 if s is None else s for s in outgoing)
        up.extend(255 if s is None else s for s in incoming)
    return policy,roles,down,up,reports

def test_case(pair_index):
    policy,roles,_,_,_=compile_policy();pair=policy['pairs'][pair_index]
    annotations=json.loads((ROOT/'arrangements/roles.json').read_text())['tracks']
    instruments={};base=0
    for name in ('devhell2','devhell1','ognomo-7basement','my-street'):
        for i in annotations[name]['tonal_instruments']:instruments[base+i]=True
        for i in annotations[name]['percussion_instruments']:instruments[base+i]=False
        base+=len(roles['tracks'][name]['instruments'])
    return ',lower_end={'+','.join(str((pair['lower_down'].index(s)+1)*64) for s in range(6))+'},upper_start={'+','.join(str(pair['upper_up'].index(s)*64) for s in range(6))+'},tonal={'+','.join('['+str(k)+']='+str(v).lower() for k,v in instruments.items())+'},policy_file='+json.dumps((ROOT/'tests/depth_policy.lua').as_posix())

if __name__=='__main__':
    policy,roles,down,up,reports=compile_policy()
    dest=ROOT/'build/overlap-policy.json'
    dest.write_text(json.dumps(dict(status=policy['status'],pairs=reports),indent=2)+'\n')
    print('PASS physical sparse-curve schedules and tonal separation:',len(down),'segments;',dest)
