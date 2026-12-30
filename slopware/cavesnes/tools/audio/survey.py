"""Inventory and strictly convert every track, retaining failures in the survey.

Run under WSL after build_driver.py and building tools/smconv-faithful.
Conversion never substitutes silence, drops a channel, or enables an unknown
effect. Existing legacy banks are not considered compatible with this fork.
"""
from pathlib import Path
import argparse
import csv
import hashlib
import json
import os
import re
import subprocess
from itfile import ITFile

ROOT = Path(__file__).resolve().parents[2]


def survey(inputs, output, converter, inventory_only=False):
    output.mkdir(parents=True,exist_ok=True)
    temp=output/'tmp';temp.mkdir(exist_ok=True)
    reports=[]
    for source in inputs:
        report=dict(song=source.stem,source=str(source))
        try:
            module=ITFile(source)
            report.update(module.inventory())
            report['source_sha256']=hashlib.sha256(source.read_bytes()).hexdigest()
            report['status']='inventory-only'
            if not inventory_only:
                staging=output/'staging'/source.stem
                staging.mkdir(parents=True,exist_ok=True)
                stem=staging/source.stem
                for p in staging.iterdir():
                    if p.is_file(): p.unlink()
                command=[str(converter),'-s','-i','-V','-b','3','-o',str(stem),str(source.resolve())]
                result=subprocess.run(command,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                                      env=dict(os.environ,TMPDIR=str(temp.resolve())))
                log=result.stdout.decode(errors='replace')
                (output/(source.stem+'.log')).write_text(log)
                report['command']=command
                report['exit_code']=result.returncode
                report['status']='converted' if result.returncode==0 else 'blocked'
                report['errors']=[re.sub(r'\x1b\[[0-9;]*m','',line) for line in log.splitlines() if 'ERROR:' in line or 'error' in line.lower()]
                physical=re.search(r'Physical voice survey: free mask 0x([0-9A-Fa-f]+); companion mask 0x([0-9A-Fa-f]+)',log)
                if physical:
                    mask,companions=map(lambda v:int(v,16),physical.groups())
                    report.update(permanently_free_voices=[v for v in range(8) if mask&(1<<v)],
                                  permanently_free_count=mask.bit_count(),
                                  safe_stock_sfx_voices=[v for v in (6,7) if mask&(1<<v)],
                                  safe_stock_sfx_count=(mask&0xc0).bit_count(),
                                  stereo_companion_mask=companions,
                                  mapping='Logical channels map directly; stereo planes reserve additional physical voices')
                budget=re.search(r'SPC budget: module=(\d+) sources=(\d+) echo=(\d+) stream=(\d+) free=(-?\d+)',log)
                if budget:
                    report['spc_bytes']=dict(zip(['module','sources','echo','stream','free'],map(int,budget.groups())))
                if result.returncode==0:
                    bank=stem.with_suffix('.bnk')
                    if not bank.exists(): raise ValueError('Converter returned success without a bank')
                    report['bank']=str(bank)
                    report['bank_sha256']=hashlib.sha256(bank.read_bytes()).hexdigest()
                    # Success is attached to a fingerprint, never inferred from a stale file.
                    (staging/'conversion.json').write_text(json.dumps(report,indent=2)+'\n')
        except (ValueError,OSError,IndexError) as error:
            report.update(status='blocked',errors=[str(error)])
        report['has_stock_sfx_voice_capacity']=(report['status']=='converted' and report.get('safe_stock_sfx_count',0)>0)
        report['sfx_memory_note']='Free voices do not certify that additional BRR samples fit; consult SPC free bytes.'
        reports.append(report)
        print(f'{source.stem:22} {report["status"]:14} free={report.get("permanently_free_count")} stock-SFX={report.get("safe_stock_sfx_count")}',flush=True)
    result=dict(schema=1,format='cavesnes-snesmod-v3',
                guarantee='Permanently unused hardware voices under direct IT mapping; all stored patterns examined. Temporary rests are not counted as safe.',
                voice_numbers='DSP voices 0..7; stock resident SFX driver uses voices 6 and 7',
                validation='Converted means strict conversion passed; execution qualification is recorded separately by tests.',
                songs=reports)
    driver=ROOT/'out/audio-driver/driver.json'
    if driver.exists() and not inventory_only:
        result['driver_sha256']=json.loads(driver.read_text())['driver_sha256']
        result['converter_sha256']=hashlib.sha256(converter.read_bytes()).hexdigest()
    (output/'survey.json').write_text(json.dumps(result,indent=2)+'\n')
    with (output/'survey.csv').open('w',newline='') as file:
        writer=csv.writer(file)
        writer.writerow(['song','status','IT note channels','permanently free voices','free count','stock SFX free voices','stock SFX free count','SPC free bytes','errors'])
        for r in reports:
            writer.writerow([r['song'],r['status'],r.get('note_channels'),r.get('permanently_free_voices'),
                             r.get('permanently_free_count'),r.get('safe_stock_sfx_voices'),r.get('safe_stock_sfx_count'),
                             r.get('spc_bytes',{}).get('free'),' | '.join(r.get('errors',[]))])
    return reports


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('inputs',nargs='*',type=Path)
    p.add_argument('--output',type=Path,default=ROOT/'out/audio-faithful')
    p.add_argument('--converter',type=Path,default=ROOT/'tools/smconv-faithful/smconv')
    p.add_argument('--inventory-only',action='store_true')
    a=p.parse_args()
    reports=survey(a.inputs or sorted((ROOT/'res').glob('*.it')),a.output.resolve(),a.converter.resolve(),a.inventory_only)
    raise SystemExit(2 if any(r['status']=='blocked' for r in reports) else 0)
