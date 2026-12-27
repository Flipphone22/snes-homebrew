"""Compare both collection games to isolated standalone ROMs in emulated time."""
from pathlib import Path
import argparse, hashlib, json, os, re, shutil, subprocess

ROOT = Path(__file__).resolve().parents[1]
DIG = ROOT.parent / 'snesdiggame/snes-homebrew/snes-MicroDigDeep'
OUT = ROOT / 'build/multicart/performance'
OUT.mkdir(parents=True, exist_ok=True)
MESEN = __import__('os').environ.get('MESEN','Mesen.exe')

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def run(script, rom, env):
    subprocess.run([MESEN, '--testRunner', '--doNotSaveSettings',
        '--snes.region=Ntsc', '--snes.ppuExtraScanlinesBeforeNmi=0',
        '--snes.ppuExtraScanlinesAfterNmi=0', '--snes.spcClockSpeedAdjustment=0',
        '--timeout=240', '--snes.port1.type=SnesController',
        '--snes.port2.type=SnesController', '--debug.scriptWindow.allowIoOsAccess=true',
        str(script), str(rom)], env=env, timeout=270, check=True,
        creationflags=subprocess.CREATE_NO_WINDOW)

def mapping(path):
    result = {}
    for line in path.read_text().splitlines():
        m = re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+([\w.]+)\s*$', line)
        if m:
            name={'menu_pad.0':'test_pad0','menu_pad.1':'test_pad1'}.get(m[2],m[2])
            if re.fullmatch(r'\w+',name):result[name] = int(m[1], 16)
    return result

def lua_symbols(path, symbols):
    path.write_text('return {' + ','.join('%s=%d' % v for v in symbols.items()) + '}\n')

