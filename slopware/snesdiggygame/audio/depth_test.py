"""Exercise the reusable depth command on the assembled SPC through both hosts."""
import argparse,json,os,re,subprocess,sys,uuid
from pathlib import Path
from build import ROOT,BUILD,symbols,digest

def run_case(args):
    controls=getattr(args,'controls',False)
    status=getattr(args,'status',False)
    sfx=getattr(args,'sfx',False)
    load=getattr(args,'load',False)
    run=uuid.uuid4().hex;out=BUILD/'depth-runs'/run;out.mkdir(parents=True)
    (out/'capture.spc').write_bytes((BUILD/'engine.spc').read_bytes())
    for name,file in [('symbols','testrom.map'),('spc-symbols','engine.map')]:
        values=symbols(BUILD/file)
        if args.host=='vbcc' and name=='symbols':
            values={m[2]:int(m[1],16) for m in re.finditer(r'0x([0-9a-f]+) _(\w+): global reloc',(BUILD/'vbcc.map').read_text())}
        (out/(name+'.lua')).write_text('return {'+','.join(f'{k}={v}' for k,v in values.items())+'}\n')
    config=json.loads((ROOT/'arrangements/depth.json').read_text())
    pair=config['pairs'][min(args.from_song,args.to_song)]
    assert 'depth_lower_down' in symbols(BUILD/'engine.map'),'rebuild SPC for the authored overlap policy'
    sys.path.insert(0,str(ROOT/'tools'))
    from overlap_policy import test_case
    policy_case=test_case(min(args.from_song,args.to_song))
    (out/'case.lua').write_text('return {from='+str(args.from_song)+',to='+str(args.to_song)+',start='+str(pair['start_row'])+
        ',slots={'+','.join(map(str,pair['slots']))+'},hold='+str(args.hold_seconds*60)+policy_case+'}\n')
    rom=BUILD/('audio-lab-vbcc.sfc' if args.host=='vbcc' else 'audio-lab.sfc')
    payload=(BUILD/'payload.bin').read_bytes();assert rom.read_bytes()[0xff80:0xff80+len(payload)]==payload
    env=os.environ.copy();env.update(DEEP_AUDIO_OUTPUT=out.as_posix(),DEEP_AUDIO_RUN=run,DEEP_AUDIO_TESTS=(ROOT/'tests').as_posix())
    mesen=Path(env.get('MESEN_PATH',__import__('os').environ.get('MESEN','Mesen.exe')))
    timeout=180+args.hold_seconds*2
    script=ROOT/'tests'/('load.lua' if load else 'sfx.lua' if sfx else 'status.lua' if status else 'controls.lua' if controls else 'depth.lua')
    cmd=[str(mesen),'--testRunner','--doNotSaveSettings',f'--timeout={timeout}',
        *(['--snes.disableFrameSkipping=true'] if controls or status or load else []),
        '--debug.scriptWindow.allowIoOsAccess=true',str(script),str(rom)]
    (out/'provenance.json').write_text(json.dumps(dict(run=run,host=args.host,from_song=args.from_song,to_song=args.to_song,
        hold_seconds=args.hold_seconds,command=cmd,rom_sha256=digest(rom),engine_sha256=digest(BUILD/'engine.spc'),
        scenario='load' if load else 'sfx' if sfx else 'status' if status else 'controls' if controls else 'depth',mesen_sha256=digest(mesen),test_sha256=digest(script),
        screen_capture_sha256=digest(ROOT/'tests/capture_screen.lua'),depth_config_sha256=digest(ROOT/'arrangements/depth.json'),
        overlap_policy_sha256=digest(ROOT/'arrangements/overlap.json'),policy_checks_sha256=digest(ROOT/'tests/depth_policy.lua')),indent=2))
    result=subprocess.run(cmd,env=env,timeout=timeout+30,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
    for ppm in out.glob('*.ppm'):
        from PIL import Image
        with Image.open(ppm) as image:
            image.save(ppm.with_suffix('.png'))
    message=(out/'result.txt').read_text();print(message,flush=True)
    expected='host CPU DMA load delayed service and autonomous audio' if load else 'SFX allocation ramps machine states watchdog and music load' if sfx else 'latched status queries delayed ACK recovery and live display' if status else 'interactive song selection and depth controls' if controls else 'depth holds reversals endpoints and coalesced teleports'
    assert message=='run='+run+'\nPASS '+expected,out
    assert result.returncode==0
    subprocess.run([sys.executable,ROOT/'tools/render_context.py',out],check=True)
    (BUILD/('latest-'+('load' if load else 'sfx' if sfx else 'status' if status else 'controls' if controls else 'depth')+'-run-'+args.host+'.txt')).write_text(str(out)+'\n')
    print('PASS depth execution:',out,flush=True);return out

def main():
    p=argparse.ArgumentParser();p.add_argument('--host',choices=('llvm-mos','vbcc'),default='llvm-mos')
    p.add_argument('--from-song',type=int,choices=range(4),default=3);p.add_argument('--to-song',type=int,choices=range(4),default=2)
    p.add_argument('--hold-seconds',type=int,default=0);p.add_argument('--all-pairs',action='store_true')
    p.add_argument('--controls',action='store_true',help='Drive actual SNES controller inputs instead of the WRAM scenario mailbox')
    p.add_argument('--status',action='store_true',help='Exercise latched runtime queries, delayed acknowledgements and the live status page')
    p.add_argument('--sfx',action='store_true',help='Exercise two-voice effects, priorities, machine state and watchdog')
    p.add_argument('--load',action='store_true',help='Exercise interactive host CPU/DMA load and delayed service')
    args=p.parse_args();assert args.hold_seconds>=0
    assert sum((args.controls,args.status,args.sfx,args.load,args.all_pairs))<=1
    if not args.all_pairs:
        assert abs(args.from_song-args.to_song)==1;run_case(args);return
    runs=[]
    for a,b in [(0,1),(1,0),(1,2),(2,1),(2,3),(3,2)]:
        case=argparse.Namespace(host=args.host,from_song=a,to_song=b,hold_seconds=args.hold_seconds)
        runs.append(dict(from_song=a,to_song=b,output=str(run_case(case))))
    summary=BUILD/'depth-runs'/('suite-'+uuid.uuid4().hex+'.json')
    summary.write_text(json.dumps(dict(host=args.host,runs=runs),indent=2)+'\n')
    (BUILD/('latest-depth-suite-'+args.host+'.txt')).write_text(str(summary)+'\n')
    print('PASS all adjacent depth pairs:',summary)
if __name__=='__main__':main()
