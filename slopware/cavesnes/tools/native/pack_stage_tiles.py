"""Lossless load-time packing of native planar tiles; active sprites stay raw."""
from collections import defaultdict,deque
from pathlib import Path
import hashlib,json,re

ROOT=Path(__file__).resolve().parents[2]
# ROM to spend on tilesets that stay unpacked, beyond their packed size. These
# go straight to video memory, so that a room opens sooner.
RAW_EXTRA_BYTES=50000


def encode(raw):
    """SLZ16, matching stage.c's existing bounded C decoder."""
    assert 0<len(raw)<=65535
    output=bytearray(len(raw).to_bytes(2,'big'));positions=defaultdict(deque);at=0
    while at<len(raw):
        flag_at=len(output);output.append(0)
        for bit in range(8):
            if at==len(raw):break
            key=raw[at:at+3];candidates=positions[key]
            while candidates and at-candidates[0]>4098:candidates.popleft()
            best=0;distance=0
            for previous in reversed(candidates):
                gap=at-previous
                if gap<3:continue
                count=3
                while count<18 and at+count<len(raw) and raw[previous+count]==raw[at+count]:count+=1
                if count>best:best=count;distance=gap
                if best==18:break
            step=best if best>=3 else 1
            if best>=3:
                output[flag_at]|=128>>bit
                output.extend((((distance-3)<<4)|(best-3)).to_bytes(2,'big'))
            else:output.append(raw[at])
            for cursor in range(at,at+step):
                if cursor+3<=len(raw):positions[raw[cursor:cursor+3]].append(cursor)
            at+=step
    from audit_stage_assets import decode
    assert bytes(decode(output))==raw
    return bytes(output)


def unpack_clocks(packed,size):
    """About what cs_unpack_blocks_asm needs, from counts measured on the game."""
    at=2;singles=copies=done=0
    while done<size:
        flags=packed[at];at+=1
        for bit in range(8):
            if done>=size:break
            if flags&(128>>bit):done+=(packed[at+1]&15)+3;at+=2;copies+=1
            else:done+=1;at+=1;singles+=1
    return singles*228+copies*640+size*47


def choose_raw(tilesets):
    """Names of those that save the most time for their extra ROM."""
    def gain(name):
        raw,packed=tilesets[name]
        return unpack_clocks(packed,len(raw))/(len(raw)-len(packed))
    left=RAW_EXTRA_BYTES;chosen=set()
    for name in sorted(tilesets,key=gain,reverse=True):
        raw,packed=tilesets[name];extra=len(raw)-len(packed)
        if extra<=left:chosen.add(name);left-=extra
    return chosen


def generate(overlay):
    table=(ROOT/'src/tileset.c').read_text()
    entries=re.findall(r'\{\s*(\d+),\s*(UFTC_\w+),',table)
    assert len(entries)==28
    source_paths=sorted((ROOT/'src').glob('data_converted_part*.c'))
    bodies={}
    for path in source_paths:
        for name,body in re.findall(r'const unsigned char (UFTC_\w+)\[\] = \{(.*?)\};',path.read_text(),re.S):
            assert name not in bodies,name
            bodies[name]=bytes(int(v,16) for v in re.findall(r'0x([\da-fA-F]{2})',body))
    tilesets={name:(bodies[name],encode(bodies[name])) for _,name in entries}
    unpacked=choose_raw(tilesets)
    arrays=[];report=[]
    for count,name in entries:
        # Weed retains 128 blocks although its table uploads only 122.
        # Preserve the complete source, including that currently unused tail.
        raw=bodies[name];assert int(count)*128<=len(raw)<=16384
        packed=raw if name in unpacked else tilesets[name][1]
        symbol=('cs_raw_' if name in unpacked else 'cs_packed_')+name
        arrays.append('static const uint8_t '+symbol+'['+str(len(packed))+']={\n'+
                      ''.join(' '+','.join(map(str,packed[i:i+24]))+',\n'for i in range(0,len(packed),24))+'};\n')
        table,n=re.subn(r'\b'+name+r'\b',symbol,table);assert n==1,name
        report.append(dict(name=name,unpacked=name in unpacked,raw_bytes=len(raw),packed_bytes=len(packed),
                           raw_sha256=hashlib.sha256(raw).hexdigest(),packed_sha256=hashlib.sha256(packed).hexdigest()))
    rows=re.findall(r'\{\s*\d+,\s*(\w+),\s*\w+,\s*\w+\s*\}',table)
    arrays.append('const uint8_t cs_tileset_raw[TILESET_COUNT]={'+
                  ','.join(str(int(row.startswith('cs_raw_'))) for row in rows)+'};\n')
    insert=table.index('const tileset_info_def ')
    table=table[:insert]+''.join(arrays)+'\n'+table[insert:]
    target=Path(overlay)/'tileset.c';target.write_text(table)
    result=dict(codec='SLZ16; existing stage.c decoder',stage_only=True,raw_sprite_uploads=True,
                raw_bytes=sum(row['raw_bytes']for row in report),packed_bytes=sum(row['packed_bytes']for row in report),
                scratch='stageBlocks, before the new map is loaded; no new WRAM',tilesets=report,
                inputs={str(path.relative_to(ROOT)):hashlib.sha256(path.read_bytes()).hexdigest()
                        for path in [ROOT/'src/tileset.c',Path(__file__).resolve(),*source_paths]},
                overlay_sha256=hashlib.sha256(target.read_bytes()).hexdigest())
    result['saved_bytes']=result['raw_bytes']-result['packed_bytes']
    (Path(overlay).parent/'packed-stage-tiles.json').write_text(json.dumps(result,indent=2)+'\n')
    print('Load-time stage tiles:',len(report),'tilesets,',len(unpacked),'unpacked;',result['saved_bytes'],'bytes saved',flush=True)
    return result


if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser();parser.add_argument('--overlay',type=Path,required=True)
    args=parser.parse_args();args.overlay.mkdir(parents=True,exist_ok=True);generate(args.overlay)
