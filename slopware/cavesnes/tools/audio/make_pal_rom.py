"""Create a PAL-header sibling of the native ExHiROM, preserving game code."""
from pathlib import Path
import argparse,hashlib,json,struct
from package_exhirom import mirrored_checksum

def make_pal(source,target):
    original=source.read_bytes();body=bytearray(original)
    assert len(body)in(0x600000,0x800000) and body[0x40ffd5]==0x35,'expected native 6 or 8 MiB ExHiROM'
    complement,checksum=struct.unpack_from('<HH',body,0x40ffdc)
    assert complement^checksum==0xffff and mirrored_checksum(body)==checksum,'source checksum invalid'
    # Nintendo country 2 = Europe/PAL. Mesen Auto uses this region byte.
    body[0x40ffd9]=2
    body[0x40ffdc:0x40ffe0]=bytes(4)
    checksum=(mirrored_checksum(body)+(1020 if len(body)==0x600000 else 510))&0xffff
    struct.pack_into('<HH',body,0x40ffdc,checksum^0xffff,checksum)
    assert mirrored_checksum(body)==checksum
    differences=[i for i,(a,b) in enumerate(zip(original,body)) if a!=b]
    assert all(i==0x40ffd9 or 0x40ffdc<=i<0x40ffe0 for i in differences)
    target.write_bytes(body)
    report=dict(source=str(source.resolve()),source_sha256=hashlib.sha256(original).hexdigest(),
        rom=str(target.resolve()),rom_sha256=hashlib.sha256(body).hexdigest(),region='PAL Europe (2)',
        changed_offsets=differences,checksum=checksum,scope='Header/checksum variant; game code is unchanged.')
    target.with_suffix('.header.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('source',type=Path);parser.add_argument('target',type=Path)
    args=parser.parse_args();print(json.dumps(make_pal(args.source,args.target),indent=2))
