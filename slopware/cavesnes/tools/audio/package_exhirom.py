# SPDX-License-Identifier: BSD-3-Clause
"""Project-owned ExHiROM packager; derived from the SDK HiROM packager.

Retains its ELF/placement checks. The SDK checkout is not changed.
The bank-zero reset/header live in physical ROM bank $40. Native game
code/data remain at $C0..$FF; the audio package occupies $41..$7D.
"""
import hashlib,json,struct
from pathlib import Path

def mirrored_checksum(rom):
    """48-Mbit checksum mirrors the final 2 MiB into the 8-MiB map.

    Nintendo Development Manual Book 1, 1-2-21; ROM_header#Checksum on
    https://snes.nesdev.org/wiki/ROM_header . This is not file padding.
    """
    if len(rom)==0x600000:
        return (sum(rom[:0x400000])+2*sum(rom[0x400000:]))&65535
    if len(rom)==0x800000:
        return sum(rom)&65535
    raise ValueError('expected 6 or 8 MiB ExHiROM')


def make_rom(data,*,rom_bytes=0x800000):
    def require(ok,message):
        if not ok:raise ValueError(message)
    require(len(data)>=52 and data[:7]==b'\x7fELF\x01\x01\x01','ELF32 little endian required')
    kind,machine=struct.unpack_from('<HH',data,16)
    require(kind==2 and machine==0x1966,'linked MOS executable required')
    entry,phoff,shoff,flags=struct.unpack_from('<IIII',data,24)
    require(flags&0xfff00000 in (0x01100000,0x01200000) and flags&0x100,'native SNES platform object required')
    phsize,phnum,shsize,shnum=struct.unpack_from('<HHHH',data,42)
    require(phsize==32 and shsize==40 and shnum>0,'unsupported ELF tables')
    require(phoff+phsize*phnum<=len(data) and shoff+shsize*shnum<=len(data),'truncated ELF tables')
    segments=[struct.unpack_from('<IIIIIIII',data,phoff+i*phsize) for i in range(phnum)]
    for p in segments:
        if p[0]==1:require(p[4]<=p[5] and p[1]+p[4]<=len(data),'invalid load segment extent')
    output={};placements=[]
    for i in range(shnum):
        _,typ,attr,addr,offset,size,_,_,_,_=struct.unpack_from('<IIIIIIIIII',data,shoff+i*shsize)
        if not attr&2 or typ==8 or size==0:continue
        require(offset+size<=len(data),'truncated allocated section')
        loads=[p for p in segments if p[0]==1 and p[1]<=offset and offset+size<=p[1]+p[4] and p[2]+offset-p[1]==addr]
        require(len(loads)==1,'allocated section has ambiguous/missing load mapping')
        p=loads[0];physical=p[3]+offset-p[1]
        if 0xc00000<=physical and physical+size<=0x1000000:position=physical-0xc00000
        elif 0xf000<=physical and physical+size<=0x10000:position=0x400000+physical
        elif 0x400000<=physical and physical+size<=0x40f000:position=physical
        elif 0x410000<=physical and physical+size<=0x7e0000:position=physical
        elif 0x3e8000<=physical and physical+size<=0x3f0000:position=physical+0x400000
        elif 0x3f8000<=physical and physical+size<=0x400000:position=physical+0x400000
        else:raise ValueError('load bytes outside declared ExHiROM regions: '+hex(physical))
        # SRAM overrides low halves of these ExHiROM banks on bsnes and carts.
        for bank in range(0x70,0x7e):
            require(physical+size<=bank*65536 or physical>=bank*65536+0x8000,'ROM section overlaps ExHiROM SRAM shadow')
        placements.append(dict(cpu_address=addr,load_address=physical,rom_offset=position,bytes=size))
        for j,value in enumerate(data[offset:offset+size]):
            require(position+j not in output,'overlapping ExHiROM sections');output[position+j]=value
    require(output and all(i in output for i in range(0x40ffc0,0x410000)),'complete reset-bank header/vectors required')
    require(0xf000<=entry<0xffc0 and 0x400000+entry in output,'bank-zero reset entry required')
    require(output[0x40fffc]+256*output[0x40fffd]==entry,'reset vector disagrees with entry')
    require(output[0x40ffd5] in (0x21,0x31),'source SDK must use its supported HiROM header')
    require(rom_bytes in (0x600000,0x800000),'expected a 6 or 8 MiB target')
    require(max(output)<rom_bytes,
            'linked bytes exceed selected ROM target; relocate/compress live sections before packaging')
    rom=bytearray([255])*rom_bytes
    for position,value in output.items():rom[position]=value
    rom[0x40ffd5]=0x35;rom[0x40ffd7]=13
    # Four primary/backup save slots use an 8 KiB HiROM SRAM window.
    rom[0x40ffd6]=2;rom[0x40ffd8]=3
    rom[0x40ffdc:0x40ffe0]=bytes(4)
    header_copies=2 if rom_bytes==0x600000 else 1
    checksum=(mirrored_checksum(rom)+510*header_copies)&65535
    rom[0x40ffdc:0x40ffe0]=struct.pack('<HH',checksum^65535,checksum)
    require(mirrored_checksum(rom)==checksum,'checksum construction failed')
    return bytes(rom),dict(mapper='FastROM ExHiROM $35',battery_sram_bytes=8192,native_dbr=126 if flags&0xfff00000==0x01200000 else 0,entry=entry,populated_bytes=len(output),rom_bytes=len(rom),checksum=checksum,placements=placements)
