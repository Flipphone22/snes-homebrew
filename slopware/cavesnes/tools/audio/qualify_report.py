"""Join already executed evidence only after verifying every artifact fingerprint."""
from pathlib import Path
import csv
import hashlib
import json

ROOT=Path(__file__).resolve().parents[2]


def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()


def qualify():
    out=ROOT/'out/audio-faithful'
    build=json.loads((out/'build.json').read_text())
    survey=json.loads((out/'survey.json').read_text())
    driver=json.loads((ROOT/'out/audio-driver/driver.json').read_text())
    smoke=json.loads((out/'smoke/smoke.json').read_text())
    reference=json.loads((ROOT/'out/audio-it-reference/reference.json').read_text())
    digest=sha(ROOT/'out/audio-driver/driver.bin')
    assert digest==driver['driver_sha256']==build['driver_sha256']==build['tests']['driver_sha256']==smoke['driver_sha256']==survey['driver_sha256']
    assert sha(ROOT/'tools/smconv-faithful/smconv')==build['converter_sha256']==build['tests']['converter_sha256']==survey['converter_sha256']
    assert sha(ROOT/'audio/driver/sm_spc.asm')==driver['source_sha256']
    assert driver['baseline_exact'] and reference['status']=='passed'
    for name,digest in reference['fixture_sha256'].items():
        assert sha(ROOT/'out/audio-tests'/(name+'.it'))==digest,('stale IT reference fixture',name)
    rendered={r['song']:r for r in smoke['songs']}
    patterns=json.loads((out/'patterns.json').read_text())
    assert patterns==build['patterns'] and patterns['status']=='passed'
    checked={r['song']:r for r in patterns['songs']}
    assert set(rendered)=={r['song'] for r in survey['songs'] if r['status']=='converted'}
    assert set(checked)==set(rendered)
    for row in survey['songs']:
        assert sha(Path(row['source']))==row['source_sha256']
        if row['status']!='converted':continue
        evidence=rendered[row['song']]
        assert sha(Path(row['bank']))==row['bank_sha256']==evidence['bank_sha256']
        assert row['source_sha256']==evidence['source_sha256']
        assert row['source_sha256']==checked[row['song']]['source_sha256']
        assert sha(out/'smoke'/(row['song']+'.spc'))==checked[row['song']]['spc_sha256']
        row['execution_smoke']=evidence
    build['it_reference']=reference
    build['qualification']='All accepted-bank hashes, source hashes, regression tests and eight-second music renders match this driver/converter.'
    (out/'build.json').write_text(json.dumps(build,indent=2)+'\n')
    (out/'survey.json').write_text(json.dumps(survey,indent=2)+'\n')
    with (out/'survey.csv').open('w',newline='') as file:
        w=csv.writer(file)
        w.writerow(['song','status','SPC render','IT note channels','permanently free voices','free count','stock SFX free voices','stock SFX free count','SPC free bytes','errors'])
        for r in survey['songs']:
            w.writerow([r['song'],r['status'],'8 seconds passed' if r.get('execution_smoke') else 'not qualified',
                        r.get('note_channels'),r.get('permanently_free_voices'),r.get('permanently_free_count'),
                        r.get('safe_stock_sfx_voices'),r.get('safe_stock_sfx_count'),r.get('spc_bytes',{}).get('free'),
                        ' | '.join(r.get('errors',[]))])
    print('Qualified',len(rendered),'accepted songs;',len(survey['songs'])-len(rendered),'explicitly blocked')


if __name__=='__main__':qualify()
