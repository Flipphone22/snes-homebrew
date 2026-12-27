"""Measure all selected banks without pretending unarranged songs can play."""
import hashlib, json
from convert import ROOT, RESEARCH, encode_sequence
from samples import compile_bank
from xm import read_xm
from events import encode_rows

def measure():
    out=ROOT/'build/sample-budgets';out.mkdir(parents=True,exist_ok=True)
    rows=[]
    for track in json.loads((RESEARCH/'music-selection.json').read_text())['music']:
        module=read_xm(RESEARCH/track['source'])
        if module['sha256']!=track['sha256']:raise ValueError('source hash differs from confirmed selection')
        dest=out/track['id']
        samples,size=compile_bank(module,track['id'],dest)
        seq=encode_sequence(module);(dest/'source-sequence.dcn').write_bytes(seq)
        row=dict(track=track['id'],sha256=module['sha256'],samples_bytes=size,
            source_sequence_bytes=len(seq),compact_event_bytes=sum(len(encode_rows(p)) for p in module['patterns']),samples=samples,
            sample_bank_sha256=hashlib.sha256((dest/'samples.brr').read_bytes()).hexdigest())
        (dest/'report.json').write_text(json.dumps(row,indent=2)+'\n');rows.append(row)
        print(row['track'],'BRR',size,'source sequence',len(seq),'compact events',row['compact_event_bytes'],'bytes')
    report={'sample_policy_sha256':hashlib.sha256((ROOT/'sample-policy.json').read_bytes()).hexdigest(),
        'tracks':rows,'all_sample_bytes':sum(r['samples_bytes'] for r in rows),
        'all_source_sequence_bytes':sum(r['source_sequence_bytes'] for r in rows),
        'all_compact_event_bytes':sum(r['compact_event_bytes'] for r in rows),
        'adjacent_pairs':[{'tracks':[a['track'],b['track']],
            'samples_bytes':a['samples_bytes']+b['samples_bytes'],
            'source_sequence_bytes':a['source_sequence_bytes']+b['source_sequence_bytes'],
            'compact_event_bytes':a['compact_event_bytes']+b['compact_event_bytes']}
            for a,b in zip(rows,rows[1:])],
        'status':'asset measurements only; excludes code, stacks, directory, state and automation tables. Eight-channel sequences are unarranged source inspection data. Sample-quality acceptance is pending.'}
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    return report

if __name__=='__main__':measure()
