"""Bind named ROMs, completed regressions and fidelity measurements to hashes."""
import hashlib,json,shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];BUILD=ROOT/'build'

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def entry(p):return dict(path=str(p.resolve()),sha256=digest(p))

def main():
    engine=digest(BUILD/'engine.spc');reports=[];roms=[]
    for host,name,fixed in [('llvm-mos','audio-lab.sfc','audio-lab-fidelity.sfc'),('vbcc','audio-lab-vbcc.sfc','audio-lab-vbcc-fidelity.sfc')]:
        path=Path((BUILD/('latest-suite-'+host+'.txt')).read_text().strip());report=json.loads(path.read_text())
        assert report['engine_sha256']==engine and report['rom_sha256']==digest(BUILD/name),'stale suite'
        assert report['checks']['native']['reference']['error_count']==0
        held=report['checks']['held']['runs'];assert len(held)==6
        for case in held:
            proof=case['independent_loop_audit'];assert len(proof['stages'])==6
            assert all(all(n>=1 for n in s['context_loops']) for s in proof['stages'])
            for source,sha in proof['inputs'].items():assert digest(Path(source))==sha
        shutil.copy2(BUILD/name,BUILD/fixed)
        roms.append(dict(host=host,**entry(BUILD/fixed),bytes=(BUILD/fixed).stat().st_size))
        reports.append(dict(host=host,**entry(path),held_mixes=36,max_pending=max(c['metrics']['max_pending'] for c in held)))
    current_path=BUILD/'fidelity/final-comparison/comparison.json';before_path=BUILD/'fidelity/baseline-comparison-v2/comparison.json'
    current=json.loads(current_path.read_text());before={r['track']:r for r in json.loads(before_path.read_text())['tracks']}
    llvm=json.loads(Path(reports[0]['path']).read_text());native=Path(llvm['checks']['native']['output']).resolve()
    for row in current['tracks']:
        path=Path(row['capture']);assert path.parent.resolve()==native and digest(path)==row['capture_sha256']
    comparisons=[]
    for row in current['tracks']:
        if 'slot' in row:continue
        old=before[row['track']]['metrics'];new=row['metrics'];assert new['spectral_convergence']<old['spectral_convergence']
        comparisons.append(dict(track=row['track'],before=old,after=new))
    for row in comparisons:
        track=row['track'];assert (BUILD/'converted'/track/'samples.brr').read_bytes()==(BUILD/'fidelity/final-brr-benchmark'/(track+'.brr')).read_bytes()
    evidence=[BUILD/p for p in ['build-report.json','vbcc-report.json','artifact-audit.json','sample-audit/report.json','fidelity/brr-dsp-test/report.json','fidelity/final-brr-benchmark/report.json','fidelity/arpeggio-sweep/report.json','fidelity/auditions/report.json']]+[current_path,before_path]
    report=dict(engine_sha256=engine,roms=roms,regressions=reports,evidence=[entry(p) for p in evidence],sample_policy=entry(ROOT/'sample-policy.json'),comparisons=comparisons,
        listened=False,scope='Both complete host regressions including 72 held mixes, independent BRR decoding and saved-context loop replay audits; full original XM versus actual SPC measurements. Six-voice arrangement and sample-rate limitations remain documented in FIDELITY.md.')
    path=BUILD/'fidelity-delivery.json';path.write_text(json.dumps(report,indent=2)+'\n')
    (BUILD/'fidelity-roms.json').write_text(json.dumps(dict(roms=roms,validation=entry(path)),indent=2)+'\n')
    print('PASS exact ROMs, completed regressions and comparison provenance:',path)

if __name__=='__main__':main()
