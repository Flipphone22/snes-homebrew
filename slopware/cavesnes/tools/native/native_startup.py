"""Use accepted SDK startup records and a DMA channel distinct from video HDMA.

v172 fixes promoted zero AND nonzero global initialization. Never append the
old application-wide clears: they could erase correctly initialized globals.
"""
from pathlib import Path
import re,struct,sys
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'port/native'))
from elf_symbols import symbols

def initialize_low_globals(directory,include_bank0=True,audio_reserved=True,toolchain_descriptor=None):
    directory=Path(directory).resolve()
    assert directory.relative_to((ROOT/'out').resolve()).parts
    accepted=(Path(toolchain_descriptor) if toolchain_descriptor else ROOT.parent/'compiler-work/CURRENT-ACCEPTED.txt').read_text()
    assert int(re.search(r'^build\s*=\s*build-v(\d+)',accepted,re.M)[1])>=172,'This build integration requires fixed SDK startup records'
    # Keep only our derived top-level map; resolve SDK INCLUDEs from its -L path.
    for path in directory.glob('*.ld'):
        if path.name!='link.ld':path.unlink()
    script=directory/'link.ld';source=script.read_text()
    assert 'INCLUDE native65816-snes-memory.ld' in source,'refresh the matching SDK top-level map'
    if '__mos_native_dma_channel = 0;' not in source:
        source=re.sub(r'(?m)^__mos_native_dma_channel = \d;.*\n','',source)
        script.write_text('__mos_native_dma_channel = 0; /* PPU and memory DMA0, sound HDMA1, 2, 6, sky HDMA7. */\n'+source)
    (directory/'startup_zero.S').write_text('/* v172 SDK owns all zero/copy startup records. */\n')

def inspect_startup(path):
    path=Path(path);data=path.read_bytes();s=symbols(path)
    assert s['__mos_native_dma_channel']==0,'SDK memory DMA conflicts with sky HDMA'
    assert s['__mos_native_dma_stage_size']==0,'SRAM staging must be explicitly budgeted before enabling it'
    shoff=struct.unpack_from('<I',data,32)[0];stride,count=struct.unpack_from('<HH',data,46)
    sections=[struct.unpack_from('<10I',data,shoff+i*stride) for i in range(count)]
    def read(address,size):
        if not size:return b''
        for sec in sections:
            if sec[1]!=8 and sec[2]&2 and sec[3]<=address and address+size<=sec[3]+sec[5]:
                start=sec[4]+address-sec[3];return data[start:start+size]
        raise AssertionError(('startup record outside allocated ROM',hex(address),size))
    records=[]
    for kind in ['zero','copy']:
        begin=s['__mos_native_globals_'+kind+'_begin'];end=s['__mos_native_globals_'+kind+'_end']
        assert begin<=end
        cursor=begin
        while cursor<end:
            address,size=struct.unpack('<IH',read(cursor,6));cursor+=6
            assert 0<size<=65535 and address+size<=0x1000000
            if address<0x1000:
                assert address+size<=0x1000 and not(address<0x60 and address+size>0x40),'startup overlaps compiler registers/stacks'
            payload=bytes(size) if kind=='zero' else read(cursor,size)
            if kind=='copy':assert size<=256;cursor+=size+(size&1)
            assert cursor<=end
            records.append(dict(kind=kind,address=address,bytes=size,data=payload.hex()))
        assert cursor==end
    # Copy records follow clears. Build an exact byte oracle, including nonzero
    # initializers, rather than assuming every promoted byte should be zero.
    expected={}
    for row in records:
        for offset,value in enumerate(bytes.fromhex(row['data'])):expected[row['address']+offset]=value
    return dict(policy='matching SDK owns zero/copy tables; no application clear records',dma_channel=0,records=records,
                expected=[dict(address=a,value=v) for a,v in sorted(expected.items())])
