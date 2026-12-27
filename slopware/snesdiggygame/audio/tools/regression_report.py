"""Collect successful emulator runs, rejecting stale ROM/SPC evidence."""
import argparse,csv,hashlib,json,uuid
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'build'
PAIRS=[(0,1),(1,0),(1,2),(2,1),(2,3),(3,2)]

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(path):return json.loads(path.read_text())
def metrics(path):
    values={}
    for line in path.read_text().splitlines():
        key,value=line.split('=',1)
        try:value=float(value) if '.' in value else int(value)
        except ValueError:pass
        values[key]=value
    return values

def collect(host,with_held=False):
    rom=BUILD/('audio-lab-vbcc.sfc' if host=='vbcc' else 'audio-lab.sfc')
    rom_hash=digest(rom);engine_hash=digest(BUILD/'engine.spc')
    build=read(BUILD/'build-report.json');payload=build['payload']
    assert digest(BUILD/'payload.bin')==payload['sha256']
    assert rom.read_bytes()[0xff80:0xff80+payload['bytes']]==(BUILD/'payload.bin').read_bytes()
    report=dict(schema=1,host=host,rom_sha256=rom_hash,engine_sha256=engine_hash,payload=payload,
        software_stack_gap_bytes=0xf600-payload['end_including_bss'],checks={},
        scope='Recorded emulator execution and captures; conversion unit tests run separately in test.py. Does not certify musical overlap or listening acceptance.',
        listened=False)
    artifact=read(BUILD/'artifact-audit.json');assert artifact['engine_sha256']==engine_hash
    report['artifact_audit']=artifact
    def case(out):
        provenance=read(out/'provenance.json');run=provenance.get('run',provenance.get('run_id'))
        assert provenance['rom_sha256']==rom_hash,(out,'stale host ROM')
        if 'engine_sha256' in provenance:assert provenance['engine_sha256']==engine_hash,(out,'stale SPC engine')
        result=(out/'result.txt').read_text()
        assert result.startswith('run='+run+'\nPASS ') and '\nFAIL ' not in result,(out,'unsuccessful result')
        item=dict(output=str(out),provenance_sha256=digest(out/'provenance.json'),result=result)
        if (out/'capture.spc').exists():assert digest(out/'capture.spc')==engine_hash
        if (out/'transition-capture.json').exists():
            capture=read(out/'transition-capture.json');replay=capture['replay']
            assert replay['commands']==replay['acknowledged'] and replay['final_status']==0
            assert capture['spc_sha256']==engine_hash and digest(out/'transition.wav')==capture['wav_sha256']
            item['capture']={k:capture[k] for k in ('wav_sha256','peak','rms','listened')}
            item['capture']['replay']=replay
        return item,provenance
    for kind,prefix in [('protocol','run'),('native','native-run'),('controls','controls-run'),('status','status-run'),('sfx','sfx-run'),('load','load-run')]:
        out=Path((BUILD/('latest-'+prefix+'-'+host+'.txt')).read_text().strip());item,provenance=case(out)
        if kind=='protocol':
            capture=read(out/'capture.json')
            assert digest(Path(capture['command'][1]))==capture['spc_sha256']
            assert digest(out/'diagnostic.wav')==capture['wav_sha256']
            item['capture']=capture
        elif kind=='native':
            reference=read(out/'reference-check.json');assert reference['error_count']==0
            assert reference['compared_voice_ticks']>100000 and reference['compared_hardware_voice_ticks']>80000
            captures=provenance['captures'];assert len(captures)==32
            for capture in captures:
                assert digest(Path(capture['command'][1]))==capture['spc_sha256'],(out,'stale song snapshot')
                assert digest(Path(capture['command'][2]))==capture['wav_sha256']
            item['reference']={k:v for k,v in reference.items() if k not in ('compiler_command','reference')}
            item['metrics']=metrics(out/'native-state.txt');item['captures']=captures
        elif kind=='status':item['metrics']=metrics(out/'status-state.txt')
        elif kind in ('sfx','load'):item['metrics']=read(out/(kind+'-state.json'))
        report['checks'][kind]=item
    for kind in ('context','depth'):
        path=Path((BUILD/('latest-'+kind+'-suite-'+host+'.txt')).read_text().strip());suite=read(path)
        assert suite['host']==host
        assert [(r['from_song'],r['to_song']) for r in suite['runs']]==PAIRS
        runs=[]
        for row in suite['runs']:
            out=Path(row['output']);item,_=case(out);item.update(from_song=row['from_song'],to_song=row['to_song'])
            item['metrics']=metrics(out/(kind+'-state.txt'))
            assert item['metrics']['max_pending_ticks']<=16
            if kind=='context':
                reference=read(out/'reference-check.json');assert reference['error_count']==0
                item['reference']={k:v for k,v in reference.items() if k not in ('compiler_command','reference')}
            else:item['fade']=metrics(out/'fade-state.txt')
            runs.append(item)
        report['checks'][kind]=dict(suite=str(path),runs=runs)
    if with_held:
        path=Path((BUILD/('latest-held-suite-'+host+'.txt')).read_text().strip());suite=read(path)
        assert suite['host']==host and suite['full_loop_coverage']
        assert [(r['from_song'],r['to_song']) for r in suite['runs']]==PAIRS
        runs=[]
        for row in suite['runs']:
            out=Path(row['output']);item,provenance=case(out)
            assert provenance['full_loop_coverage']
            item.update(from_song=row['from_song'],to_song=row['to_song'],metrics=read(out/'held-state.json'))
            assert item['metrics']['completed_stages']==6 and item['metrics']['max_pending']<=16
            assert item['metrics']['overlap_checks']>1000
            with (out/'holds.csv').open() as f:holds=list(csv.DictReader(f))
            assert len(holds)==6 and all(int(h['context0_loops'])>=1 and int(h['context1_loops'])>=1 for h in holds)
            from held_loop_audit import audit as audit_held_loops
            item['independent_loop_audit']=audit_held_loops(out)
            item['holds']=holds;runs.append(item)
        report['checks']['held']=dict(suite=str(path),runs=runs)
    report['compiled_engine_sources']=build.get('engine_sources',{})
    report['compiled_arrangements']=build.get('arrangement_sources',{})
    report['working_tree_source_hashes_at_collection']={p.relative_to(ROOT).as_posix():digest(p) for folder in ('engine','host','testrom','arrangements','tests') for p in sorted((ROOT/folder).rglob('*')) if p.is_file() and '__pycache__' not in p.parts}
    dest=BUILD/'regressions';dest.mkdir(exist_ok=True)
    path=dest/(host+'-'+uuid.uuid4().hex+'.json');path.write_text(json.dumps(report,indent=2)+'\n')
    (BUILD/('latest-suite-'+host+'.txt')).write_text(str(path)+'\n')
    print('PASS emulator regression evidence:',path,flush=True)
    return path

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--host',choices=('llvm-mos','vbcc'),default='llvm-mos')
    p.add_argument('--with-held',action='store_true');args=p.parse_args();collect(args.host,args.with_held)
