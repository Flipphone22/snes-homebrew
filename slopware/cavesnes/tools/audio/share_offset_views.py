"""Shared offset entries and conservatively bounded nonloop source tails.

This snapshot backend retains the original tracker events, full hardware echo,
and sample rates. Offset entries use filter-0 blocks in the same BRR body.
Only fixed-pitch, branch-free, repeatedly retriggered samples can be bounded;
unsupported timing or pitch effects make the analysis refuse trimming.
"""
from pathlib import Path
import hashlib,json,math,os,re,struct,subprocess
from itfile import ITFile

ROOT=Path(__file__).resolve().parents[2]
BASE=0x1e00

def lifetime_bound(module,sample_id):
    assert not(module.samples[sample_id-1]['flags']&16),'only nonloop samples'
    orders=[p for p in module.order_list if p<254]
    for p in module.patterns:
        for row in p:
            for event in row:
                assert event.get('effect',(0,0))[0] not in [1,2,3,20],'variable timing needs a CFG proof'
    ticks_per_row=module.initial_speed
    tick_seconds=math.ceil(20000/module.initial_tempo)*128/1024000
    maximum=0;witness=None;instances=0
    for entry in range(len(orders)):
        cycle=orders[entry:]+orders[:entry];cycle_rows=sum(len(module.patterns[p]) for p in cycle)
        instrument=[0]*64;active={};row_index=0
        for repeat in range(3):
            for pattern in cycle:
                for row in module.patterns[pattern]:
                    for event in row:
                        ch=event['channel']-1;cmd,param=event.get('effect',(0,0));note=event.get('note',255)
                        if ch in active and active[ch][0]==sample_id:
                            assert cmd not in [5,6,7,8,10,12,15,17,18,19,21],'pitch/retrigger/offset effect on bounded voice'
                            assert not(105<=event.get('volume',0)<=127),'volume-column pitch effect'
                        if event.get('instrument'):instrument[ch]=event['instrument']
                        ins=instrument[ch]
                        selected=module.instruments[ins-1]['note_map'][note] if note<120 and 0<ins<=module.instrument_count else None
                        retrigger=selected is not None and cmd!=7
                        if retrigger or note==254:
                            if ch in active:
                                sid,mapped,begin=active.pop(ch)
                                if sid==sample_id and begin<2*cycle_rows:
                                    # One entire extra row covers bounded command servicing
                                    # and tick dispatch jitter; 1% covers pitch-table rounding.
                                    rows=row_index-begin+1
                                    rate=module.samples[sid-1]['c5speed']*2**((mapped-60)/12)
                                    bound=math.ceil(rows*ticks_per_row*tick_seconds*rate*1.01)+32
                                    if bound>maximum:maximum=bound;witness=dict(entry_order=entry,start_row=begin,end_row=row_index,note=mapped,guard_rows=1,pitch_guard=1.01)
                                    instances+=1
                            if retrigger and selected[1]:
                                active[ch]=(selected[1],selected[0],row_index)
                                if selected[1]==sample_id:
                                    assert cmd==0 and not module.samples[sample_id-1]['vibrato'][1],'bounded attack must have fixed pitch'
                    row_index+=1
        assert all(sid!=sample_id or begin>=2*cycle_rows for sid,note,begin in active.values()),'unbounded release tail'
    assert instances and maximum
    return ((maximum+15)//16)*16,dict(instances=instances,maximum_frames=maximum,witness=witness,
                                    scope='all order starts and steady sequential looping; bounded upload commands; pause/stop silence the voices')

