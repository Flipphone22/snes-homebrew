"""Independently verify held-loop coverage by replaying exact recorded host ports.

Read only saved per-context counters, never the transient working registers.
Use conservative interior intervals, excluding host-mailbox timing at endpoints.
"""
import bisect,csv,hashlib,json,math,os,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT))
from build import symbols

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def audit(out):
    out=Path(out);dest=out/'loop-audit';dest.mkdir(exist_ok=True)
    inputs={str(p):digest(p) for p in [out/'capture.spc',out/'host-ports.csv',out/'holds.csv',out/'provenance.json',ROOT/'build/engine.map',ROOT/'tools/host_render.cpp',Path(__file__)]}
    result=dest/'report.json'
    if result.exists():
        old=json.loads(result.read_text())
        if old['inputs']==inputs:return old
    provenance=json.loads((out/'provenance.json').read_text())
    assert provenance['engine_sha256']==digest(out/'capture.spc')==digest(ROOT/'build/engine.spc')
    sym=symbols(ROOT/'build/engine.map');loops=sym['context_loops'];enabled=sym['context_enabled'];songs=sym['context_song']
    source=(ROOT/'tools/host_render.cpp').read_text()
    def replace(old,new):
        nonlocal source
        assert source.count(old)==1,old
        source=source.replace(old,new)
    replace('SPC_Filter filter;filter.clear();', 'SPC_Filter filter;filter.clear();\nFILE* trace=std::fopen(argv[3],"w");if(!trace)fail("loop trace open");\nstd::fprintf(trace,"half_cycle,loops0,loops1,enabled0,enabled1,song0,song1\\n");')
    replace('std::vector<short> samples((size_t)frames*2);','std::vector<short> samples(4096);')
    replace('short* dest=samples.data()+cursor*2;','short* dest=samples.data();')
    replace('filter.run(dest,count);cursor+=count/2;check_ack();',f'''filter.run(dest,count);cursor+=count/2;check_ack();
        auto ram=spc.smp_ram();std::fprintf(trace,"%llu,%u,%u,%u,%u,%u,%u\\n",(unsigned long long)(cursor*64),ram[{loops}],ram[{loops+1}],ram[{enabled}],ram[{enabled+1}],ram[{songs}],ram[{songs+1}]);''')
    start=source.index('    f=std::fopen(argv[3],"wb");')
    end=source.index('    std::printf(',start)
    source=source[:start]+'    if(std::fclose(trace))fail("loop trace close");\n'+source[end:]
    cpp=dest/'loop_probe.cpp';cpp.write_text(source)
    vendor=ROOT/'build/renderer/vendor';manifest=json.loads((ROOT/'tools/renderer-vendor.json').read_text())
    for name,sha in manifest['files'].items():assert digest(vendor/Path(name).name)==sha
    cc=Path('C:/msys64/mingw64/bin/g++.exe');exe=dest/'loop-probe.exe'
    command=[str(cc),'-O2','-static','-DBLARGG_LITTLE_ENDIAN=1','-DBLARGG_BUILD_DLL=1','-DSPC_MORE_ACCURACY=1','-I'+str(vendor),str(cpp),*[str(vendor/n) for n in ('Snes_Spc.cpp','Spc_Cpu.cpp','Spc_Dsp.cpp','Spc_Filter.cpp')],'-o',str(exe)]
    env=os.environ.copy();env['PATH']=str(cc.parent)+os.pathsep+env.get('PATH','')
    subprocess.run(command,env=env,check=True,capture_output=True)
    duration=json.loads((out/'port-capture.json').read_text())['duration_half_cycles']
    trace=dest/'loops.csv';replay=[str(exe),str(out/'capture.spc'),str(out/'host-ports.csv'),str(trace),str(math.ceil(duration/2048000)+1)]
    ack=json.loads(subprocess.check_output(replay,text=True,env=env,timeout=90))
    assert ack['commands']==ack['acknowledged'] and ack['final_status']==0
    ports=[0]*4;ends=[]
    with (out/'host-ports.csv').open() as f:
        for r in csv.DictReader(f):
            port=int(r['port']);ports[port]=int(r['value'])
            if port==0 and ports[1] in (13,4):ends.append((int(r['half_cycle']),ports[1]))
    assert len(ends)==7 and [op for _,op in ends]==[13]*6+[4],ends
    with trace.open() as f:rows=[{k:int(v) for k,v in r.items()} for r in csv.DictReader(f)]
    times=[r['half_cycle'] for r in rows];cases=[]
    with (out/'holds.csv').open() as f:holds=list(csv.DictReader(f))
    assert len(holds)==6
    # Internal resident song indices: dev2, dev1, Seven, My Street.
    durations=[22.25,46.78,31.92,213.45]
    for i,h in enumerate(holds):
        end=ends[i+1][0];length=int(h['hold_half_cycles'])
        lo=bisect.bisect_left(times,end-length+204800) # omit 100 ms at each end
        hi=bisect.bisect_right(times,end-204800)-1
        assert lo<hi and times[hi]-times[lo]>(provenance['seconds_per_mix']-.5)*2048000
        part=rows[lo:hi+1]
        assert all(r['enabled0']==r['enabled1']==1 for r in part)
        totals=[]
        for c in (0,1):
            key='loops'+str(c);song=part[0]['song'+str(c)]
            assert all(r['song'+str(c)]==song for r in part)
            deltas=[(b[key]-a[key])%256 for a,b in zip(part,part[1:])]
            assert all(d<=1 for d in deltas),'counter reset or incoherent loop sampling'
            count=sum(deltas);seconds=(times[hi]-times[lo])/2048000
            assert 1<=count<=math.ceil(seconds/durations[song])+1,(i,c,count)
            totals.append(count)
        cases.append(dict(stage=i+1,interior_start_half_cycle=times[lo],interior_end_half_cycle=times[hi],context_loops=totals))
    report=dict(inputs=inputs,compile_command=command,replay_command=replay,probe_sha256=digest(exe),probe_source_sha256=digest(cpp),trace_sha256=digest(trace),acknowledgments=ack,stages=cases,scope='Actual SPC replay of exact Mesen host ports. Saved context counters sampled at most 64 ms apart. Both contexts cross a natural loop strictly inside each hold; 100 ms excluded at each boundary.')
    result.write_text(json.dumps(report,indent=2)+'\n');print('PASS independent saved-context loop coverage:',out,flush=True)
    return report

if __name__=='__main__':audit(Path(sys.argv[1]).resolve())
