"""Relocate resident samples unchanged and retain only two pattern pages.

Staging snapshots deliberately fail the ordinary echo budget. They are never
executed. Every source byte and every decoded pattern event is checked before
the compact image is handed to the CPU loader.
"""
from pathlib import Path
import hashlib,json,math,re,struct,subprocess
from itfile import ITFile
from verify_patterns import verify

ROOT=Path(__file__).resolve().parents[2]
BASE=0x1e00

def pattern_data(ram,address):
    rows=ram[address]+1;at=address+1;left=0;copy=False;pointer=0;raw=bytearray()
    def byte():
        nonlocal at,left,copy,pointer
        if not left:
            token=ram[at];at+=1;copy=bool(token&128)
            if copy:left=(token&127)+4;pointer=int.from_bytes(ram[at:at+2],'little');at+=2
            else:left=token+1;pointer=at;at+=left
        value=ram[pointer];pointer+=1;left-=1;raw.append(value);return value
    for row in range(rows):
        mask=byte()
        for channel in range(8):
            if not(mask&(1<<channel)):continue
            flags=byte()
            for bit in range(4):
                if flags&(16<<bit):
                    byte()
                    if bit==3:byte()
    assert not left,'pattern token extends beyond final row'
    page=bytearray([rows-1])
    for start in range(0,len(raw),128):
        chunk=raw[start:start+128];page+=bytes([len(chunk)-1])+chunk
    page+=bytes((-len(page))%9)
    return bytes(page),bytes(raw)

