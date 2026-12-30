"""Validate every stage against its actual compiled bytes and WRAM capacity."""
from pathlib import Path
import hashlib,json,re,struct
ROOT=Path(__file__).resolve().parents[2]

def decode(packed):
    size=int.from_bytes(packed[:2],'big');cursor=2;mask=0;data=bytearray()
    while len(data)<size:
        if not mask:token=packed[cursor];cursor+=1;mask=128
        if token&mask:
            code=int.from_bytes(packed[cursor:cursor+2],'big');cursor+=2
            distance=(code>>4)+3;length=(code&15)+3
            assert distance<=len(data) and len(data)+length<=size,'invalid SLZ back-reference'
            for _ in range(length):data.append(data[-distance])
        else:data.append(packed[cursor]);cursor+=1
        mask>>=1
    return data

def audit(output):
    capacity=int(re.search(r'#define STAGE_BLOCK_CAPACITY (\d+)',(ROOT/'src/stage.h').read_text())[1])+8
    row_capacity=int(re.search(r'stageTable\[(\d+)\]',(ROOT/'src/stage.c').read_text())[1])
    compiled={}
    for path in (ROOT/'src').glob('data_converted_part*.c'):
        for name,body in re.findall(r'const unsigned char PXM_(\w+)\[\] = \{(.*?)\};',path.read_text(),re.S):
            compiled[name]=bytes(int(v,16) for v in re.findall(r'0x([\da-fA-F]{2})',body))
    rows=[]
    for path in sorted((ROOT/'res/Stage').glob('*.cpxm')):
        packed=path.read_bytes();data=decode(packed)
        assert len(data)>=8 and data[:3]==b'PXM',path
        width,height=struct.unpack_from('<HH',data,4)
        assert 0<width and 0<height<=row_capacity and width*height+8<=len(data)<=capacity,('stage exceeds WRAM',path,width,height,len(data),capacity)
        actual=compiled.get(path.stem)
        compiled_report=None
        if actual is not None:
            native=decode(actual);nw,nh=struct.unpack_from('<HH',native,4)
            assert (nw,nh)==(width,height) and len(native)<=capacity,('compiled stage exceeds capacity/dimensions',path)
            # Existing SNES atlas conversion remaps tile IDs in 11 maps.
            # Audit the bytes that actually enter the ROM independently.
            compiled_report=dict(packed_sha256=hashlib.sha256(actual).hexdigest(),
                                 unpacked_bytes=len(native),tile_remapped=native!=data)
        else:
            assert path.stem=='Cook','unexpected uncompiled stage'
        rows.append(dict(map=path.stem,width=width,height=height,unpacked_bytes=len(data),
                         packed_sha256=hashlib.sha256(packed).hexdigest(),compiled=compiled_report))
    assert len(rows)==95,'stage inventory changed; review all dimensions/capacities'
    assert len(compiled)==94 and set(compiled)=={r['map'] for r in rows if r['compiled']},'compiled stage inventory changed'
    report=dict(status='passed',stages=len(rows),compiled_stages=len(compiled),capacity=capacity,row_capacity=row_capacity,
                largest=max(rows,key=lambda r:r['unpacked_bytes']),maps=rows)
    Path(output).write_text(json.dumps(report,indent=2)+'\n')
    print('Stage WRAM audit:',len(rows),'maps; maximum',report['largest']['unpacked_bytes'],'bytes; capacity',capacity)
    return report

if __name__=='__main__':
    out=ROOT/'out/upstream-checks';out.mkdir(parents=True,exist_ok=True)
    audit(out/'stage-assets.json')
