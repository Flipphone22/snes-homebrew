"""Conversion feasibility artifacts. Native packet v0 is not yet a runtime ABI.

Retains complete orders, every pattern row, envelopes, auto-vibrato, note maps,
source effect commands and PCM tuning. This does NOT yet claim native playback.
"""
import argparse, json, struct
from pathlib import Path
from xm import read_xm
from samples import compile_bank
from arrange import apply_arrangement
ROOT=Path(__file__).resolve().parents[1]
RESEARCH=ROOT.parent/'research/audio'

def encode_sequence(module):
    """Lossless sparse source-channel inspection format (not a runtime ABI)."""
    patterns=[]
    for rows in module['patterns']:
        data=bytearray(struct.pack('<H',len(rows)))
        for events in rows:
            nonempty=[(ch,event) for ch,event in enumerate(events) if any(event)]
            data.append(len(nonempty))
            for ch,event in nonempty:data.extend([ch,*event])
        patterns.append(bytes(data))
    order_bytes=bytes(module['orders']);seq=bytearray(b'DCN0')
    seq.extend(struct.pack('<HHHHHH',module['channels'],module['speed'],module['bpm'],module['restart'],len(order_bytes),len(patterns)))
    seq.extend(order_bytes);offset=len(seq)+4*len(patterns)
    for pattern in patterns:seq.extend(struct.pack('<I',offset));offset+=len(pattern)
    for pattern in patterns:seq.extend(pattern)
    return bytes(seq)

def convert(track):
    selection=json.loads((RESEARCH/'music-selection.json').read_text())['music']
    selected=next(x for x in selection if x['id']==track)
    module=read_xm(RESEARCH/selected['source'])
    if module['sha256']!=selected['sha256']:raise ValueError('source hash differs from confirmed selection')
    arrangement=json.loads((ROOT/'arrangements'/f'{track}.json').read_text())
    adapted,arrangement_audit=apply_arrangement(module,arrangement)
    effects={};volumes={}
    for order,pattern in enumerate(module['orders']):
        for row,events in enumerate(module['patterns'][pattern]):
            for channel,(note,ins,vol,fx,param) in enumerate(events,1):
                where=f'{track}: order {order} pattern {pattern} row {row} channel {channel}'
                if fx or param:
                    effects.setdefault(f'{fx:02X}',[]).append([order,pattern,row,channel,param])
                    supported=fx in (1,2) or (track=='ognomo-7basement' and (fx in (3,8) or (fx==14 and param>>4==13)))
                    if track=='my-street':supported=fx in (3,4,16,17) or (fx==14 and param>>4 in (6,13))
                    if not supported:raise ValueError(where+f': effect {fx:02X}{param:02X} unsupported by converter')
                if vol>=0x60 and not (track=='ognomo-7basement' and vol==0xa1):raise ValueError(where+f': volume operation {vol:02X} unsupported')
                if vol:volumes[f'{vol:02X}']=volumes.get(f'{vol:02X}',0)+1
    # Offset table followed by length-delimited sparse rows. All original
    # channels remain represented; the arrangement only assigns hardware slots.
    seq=encode_sequence(module)
    out=ROOT/'build/converted'/track;out.mkdir(parents=True,exist_ok=True)
    (out/'sequence.dcn').write_bytes(seq)
    arranged=encode_sequence(adapted);(out/'arranged-sequence.dcn').write_bytes(arranged)
    (out/'arrangement-audit.json').write_text(json.dumps(arrangement_audit,indent=2)+'\n')
    samples,bank_bytes=compile_bank(module,track,out)
    report={'track':track,'source_sha256':module['sha256'],'arrangement':arrangement,
        'linear_periods':module['linear'],'orders':module['orders'],'sequence_bytes':len(seq),
        'arranged_sequence_bytes':len(arranged),
        'brr_bytes':bank_bytes,'samples':samples,'effects_with_locations':effects,'volume_values':volumes,
        'status':'conversion feasibility only; native playback and reference validation pending'}
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(track,'complete sequence',len(seq),'BRR',bank_bytes,'bytes; runtime validation pending')
    return report

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('tracks',nargs='*',default=['devhell2','devhell1'])
    for track in p.parse_args().tracks:convert(track)
