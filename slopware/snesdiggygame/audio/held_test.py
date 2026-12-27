"""Hold six ownership distributions across complete loops with concurrent SFX."""
import argparse,json,os,re,subprocess,sys,uuid
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from build import ROOT,BUILD,symbols,digest

def run_case(args):
    seconds=args.seconds or (220 if min(args.from_song,args.to_song)==0 else 60)
    profile=getattr(args,'profile',False)
    offsets=[2,14,22,30,38,46] if args.from_song<args.to_song else [46,34,26,18,10,2]
    run=uuid.uuid4().hex;out=BUILD/'held-runs'/run;out.mkdir(parents=True)
    (out/'capture.spc').write_bytes((BUILD/'engine.spc').read_bytes())
    for name,file in [('symbols','testrom.map'),('spc-symbols','engine.map')]:
        values=symbols(BUILD/file)
        if args.host=='vbcc' and name=='symbols':
            values={m[2]:int(m[1],16) for m in re.finditer(r'0x([0-9a-f]+) _(\w+): global reloc',(BUILD/'vbcc.map').read_text())}
        (out/(name+'.lua')).write_text('return {'+','.join(f'{k}={v}' for k,v in values.items())+'}\n')
    pair=json.loads((ROOT/'arrangements/depth.json').read_text())['pairs'][min(args.from_song,args.to_song)]
    assert 'depth_lower_down' in symbols(BUILD/'engine.map'),'rebuild SPC for the authored overlap policy'
    sys.path.insert(0,str(ROOT/'tools'))
    from overlap_policy import test_case
    policy_case=test_case(min(args.from_song,args.to_song))
    full=seconds>=max([220,35,50,25][args.from_song],[220,35,50,25][args.to_song])
    (out/'case.lua').write_text('return {from='+str(args.from_song)+',to='+str(args.to_song)+',start='+str(pair['start_row'])+',seconds='+str(seconds)+',profile='+str(profile).lower()+',full='+str(full).lower()+',offsets={'+','.join(map(str,offsets))+'},slots={'+','.join(map(str,pair['slots']))+'}'+policy_case+'}\n')
    rom=BUILD/('audio-lab-vbcc.sfc' if args.host=='vbcc' else 'audio-lab.sfc')
    payload=(BUILD/'payload.bin').read_bytes();assert rom.read_bytes()[0xff80:0xff80+len(payload)]==payload
    env=os.environ.copy();env.update(DEEP_AUDIO_OUTPUT=out.as_posix(),DEEP_AUDIO_RUN=run)
    mesen=Path(env.get('MESEN_PATH',__import__('os').environ.get('MESEN','Mesen.exe')))
    timeout=240+seconds*12;script=ROOT/'tests/held.lua'
    cmd=[str(mesen),'--testRunner','--doNotSaveSettings',f'--timeout={timeout}','--debug.scriptWindow.allowIoOsAccess=true',str(script),str(rom)]
    provenance=dict(run=run,host=args.host,from_song=args.from_song,to_song=args.to_song,seconds_per_mix=seconds,offsets=offsets,
        full_loop_coverage=full,phase_profile=profile,command=cmd,rom_sha256=digest(rom),engine_sha256=digest(BUILD/'engine.spc'),test_sha256=digest(script),
        mesen_sha256=digest(mesen),depth_config_sha256=digest(ROOT/'arrangements/depth.json'),
        overlap_policy_sha256=digest(ROOT/'arrangements/overlap.json'),policy_checks_sha256=digest(ROOT/'tests/depth_policy.lua'))
    (out/'provenance.json').write_text(json.dumps(provenance,indent=2)+'\n')
    result=subprocess.run(cmd,env=env,timeout=timeout+30,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
    message=(out/'result.txt').read_text();print(message,flush=True)
    assert message=='run='+run+'\nPASS six held ownership mixes with autonomous contexts and SFX',out
    assert result.returncode==0
    subprocess.run([sys.executable,ROOT/'tools/render_context.py',out],check=True)
    (BUILD/('latest-held-run-'+args.host+'.txt')).write_text(str(out)+'\n')
    print('PASS held ownership execution:',out,flush=True);return out

def main():
    p=argparse.ArgumentParser();p.add_argument('--host',choices=('llvm-mos','vbcc'),default='llvm-mos')
    p.add_argument('--from-song',type=int,choices=range(4),default=1);p.add_argument('--to-song',type=int,choices=range(4),default=2)
    p.add_argument('--seconds',type=int,help='Seconds per mix; default 220 for My Street pairs, 60 otherwise')
    p.add_argument('--profile',action='store_true',help='Record detailed per-stage CPU timings; increases emulator wall time')
    p.add_argument('--jobs',type=int,choices=range(1,7),default=1,help='Independent emulator cases to execute concurrently')
    p.add_argument('--all-pairs',action='store_true');args=p.parse_args();assert args.seconds is None or args.seconds>0
    if not args.all_pairs:
        assert abs(args.from_song-args.to_song)==1;run_case(args);return
    def execute(pair):
        a,b=pair
        case=argparse.Namespace(host=args.host,from_song=a,to_song=b,seconds=args.seconds,profile=args.profile)
        return dict(from_song=a,to_song=b,output=str(run_case(case)))
    with ThreadPoolExecutor(max_workers=args.jobs) as executor:
        rows=list(executor.map(execute,[(0,1),(1,0),(1,2),(2,1),(2,3),(3,2)]))
    proofs=[json.loads((Path(row['output'])/'provenance.json').read_text()) for row in rows]
    assert len({p['rom_sha256'] for p in proofs})==len({p['engine_sha256'] for p in proofs})==1,'build changed during held matrix'
    full=all(p['full_loop_coverage'] for p in proofs)
    path=BUILD/'held-runs'/('suite-'+uuid.uuid4().hex+'.json');path.write_text(json.dumps(dict(host=args.host,full_loop_coverage=full,runs=rows),indent=2)+'\n')
    prefix='latest-held-suite-' if full else 'latest-held-pilot-suite-'
    (BUILD/(prefix+args.host+'.txt')).write_text(str(path)+'\n');print('PASS all held pairs:',path)
if __name__=='__main__':main()
