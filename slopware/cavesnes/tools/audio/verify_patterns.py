"""Independently decode every packed pattern and compare its semantic IT events."""
from pathlib import Path
import json,hashlib
from itfile import ITFile

ROOT=Path(__file__).resolve().parents[2]
BASE=json.loads((ROOT/'out/audio-driver/driver.json').read_text())['module_base']

def verify(source,spc):
    module=ITFile(source);ram=spc.read_bytes()[256:65792]
    literals=[];references=[];total=0
    for pi,expected in enumerate(module.patterns):
        at=ram[BASE+0xe8+pi]+256*ram[BASE+0x128+pi]
        assert ram[at]+1==len(expected),(source.stem,pi,'rows')
        at+=1;left=0;copy=0;pointer=0;history=[{} for _ in range(8)]
        def byte():
            nonlocal at,left,copy,pointer
            if not left:
                token=ram[at];at+=1;copy=bool(token&128)
                if copy:
                    left=(token&127)+4;pointer=ram[at]+256*ram[at+1];at+=2
                    references.append((pointer,pointer+left))
                else:
                    left=token+1;pointer=at;at+=left;literals.append((pointer,pointer+left))
            value=ram[pointer];pointer+=1;left-=1
            return value
        for row,wanted in enumerate(expected):
            mask=byte();actual=[]
            for channel in range(8):
                if not(mask&(1<<channel)):continue
                flags=byte();event=dict(channel=channel+1)
                for bit,name in enumerate(['note','instrument','volume','effect']):
                    if flags&(16<<bit):
                        history[channel][name]=(byte(),byte()) if bit==3 else byte()
                    if flags&(1<<bit):event[name]=history[channel][name]
                actual.append(event)
            assert actual==sorted(wanted,key=lambda e:e['channel']),(source.stem,pi,row,actual,wanted)
            total+=len(actual)
        assert left==0,(source.stem,pi,'packed token extends beyond pattern')
    for begin,end in references:
        assert any(a<=begin and end<=b for a,b in literals),(source.stem,'reference is not a literal span',begin,end)
    return dict(song=source.stem,patterns=len(module.patterns),events=total,
                source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                spc_sha256=hashlib.sha256(spc.read_bytes()).hexdigest())

def main():
    folder=ROOT/'out/audio-faithful';survey=json.loads((folder/'survey.json').read_text())
    results=[verify(Path(r['source']),folder/'smoke'/(r['song']+'.spc'))
             for r in survey['songs'] if r['status']=='converted']
    report=dict(status='passed',method='independent lossless pattern decoder versus all stored source events',songs=results)
    (folder/'patterns.json').write_text(json.dumps(report,indent=2)+'\n')
    print('All',sum(r['patterns'] for r in results),'patterns /',sum(r['events'] for r in results),'events match their IT source')

if __name__=='__main__':main()