def prepare(source,out,*,stream_piano=False,reserve_sfx=False,piano_half=270):
    out.mkdir(parents=True,exist_ok=True);module=ITFile(source)
    assert module.pattern_count<=64 and module.orders<=200
    snapshot=out/(source.stem+'.paging-input')
    result=subprocess.run([str(ROOT/'tools/smconv-faithful/smconv'),'--paging-input','-V','-o',str(snapshot),str(source)],capture_output=True,text=True)
    (out/(source.stem+'.log')).write_text(result.stdout+result.stderr)
    assert result.returncode==0,result.stdout+result.stderr
    match=re.search(r'SPC budget: module=(\d+) sources=(\d+) echo=(\d+) stream=0 free=(-?\d+)',result.stdout)
    assert match
    module_bytes,source_bytes,echo_bytes,old_free=map(int,match.groups())
    assert old_free<0 or reserve_sfx,'use the ordinary resident path when the whole bank fits'
    verification=verify(source,snapshot)
    original=bytearray(snapshot.read_bytes()[256:65792]);ram=bytearray(original)
    def ptr(low,high,index):return original[BASE+low+index]+256*original[BASE+high+index]
    pages=[];decoded=[]
    for index in range(module.pattern_count):
        page,raw=pattern_data(original,ptr(0xe8,0x128,index));pages.append(page);decoded.append(raw)
    pattern_start=BASE+630
    instrument_start=min(ptr(0x168,0x1a8,i) for i in range(module.instrument_count))
    capacity=((max(map(len,pages))+17)//18)*18
    slots=[pattern_start,pattern_start+capacity+18]
    old_size=instrument_start-pattern_start;new_size=2*(capacity+18)
    new_size+=(old_size-new_size)&1 # preserve all sample alignment
    saved=old_size-new_size
    pattern_saved=saved
    assert saved>0
    if not stream_piano:assert old_free+saved>=32,('paging does not cure RAM deficit',old_free,saved)
    ram[pattern_start:0xff00]=bytes(0xff00-pattern_start)
    body=original[instrument_start:0xff00]
    ram[instrument_start-saved:0xff00-saved]=body
    for low,high,count in [(0x168,0x1a8,module.instrument_count),(0x1e8,0x228,module.sample_count)]:
        for index in range(count):
            value=ptr(low,high,index)-saved
            ram[BASE+low+index]=value&255;ram[BASE+high+index]=value>>8
    # DSP source directory entries are the only absolute sample-body pointers.
    for address in range(0x200,0x300,2):
        value=int.from_bytes(original[address:address+2],'little')
        if value:
            assert value>=instrument_start
            struct.pack_into('<H',ram,address,value-saved)
    orders=list(module.order_list)+[255]*(200-module.orders)
    def position(order):
        for _ in range(201):
            if order>=module.orders or orders[order]==255:order=0
            if orders[order]==254:order+=1;continue
            assert orders[order]<module.pattern_count
            return order
        raise ValueError('empty order list')
    next_orders=[]
    for order in range(200):
        if orders[order]>=254:next_orders.append(position(0));continue
        following=position(order+1)
        for row_index,row in enumerate(module.patterns[orders[order]]):
            jumps=[e['effect'][1] for e in row if e.get('effect',(0,0))[0]==2]
            breaks=[e for e in row if e.get('effect',(0,0))[0]==3]
            # No guessed successor: reject control flow not yet scheduled.
            assert not breaks,'pattern-break paging needs row-aware prefetch'
            if jumps:
                assert row_index==len(module.patterns[orders[order]])-1 and len(jumps)==1
                following=position(jumps[0])
        next_orders.append(following)
    assert position(0)==0,'initial skipped order requires explicit startup handling'
    first=orders[0];second=orders[next_orders[0]]
    for index in range(module.pattern_count):
        ram[BASE+0xe8+index]=slots[0]&255;ram[BASE+0x128+index]=slots[0]>>8
    for slot in slots:ram[slot+capacity:slot+capacity+18]=bytes([0xa5])*18
    ram[slots[0]:slots[0]+len(pages[first])]=pages[first]
    if second!=first:
        ram[slots[1]:slots[1]+len(pages[second])]=pages[second]
        ram[BASE+0xe8+second]=slots[1]&255;ram[BASE+0x128+second]=slots[1]>>8
    # Prove relocation kept instrument/sample bytes and every BRR payload.
    used_end=BASE+module_bytes+source_bytes
    assert ram[instrument_start-saved:used_end-saved]==original[instrument_start:used_end]
    free=old_free+saved;echo_start=0xff00-echo_bytes
    stream=None
    if stream_piano:
        assert source.stem=='RunningHell'
        # Piano 1 has a long attack but is played at only 4.4..11.1 kHz.
        # Keep 640 attack frames resident to cover CPU polling/upload latency.
        # Tail BRR bytes (including loop predictor history) are never reencoded.
        begin,loop=struct.unpack_from('<HH',ram,0x200)
        stop=begin
        while not(ram[stop]&1):stop+=9
        stop+=9;body=bytes(ram[begin:stop]);loop_offset=loop-begin
        half=piano_half;attack_bytes=432;head_bytes=288;kept=half*4;recovered=len(body)-kept
        assert half%9==0 and loop_offset%9==0 and recovered>0
        blocks=[bytearray(body[i:i+9]) for i in range(0,len(body),9)]
        for block in blocks:block[0]&=~3
        attack=bytearray(b''.join(blocks[:attack_bytes//9]));attack[head_bytes-9]|=3;attack[-9]|=3
        loop_blocks=blocks[loop_offset//9:]
        stream_blocks=blocks[attack_bytes//9:]
        # The steady ROM loop starts on a chunk boundary. Its phase continues
        # the exact original BRR loop; LCM alignment avoids any inserted frames.
        pre_chunks=math.ceil((loop_offset-attack_bytes)/half)
        prefix_blocks=pre_chunks*(half//9)
        phase=(prefix_blocks-(loop_offset-attack_bytes)//9)%len(loop_blocks)
        while len(stream_blocks)<prefix_blocks:stream_blocks+=loop_blocks
        stream_blocks=stream_blocks[:prefix_blocks]
        steady_blocks=math.lcm(half//9,len(loop_blocks))
        stream_blocks += [loop_blocks[(phase+i)%len(loop_blocks)] for i in range(steady_blocks)]
        chunks=[]
        for i in range(0,len(stream_blocks),half//9):
            chunk=bytearray(b''.join(stream_blocks[i:i+half//9]));assert len(chunk)==half
            chunk[-9]|=3;chunks.append(bytes(chunk))
        # Independent sequence comparison over attack, prefix and 8 loop cycles.
        expected=[];cursor=attack_bytes//9
        for i in range(prefix_blocks+steady_blocks*8):
            if cursor>=len(blocks):cursor=loop_offset//9
            expected.append(bytes(blocks[cursor]));cursor+=1
        actual=[]
        for n in range(pre_chunks+steady_blocks//(half//9)*8):
            index=n if n<len(chunks) else pre_chunks+(n-pre_chunks)%(len(chunks)-pre_chunks)
            for at in range(0,half,9):
                block=bytearray(chunks[index][at:at+9]);block[0]&=~3;actual.append(bytes(block))
        assert actual==expected
        end=used_end-saved
        ram[begin+kept:end-recovered]=ram[stop:end]
        ram[end-recovered:end]=bytes(recovered)
        ram[begin:begin+kept]=b''.join(chunks[:4])
        for address in range(0x200,0x220,4):
            start,lp=struct.unpack_from('<HH',ram,address)
            if not start:continue
            if address==0x200:start=0x220;lp=BASE+0x20+module.orders
            else:
                assert start>=stop
                start-=recovered;lp-=recovered
            struct.pack_into('<HH',ram,address,start,lp)
        assert module.orders==49 and module.sample_count==8
        tail_address=BASE+0x20+module.orders
        assert tail_address+attack_bytes-head_bytes<=BASE+0xe8
        ram[0x220:0x220+head_bytes]=attack[:head_bytes]
        ram[tail_address:tail_address+attack_bytes-head_bytes]=attack[head_bytes:]
        source_bytes-=recovered;saved+=recovered;free+=recovered
        stream=dict(voice=0,attack=0x220,attack_tail=tail_address,attack_bytes=attack_bytes,head_bytes=head_bytes,half_bytes=half,ring=[begin+i*half for i in range(4)],
                    source_brr_bytes=len(body),source_loop_offset=loop_offset,
                    source_brr_sha256=hashlib.sha256(body).hexdigest(),
                    chunk_count=len(chunks),loop_chunk=pre_chunks,
                    block_sequence_exact=True,retained_bytes=kept,
                    original_pcm_sample_rate_unchanged=True)
        (out/(source.stem+'.music-stream')).write_bytes(b''.join(chunks))
        (out/(source.stem+'.resident-source.brr')).write_bytes(body)
    assert used_end-saved<=echo_start and free>=32,('paging does not cure RAM deficit',free)
    report=dict(name=source.stem,status='prepared-not-executed',slots=slots,capacity=capacity,
                slot_guards=[[s+capacity,s+capacity+18] for s in slots],saved_bytes=saved,
                spc_bytes=dict(module=module_bytes-pattern_saved,sources=source_bytes,echo=echo_bytes,free=free),
                patterns=verification['patterns'],events=verification['events'],
                orders=orders,next_orders=next_orders,
                page_sizes=list(map(len,pages)),page_hashes=[hashlib.sha256(p).hexdigest() for p in pages],
                source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                minimum_pattern_seconds=min(map(len,module.patterns))*module.initial_speed*2.5/module.initial_tempo,
                music_stream=stream)
    (out/(source.stem+'.ram')).write_bytes(ram)
    (out/(source.stem+'.pages')).write_bytes(b''.join(pages))
    (out/(source.stem+'.json')).write_text(json.dumps(report,indent=2)+'\n')
    return ram,pages,report

if __name__=='__main__':
    ram,pages,report=prepare(ROOT/'res/OntoGrasstown.it',ROOT/'out/audio-paging')
    print(json.dumps({k:v for k,v in report.items() if k not in ['orders','next_orders','page_hashes','page_sizes']},indent=2))
