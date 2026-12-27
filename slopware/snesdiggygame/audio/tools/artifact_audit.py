"""Check linked RAM, resident BRR bindings and both host payloads."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from build import BUILD,digest,symbols
from xm import read_xm

def audit():
    build=json.loads((BUILD/'build-report.json').read_text());sym=symbols(BUILD/'engine.map')
    raw=(BUILD/'engine.spc').read_bytes();ram=raw[256:256+65536]
    assert len(raw)==65920 and raw[0x1016c]==0x20
    end=sym['__payload_end'];assert 0x200<end<=0xf600
    assert sym['__zp_bss_end']<=0xf0 and sym['directory']%256==0
    assert (BUILD/'payload.bin').read_bytes()==ram[0x20:0xf0]+ram[0x200:end]
    assert digest(BUILD/'payload.bin')==build['payload']['sha256']
    code_sources=build['engine_sources']
    for name,sha in code_sources.items():
        if Path(name).suffix in ('.c','.h','.inc','.s','.ld'):assert digest(Path(name))==sha,(name,'source changed since build')
    for name,sha in build['arrangement_sources'].items():assert digest(Path(name))==sha
    for name,sha in build.get('conversion_sources',{}).items():assert digest(Path(name))==sha,(name,'converter changed since build')
    research=ROOT.parent/'research/audio'
    selection={s['id']:s for s in json.loads((research/'music-selection.json').read_text())['music']}
    cursor=0;expected=[];banks=[]
    for name in ('devhell2','devhell1','ognomo-7basement','my-street'):
        selected=selection[name];m=read_xm(research/selected['source']);assert m['sha256']==selected['sha256']
        converted=BUILD/'converted'/name;bank=(converted/'samples.brr').read_bytes()
        report=json.loads((converted/'report.json').read_text());assert report['source_sha256']==m['sha256']
        base=cursor;assert ram[sym['native_brr']+base:sym['native_brr']+base+len(bank)]==bank
        cursor+=len(bank)
        used=[set() for _ in m['instruments']];current=[0]*m['channels']
        for p in m['orders']:
            for row in m['patterns'][p]:
                for ch,(note,ins,vol,fx,param) in enumerate(row):
                    if ins:current[ch]=ins
                    if 1<=note<=96 and current[ch]:
                        instrument=m['instruments'][current[ch]-1]
                        if instrument['samples']:used[current[ch]-1].add(instrument['note_map'][note-1])
        for i,ins in enumerate(m['instruments'],1):
            assert len(used[i-1])<=1
            sample=next(iter(used[i-1]),0)
            entry=next((e for e in report['samples'] if (e['instrument'],e['sample'])==(i,sample)),{'bytes':0})
            if entry['bytes']:
                start=base+entry['start'];loop=base+(entry['loop'] if entry['loop'] is not None else entry['start'])
                size=entry['bytes']
            else:
                start=loop=cursor;size=9;cursor+=9
                assert ram[sym['native_brr']+start:sym['native_brr']+cursor]==bytes([1]+[0]*8)
            address=sym['native_brr']+start;data=ram[address:address+size]
            assert data[-9]&1 and all(not(data[k]&1) for k in range(0,size-9,9))
            assert start<=loop<start+size and (loop-start)%9==0
            assert address+size<=sym['native_brr']+cursor<=sym['__bss_start']
            expected.append(dict(track=name,instrument=i,sample=sample,start=address,loop=sym['native_brr']+loop,bytes=size))
        banks.append(dict(track=name,ram_start=sym['native_brr']+base,bytes=cursor-base,source_sha256=m['sha256'],brr_sha256=digest(converted/'samples.brr')))
    def word(address):return ram[address]+256*ram[address+1]
    for i,entry in enumerate(expected,1):
        assert word(sym['native_sample_starts']+i*2)+sym['native_brr']==entry['start'],entry
        assert word(sym['native_sample_loops']+i*2)+sym['native_brr']==entry['loop'],entry
    native=json.loads((BUILD/'native-data-report.json').read_text())
    assert cursor==native['samples_bytes'] and len(expected)==native['instruments']
    assert sym['directory']+4*(len(expected)+1)<=end
    hosts=[]
    for name in ('audio-lab.sfc','audio-lab-vbcc.sfc'):
        path=BUILD/name;rom=path.read_bytes();payload=(BUILD/'payload.bin').read_bytes()
        assert rom[0xff80:0xff80+len(payload)]==payload,(name,'stale payload')
        hosts.append(dict(file=name,bytes=len(rom),sha256=digest(path)))
    result=dict(engine_sha256=digest(BUILD/'engine.spc'),payload=build['payload'],hosts=hosts,banks=banks,instruments=expected,
        ram=dict(payload_end=end,software_stack_start=0xf600,software_stack_bytes=0x800,gap_bytes=0xf600-end,
            zero_page_end=sym['__zp_bss_end'],directory_start=sym['directory'],directory_bytes=4*(len(expected)+1),
            sample_bytes=cursor,event_bytes=native['patterns_bytes'],diagnostics_start=0xfe00,reserved_start=0xff00),
        scope='Static linked-artifact and source-binding checks. Runtime stack/timer/voice checks are recorded in the emulator suites. All four banks are resident; no runtime streaming budget is assumed.')
    path=BUILD/'artifact-audit.json';path.write_text(json.dumps(result,indent=2)+'\n')
    print('PASS linked sample bindings, protected RAM and both ROM payloads:',path,flush=True)
    return result

if __name__=='__main__':audit()
