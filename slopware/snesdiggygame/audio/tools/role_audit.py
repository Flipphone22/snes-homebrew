"""Inspect original XM role annotations without changing conversion or playback."""
import collections,json
from pathlib import Path
from xm import read_xm
from convert import ROOT,RESEARCH

def audit():
    config=json.loads((ROOT/'arrangements/roles.json').read_text())
    report={'status':config['status'],'counting':'Note attacks in linear order-list traversal; E6 repeats and effect-produced pitches are not expanded.','tracks':{}}
    selection=json.loads((RESEARCH/'music-selection.json').read_text())['music']
    for entry in selection:
        name=entry['id'];module=read_xm(RESEARCH/entry['source']);roles=config['tracks'][name]
        assert module['sha256']==entry['sha256']
        assert len(roles['source_channel_roles'])==module['channels']
        tonal=set(roles['tonal_instruments']);percussion=set(roles['percussion_instruments'])
        assert not tonal&percussion
        current=[0]*module['channels'];counts=[collections.Counter() for _ in current];notes=[[] for _ in current]
        selected=[set() for _ in current]
        for p in module['orders']:
            for row in module['patterns'][p]:
                for ch,(n,ins,vol,fx,param) in enumerate(row):
                    if ins:
                        assert ins in tonal|percussion,(name,ch+1,ins,'unclassified instrument selection')
                        current[ch]=ins;selected[ch].add(ins)
                    if 1<=n<=96:
                        assert current[ch] in tonal|percussion,(name,ch+1,current[ch],'unclassified instrument')
                        counts[ch][current[ch]]+=1;notes[ch].append(n)
        channels=[]
        for ch in range(module['channels']):
            channels.append(dict(channel=ch+1,role=roles['source_channel_roles'][ch],attacks=len(notes[ch]),
                xm_note_range=[min(notes[ch]),max(notes[ch])] if notes[ch] else [],
                raw_note_classes=dict(collections.Counter((n-1)%12 for n in notes[ch])),instruments=dict(counts[ch]),selected_instruments=sorted(selected[ch])))
        arrangement=json.loads((ROOT/'arrangements'/f'{name}.json').read_text())
        slots=[]
        for slot,source in enumerate(arrangement['slots']):
            sources=source['sources'] if isinstance(source,dict) else [] if source is None else [source]
            slots.append(dict(slot=slot,source_channels=sources,roles=[channels[ch-1]['role'] for ch in sources]))
        instruments=[dict(index=i+1,name=ins['name'],samples=[{k:s[k] for k in ('name','length','loop_type','relative_note')} for s in ins['samples']]) for i,ins in enumerate(module['instruments'])]
        report['tracks'][name]=dict(source_sha256=module['sha256'],bpm=module['bpm'],speed=module['speed'],channels=channels,slots=slots,instruments=instruments)
    path=ROOT/'build/role-audit.json';path.parent.mkdir(exist_ok=True);path.write_text(json.dumps(report,indent=2)+'\n')
    print('Validated original source hashes and classified every used instrument:',path)
    return report

if __name__=='__main__':audit()