def zombies(collection, optimized=False, previous=False, without_axis=False, stress=False, moving=False, trace=False):
    label = 'zombies-' + ('no-axis' if without_axis else 'pre-sweep' if previous else 'optimized' if optimized else 'collection' if collection else 'standalone') + ('-stress' if stress else '') + ('-moving' if moving else '')
    folder = OUT / label
    folder.mkdir(exist_ok=True)
    source = ROOT / ('build/no-axis/SNESZombies.sfc' if without_axis else 'build/pre-sweep/SNESZombies.sfc' if previous else 'build/multicart/SNESCollection.sfc' if collection else 'build/optimized/SNESZombies.sfc')
    initial_sha=sha(source)
    input_hashes={p:sha(ROOT/p)for p in ['tests/matched_perf.lua','tests/matched_reference.c','src/game.c','src/game_ui.c','tests/run_multicart_perf.py']}
    rom = folder / (label + '.sfc')
    shutil.copyfile(source, rom)
    symbols = mapping(ROOT / ('build/no-axis/SNESZombies.map' if without_axis else 'build/pre-sweep/SNESZombies.map' if previous else 'build/optimized/SNESZombies.map'))
    lua_symbols(folder / 'symbols.lua', symbols)
    script = (ROOT / 'tests/matched_perf.lua').read_text()
    if trace:script=script.replace("root..'/build/matched-trace.bin'",repr((folder/'native-trace.bin').as_posix()))
    if stress:
        script = script.replace('for j=0,1 do w(g(\'p\')+j*o.player_size+o.p_inv,90)end', 'for j=0,1 do w(g(\'p\')+j*o.player_size+o.p_inv,90)end;for i=0,95 do w(e(i,\'hp\'),255)end')
    script = script.replace("root..'/build/matched-symbols.lua'", repr((folder / 'symbols.lua').as_posix()))
    for name in ['result.json', 'states.bin', 'initial.bin', 'renders.bin']:
        script = script.replace("root..'/build/'..output[1]", repr(folder.as_posix() + '/') + '..output[1]')
    # Delay the fixture's clock until the ordinary audio bootstrap has finished.
    script = script.replace('frame=frame+1;assert', "if r(s.ready)==1 then frame=frame+1 end;assert")
    instrumentation = '''
local profileStage,profileClock,profileTotals=0,0,{}
for _,item in ipairs({{'native_motion_hit',100},{'native_motion_proposal',101},{'native_motion_query',102}})do
 if s[item[1]]then emu.addMemoryCallback(function()profileTotals[item[2]]=(profileTotals[item[2]]or 0)+1 end,emu.callbackType.exec,s[item[1]]+0x800000,s[item[1]]+0x800000,cpu)end
end
local functionTotals,returnHooks={},{}
local function profile_function(name,far)
 local address=s[name];if not address then return end
 local function enter()
  if frame<200 then return end
  local state=emu.getState();local sp=state['cpu.sp'];local ret=(r(sp+1)+r(sp+2)*256+1)%65536
  ret=ret+65536*(far and r(sp+3)or state['cpu.k'])
  local targetSp=sp+(far and 3 or 2);local clock=state.masterClock
  local key=name..':'..ret..':'..targetSp
  if not returnHooks[key]then
   local pending={};returnHooks[key]=pending
   emu.addMemoryCallback(function()
    local state=emu.getState()
    if state['cpu.sp']==targetSp and #pending>0 then
     local begin=table.remove(pending);local rec=functionTotals[name]or{0,0}
     rec[1]=rec[1]+1;rec[2]=rec[2]+state.masterClock-begin;functionTotals[name]=rec
    end
   end,emu.callbackType.exec,ret,ret,cpu)
  end
  local pending=returnHooks[key];pending[#pending+1]=clock
 end
 if address<65536 then
  for _,bank in ipairs({0,0x7e,0x80})do emu.addMemoryCallback(enter,emu.callbackType.exec,address+bank*65536,address+bank*65536,cpu)end
 else emu.addMemoryCallback(enter,emu.callbackType.exec,address+0x800000,address+0x800000,cpu)end
end
for _,name in ipairs({'native_enemy_simulate','native_steer','native_bullets','game_enemy_event','native_cluster_draw','native_cluster_budget','native_cluster_prepare','native_cluster_build','native_enemy_batch','native_fits','game_hit_enemy','native_crowd_fits','native_crowd_move','native_crowd_begin','native_grid_move'})do profile_function(name,false)end
profile_function('native_crowd_sim_move',true)
local function profile_flush()
 local now=emu.getState().masterClock
 if profileClock>0 then profileTotals[profileStage]=(profileTotals[profileStage]or 0)+now-profileClock end
 local h=assert(io.open(PROFILE_PATH,'w'))
 for k,v in pairs(profileTotals)do h:write(k..'='..v..'\\n')end;h:close()
 local h=assert(io.open(PROFILE_FUNCTION_PATH,'w'))
 for k,v in pairs(functionTotals)do h:write(k..' calls='..v[1]..' master_clocks='..v[2]..'\\n')end;h:close()
 profileClock=now
end
emu.addMemoryCallback(function(a,v)
 if frame>=200 then
  local now=emu.getState().masterClock
  if profileClock>0 then profileTotals[profileStage]=(profileTotals[profileStage]or 0)+now-profileClock end
  profileStage=v;profileClock=now
 end
end,emu.callbackType.write,s.perf_stage,s.perf_stage,cpu)
'''.replace('PROFILE_FUNCTION_PATH', repr((folder/'functions.txt').as_posix())).replace('PROFILE_PATH', repr((folder/'stages.txt').as_posix()))
    if os.getenv('PROFILE_FUNCTIONS') != '1':
        instrumentation = re.sub(r"for _,name in ipairs\(\{'native_enemy_simulate'.*?profile_function\('native_crowd_sim_move',true\)", '', instrumentation, flags=re.S)
    script = script.replace('local function setup(count)', instrumentation+'\nlocal function setup(count)')
    script = script.replace('local function finish_case()', 'local function finish_case()\n profile_flush()')
    if collection:
        script = script.replace('local state={start=frame>=120', "local state={a=r(0x1d01)==0,start=frame>=120")
    path = folder / 'fixture.lua'
    path.write_text(script)
    env = os.environ.copy()
    env['SNES_ZOMBIES_ROOT'] = ROOT.as_posix()
    if moving:env['SNES_BENCH_MOVING']='1'
    if stress:env['SNES_BENCH_STRESS']='1'
    if trace:env['SNES_BENCH_TRACE']='1';env['SNES_BENCH_TRACE_FILE']=str(folder/'portable-trace.bin')
    run(path, rom, env)
    cases = json.loads((folder / 'matched-result.json').read_text())
    states = (folder / 'matched-states.bin').read_bytes()
    assert len(cases) == 2 and len(states) == 3786 * 2
    for i, case in enumerate(cases):
        case['ticks_per_second'] = case['ticks'] * 60 * 357366 / case['master_clocks']
        case['presentations_per_second'] = case['presentations'] * 60 * 357366 / case['master_clocks']
        case['state_sha256'] = hashlib.sha256(states[i*3786:(i+1)*3786]).hexdigest()
        case['final_alive'] = sum(states[i*3786+1744+j*11]>0 for j in range(96))
        if stress:
            assert case['final_alive']==96 and case['kills']==0, 'Stress fixture lost actors'
    cc='C:/msys64/mingw64/bin/gcc.exe';env['PATH']=str(Path(cc).parent)+os.pathsep+env['PATH']
    subprocess.run([cc,'-std=c11','-O1','-fpack-struct=1','-Isrc','tests/matched_reference.c','src/game_ui.c','src/cold.c','src/save.c','-o',str(folder/'reference.exe')],cwd=ROOT,env=env,check=True)
    subprocess.run([str(folder/'reference.exe'),str(folder/'matched-initial.bin'),str(folder/'portable-states.bin'),str(folder/'matched-renders.bin')],cwd=ROOT,env=env,check=True)
    portable=(folder/'portable-states.bin').read_bytes()
    assert len(portable)==len(states)
    for at,(a,b)in enumerate(zip(portable,states)):assert a==b,f'Portable mismatch case {at//3786} Game byte {at%3786}: {a} != {b}'
    assert sha(source)==initial_sha and all(sha(ROOT/p)==v for p,v in input_hashes.items()),'Benchmark inputs changed while running'
    report = {'status':'passed','rom_sha256': initial_sha, 'cases': cases,'portable_state_match':True,'fixture_sha256':sha(path),'sources':input_hashes,'moving':moving,'stress_96_immortal':stress}
    (folder / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(label, json.dumps(report), flush=True)
    return report

def diggy(collection):
    label = 'diggy-' + ('collection' if collection else 'standalone')
    folder = OUT / label
    folder.mkdir(exist_ok=True)
    source = ROOT / 'build/multicart/SNESCollection.sfc' if collection else DIG / 'build/SNESDiggyGame.sfc'
    initial_sha=sha(source)
    input_hashes={'tests/run_multicart_perf.py':sha(Path(__file__)),os.path.relpath(DIG/'scripts/profile_lighting.lua',ROOT).replace('\\','/'):sha(DIG/'scripts/profile_lighting.lua')}
    rom = folder / (label + '.sfc')
    shutil.copyfile(source, rom)
    if collection:
        text = (ROOT / 'build/multicart/symbols.lua').read_text()
        symbols = {n: int(v) for n,v in re.findall(r'\bdig_(\w+)=(\d+)', text)}
    else:
        symbols = mapping(DIG / 'build/SNESDiggyGame.map')
    lua_symbols(folder / 'symbols.lua', symbols)
    script = (DIG / 'scripts/profile_lighting.lua').read_text()
    # The collection copies code/constants to WRAM at launch. That DMA is
    # legal during active video; retain the checks on every PPU transfer.
    script = script.replace('local function checkBlank()', "local function checkBlank(a)\n  if a==0x420b and r(0x4301)==0x80 then return end")
    script = script.replace("dmaError='Transfer outside VBlank'", "dmaError=dmaError or ('Transfer outside VBlank frame='..f..' scanline='..state['ppu.scanline']..' pc='..state['cpu.pc']..' bank='..state['cpu.k'])")
    if collection:
        script = script.replace('local bootFrames=0', 'local bootFrames=0;local menuFrames=0')
        script = script.replace('emu.setInput(pad,0)', "emu.setInput(r(0x1d01)==0 and {down=menuFrames>=20 and menuFrames<24,a=menuFrames>=30} or pad,0)")
        script = script.replace('if f==0 and r(sym.boot_stage)~=4 then', 'menuFrames=menuFrames+1\n    if f==0 and (r(0x1d01)~=2 or r(sym.boot_stage)~=4) then')
        script = script.replace('bootFrames<600', 'bootFrames<1200')
        script = script.replace('local bootFrames=0;', "if sym.audio_decode_page then emu.addMemoryCallback(function()assert(f==0,'SPC decompression during gameplay')end,emu.callbackType.exec,sym.audio_decode_page+0x7e0000,sym.audio_decode_page+0x7e0000,cpu)end\nlocal bootFrames=0;")
    path = folder / 'fixture.lua'
    path.write_text(script)
    (folder / 'profile.txt').unlink(missing_ok=True)
    env = os.environ.copy()
    env['DIGGY_OUTPUT'] = folder.as_posix()
    run(path, rom, env)
    text = (folder / 'profile.txt').read_text()
    assert text.rstrip().endswith('PASS lighting profile'), text
    cases = []
    for name, ticks, avg, maximum, refs in re.findall(r'([^\n]+): (\d+) ticks / 179 video frames; render cycles avg (\d+), max (\d+); reference checks (\d+)', text):
        cases.append({'name': name, 'ticks': int(ticks), 'render_cycles_avg': int(avg), 'render_cycles_max': int(maximum), 'reference_checks': int(refs)})
    assert len(cases) == 8
    assert sha(source)==initial_sha and all(sha(ROOT/p)==v for p,v in input_hashes.items()),'Benchmark inputs changed while running'
    report = {'status':'passed','rom_sha256': initial_sha, 'cases': cases,'fixture_sha256':sha(path),'sources':input_hashes,'startup_only_decoder_guard':collection}
    (folder / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(label, text, flush=True)
    return report

if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--case', choices=['zombies-standalone','zombies-optimized','zombies-pre-sweep','zombies-no-axis','zombies-collection','diggy-standalone','diggy-collection','compare'], required=True)
    ap.add_argument('--stress',action='store_true')
    ap.add_argument('--moving',action='store_true')
    ap.add_argument('--trace',action='store_true')
    args = ap.parse_args()
    if args.case.startswith('zombies-'):
        zombies(args.case.endswith('collection'), args.case.endswith('optimized'), args.case.endswith('pre-sweep'), args.case.endswith('no-axis'), args.stress, args.moving,args.trace)
    elif args.case.startswith('diggy-'):
        diggy(args.case.endswith('collection'))
    else:
        reports = {name: json.loads((OUT/name/'report.json').read_text()) for name in ['zombies-standalone','zombies-collection','diggy-standalone','diggy-collection']}
        for report in reports.values():
            assert report['status']=='passed'
            assert all(sha(ROOT/p)==v for p,v in report['sources'].items()),'Stale benchmark source'
        for a,b in zip(reports['zombies-standalone']['cases'], reports['zombies-collection']['cases']):
            assert a['state_sha256'] == b['state_sha256'], 'Zombies rules changed'
            assert b['ticks_per_second'] >= a['ticks_per_second'] * .995, 'Zombies simulation regression'
            assert b['presentations_per_second'] >= a['presentations_per_second'] * .98, 'Zombies presentation regression'
        for a,b in zip(reports['diggy-standalone']['cases'], reports['diggy-collection']['cases']):
            assert b['ticks'] >= a['ticks']-1, 'Diggy frame-budget regression: '+a['name']
            assert b['render_cycles_avg'] <= a['render_cycles_avg'] * 1.02, 'Diggy renderer regression: '+a['name']
        for suffix in ['-moving','-stress']:
            for name in ['zombies-standalone'+suffix,'zombies-collection'+suffix]:
                report=json.loads((OUT/name/'report.json').read_text());assert report['status']=='passed';assert all(sha(ROOT/p)==v for p,v in report['sources'].items());reports[name]=report
            for a,b in zip(reports['zombies-standalone'+suffix]['cases'],reports['zombies-collection'+suffix]['cases']):
                assert a['state_sha256']==b['state_sha256'],'Collection simulation differs '+suffix
                assert b['ticks_per_second']>=a['ticks_per_second']*.995,'Collection tick regression '+suffix
                assert b['presentations_per_second']>=a['presentations_per_second']*.98,'Collection display regression '+suffix
        report = {'status':'passed', 'rom_sha256':sha(ROOT/'build/multicart/SNESCollection.sfc'), 'reports':reports,
            'test_sha256':sha(Path(__file__)), 'result':'PASS matched Zombies combat states and timing; all eight Diggy lighting/scrolling budgets and independent lighting references'}
        (OUT / 'comparison.json').write_text(json.dumps(report, indent=2)+'\n')
        print(report['result'])
