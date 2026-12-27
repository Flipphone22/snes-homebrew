"""Real-SPC two-context scheduling and per-slot fade/handoff test."""
import argparse,json,os,re,subprocess,sys,uuid
from pathlib import Path
from build import ROOT,BUILD,symbols,digest

def run_case(args):
    assert args.from_song!=args.to_song
    run=uuid.uuid4().hex;out=BUILD/'context-runs'/run;out.mkdir(parents=True)
    (out/'capture.spc').write_bytes((BUILD/'engine.spc').read_bytes())
    for name,file in [('symbols','testrom.map'),('spc-symbols','engine.map')]:
        values=symbols(BUILD/file)
        if args.host=='vbcc' and name=='symbols':values={m[2]:int(m[1],16) for m in re.finditer(r'0x([0-9a-f]+) _(\w+): global reloc',(BUILD/'vbcc.map').read_text())}
        (out/(name+'.lua')).write_text('return {'+','.join(f'{k}={v}' for k,v in values.items())+'}\n')
    rom=BUILD/('audio-lab-vbcc.sfc' if args.host=='vbcc' else 'audio-lab.sfc')
    payload=(BUILD/'payload.bin').read_bytes();assert rom.read_bytes()[0xff80:0xff80+len(payload)]==payload
    env=os.environ.copy();env.update(DEEP_AUDIO_OUTPUT=out.as_posix(),DEEP_AUDIO_RUN=run,DEEP_AUDIO_FROM=str(args.from_song),DEEP_AUDIO_TO=str(args.to_song))
    mesen=Path(env.get('MESEN_PATH',__import__('os').environ.get('MESEN','Mesen.exe')))
    cmd=[str(mesen),'--testRunner','--doNotSaveSettings','--timeout=120','--debug.scriptWindow.allowIoOsAccess=true',str(ROOT/'tests/contexts.lua'),str(rom)]
    (out/'provenance.json').write_text(json.dumps(dict(run=run,host=args.host,from_song=args.from_song,to_song=args.to_song,
        command=cmd,rom_sha256=digest(rom),engine_sha256=digest(BUILD/'engine.spc'),mesen_sha256=digest(mesen),
        test_sha256=digest(ROOT/'tests/contexts.lua')),indent=2))
    result=subprocess.run(cmd,env=env,timeout=150,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
    message=(out/'result.txt').read_text();print(message,flush=True)
    assert message=='run='+run+'\nPASS two independent contexts and silent fresh-note handoffs',out
    assert result.returncode==0
    subprocess.run([sys.executable,ROOT/'tests/reference_check.py',out,'--logical-only'],check=True)
    subprocess.run([sys.executable,ROOT/'tools/render_context.py',out],check=True)
    (BUILD/('latest-context-run-'+args.host+'.txt')).write_text(str(out)+'\n')
    print('PASS context execution:',out)
    return out

def main():
    p=argparse.ArgumentParser();p.add_argument('--host',choices=('llvm-mos','vbcc'),default='llvm-mos')
    p.add_argument('--from-song',type=int,choices=range(4),default=3);p.add_argument('--to-song',type=int,choices=range(4),default=2)
    p.add_argument('--all-pairs',action='store_true',help='Exercise all adjacent pairs in both starting directions')
    args=p.parse_args()
    if not args.all_pairs:run_case(args);return
    runs=[]
    for a,b in [(0,1),(1,0),(1,2),(2,1),(2,3),(3,2)]:
        case=argparse.Namespace(host=args.host,from_song=a,to_song=b)
        runs.append(dict(from_song=a,to_song=b,output=str(run_case(case))))
    summary=BUILD/'context-runs'/('suite-'+uuid.uuid4().hex+'.json')
    summary.write_text(json.dumps(dict(host=args.host,runs=runs),indent=2)+'\n')
    (BUILD/('latest-context-suite-'+args.host+'.txt')).write_text(str(summary)+'\n')
    print('PASS all adjacent context pairs:',summary)
if __name__=='__main__':main()