def prepare(source,out):
    out.mkdir(parents=True,exist_ok=True);module=ITFile(source)
    temporary=ROOT/'out/audio-harness/tmp';temporary.mkdir(exist_ok=True);os.environ['TMPDIR']=str(temporary)
    objects=ROOT/'tools/smconv-faithful';exe=out/'offset-view-encoder'
    command=['g++','-O2','-I'+str(objects),str(ROOT/'tools/audio/offset_view_encoder.cpp')]
    command += [str(p) for p in objects.glob('*.o') if p.name!='convert.o']+['-o',str(exe)]
    subprocess.run(command,check=True)
    entries=json.loads(subprocess.check_output([str(exe),str(source),str(out)],text=True))
    snapshot=out/(source.stem+'.paging-input')
    p=subprocess.run([str(objects/'smconv'),'--paging-input','-V','-o',str(snapshot),str(source)],capture_output=True,text=True)
    (out/(source.stem+'.log')).write_text(p.stdout+p.stderr);assert p.returncode==0,p.stdout+p.stderr
    match=re.search(r'SPC budget: module=(\d+) sources=(\d+) echo=(\d+) stream=0 free=(-?\d+)',p.stdout)
    module_bytes,source_bytes,echo_bytes,old_free=map(int,match.groups())
    original=bytearray(snapshot.read_bytes()[256:65792]);starts=[];bodies=[];loops=[]
    for i in range(64):
        begin,loop=struct.unpack_from('<HH',original,0x200+i*4)
        if not begin:break
        end=begin
        while not(original[end]&1):end+=9;assert end<0xffc0
        end+=9;starts.append(begin);bodies.append(bytes(original[begin:end]));loops.append(loop-begin)
    aliases={};replacements={};sequences=[]
    for entry in entries:
        sample=entry['sample']-1
        meta=original[BASE+0x1e8+sample]+256*original[BASE+0x228+sample]
        directory=original[meta+4];replacements[directory]=(out/('sample-'+str(sample+1)+'.brr')).read_bytes()
        loops[directory]=entry['loop_bytes']
        for n in range(original[meta+9]):
            offset,alias,adjustment=struct.unpack_from('<BBh',original,meta+10+n*4)
            if alias==255:continue
            assert adjustment==0 and offset*256 in entry['entries']
            aliases[alias]=(directory,offset*256//16*9)
        # Moving the loop point forward and appending the displaced prefix
        # rotates its storage, preserving every pre-quantization PCM frame.
        s=module.samples[sample];a,b=s['loop'];rotation=entry['rotation_frames']
        def old_index(n):return n if n<b else a+(n-b)%(b-a)
        def new_index(n):
            end=b+rotation;loop=a+rotation
            n=n if n<end else loop+(n-end)%(b-a)
            return n if n<b else a+n-b
        assert all(old_index(n)==new_index(n) for n in range(b+4*(b-a)))
        sequences.append(dict(loop_sequence_exact_before_quantization=True,**entry))
    # Balrog's open hat is cut by the next hat attack on every control path.
    cap,proof=lifetime_bound(module,1)
    sample_meta=original[BASE+0x1e8]+256*original[BASE+0x228]
    hat_directory=original[sample_meta+4]
    assert cap*9//16<len(bodies[hat_directory])
    def image(trim):
        ram=bytearray(original);cursor=min(starts);addresses={}
        ram[cursor:0xffc0]=bytes(0xffc0-cursor)
        for directory,body in enumerate(bodies):
            if directory in aliases:continue
            body=replacements.get(directory,body)
            if trim and directory==hat_directory:
                body=bytearray(body[:cap//16*9]);body[-9]=(body[-9]&~2)|1;body=bytes(body)
            addresses[directory]=cursor;ram[cursor:cursor+len(body)]=body;cursor+=len(body)
            if cursor&1:cursor+=1
        for directory in range(len(bodies)):
            if directory in aliases:
                parent,offset=aliases[directory];begin=addresses[parent]+offset;loop=addresses[parent]+loops[parent]
            else:begin=addresses[directory];loop=begin+loops[directory]
            struct.pack_into('<HH',ram,0x200+directory*4,begin,loop)
        return ram,cursor
    ram,end=image(True);full,full_end=image(False)
    saved=(BASE+module_bytes+source_bytes)-end;free=0xff00-echo_bytes-end
    assert free>=32,('shared views/trim do not fit',free)
    (out/(source.stem+'.ram')).write_bytes(ram);(out/(source.stem+'-untrimmed.ram')).write_bytes(full)
    report=dict(name=source.stem,status='prepared-not-executed',saved_bytes=saved,
                spc_bytes=dict(module=module_bytes,sources=end-BASE-module_bytes,echo=echo_bytes,free=free),
                shared_entries=sequences,trimmed_sample=1,retained_frames=cap,lifetime_proof=proof,
                source_sha256=hashlib.sha256(source.read_bytes()).hexdigest())
    (out/(source.stem+'.json')).write_text(json.dumps(report,indent=2)+'\n')
    return ram,report

if __name__=='__main__':
    ram,report=prepare(ROOT/'res/BalrogTheme.it',ROOT/'out/audio-views')
    print(json.dumps(report,indent=2))
