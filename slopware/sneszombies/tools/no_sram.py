"""Jam header and optional C SRAM gate, for the established dual cartridge.

Only two three-byte transport entry redirects, a reserved padding arena, and
the header change. This also adapts the previously validated ROM without
promoting unrelated, unfinished engine work.
"""
from pathlib import Path
import argparse,hashlib,json,re,struct,subprocess
from elf32 import read

ROOT=Path(__file__).resolve().parents[1]
def linux(p):
 s=str(Path(p).resolve()).replace('\\','/');return '/mnt/'+s[0].lower()+s[2:]

def adapt(rom,mapping,out,fields):
 assert len(rom)==524288 and rom[0x7fd5]==0x30
 assert not any(rom[0x7c80:0x7fc0]),'Optional SRAM arena is occupied'
 out.mkdir(parents=True,exist_ok=True)
 symbols={}
 for line in mapping.read_text().splitlines():
  m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$',line)
  if m:symbols[m[2]]=int(m[1],16)
 raw='/* Unmodified compiled far-memory transports, copied before redirect. */\n.section .raw,"ax",@progbits\n'
 for name in ['sram_read','sram_write']:
  address=symbols[name];assert 0x8000<=address<0xfc60
  blob=rom[address-0x8000:address-0x8000+13]
  assert blob[:2]==bytes([0xa2,31]) and blob[-1]==0x60,(name,blob.hex())
  raw+='.global raw_%s\nraw_%s:\n.byte %s\n'%(name,name,','.join(str(v)for v in blob))
 (out/'raw.s').write_text(raw)
 link='''ENTRY(optional_sram_read)
__rc0 = 0;
INCLUDE imag-regs.ld
save_buffer = SAVE_BUFFER;
MEMORY {
 code (rx) : ORIGIN = 0xfc80, LENGTH = 0x330
 ram (rw) : ORIGIN = 0x1d10, LENGTH = 0x70
 zp (rw) : ORIGIN = 0x20, LENGTH = 0
}
SECTIONS {
 .text : { *(.raw) *(.text .text.*) *(.rodata .rodata.*) } > code
 .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) } > ram
 .noinit (NOLOAD) : { *(.noinit .noinit.*) } > ram
 .data : { *(.data .data.*) } > ram
 .zp : { *(.zp.bss .zp.data .zp.*) } > zp
}
ASSERT(SIZEOF(.data)==0,"probe must not need a separate initializer")
ASSERT(SIZEOF(.zp)==0,"probe must not allocate the engine's occupied DP")
'''.replace('SAVE_BUFFER',str(symbols['save_buffer']))
 (out/'probe.ld').write_text(link)
 cmd=['wsl','-d','Ubuntu','--cd',linux(ROOT),'--',linux(Path(fields['toolchain'])/'clang'),
  '--config='+linux(ROOT/'toolchains/native-sdk/bin/zombies-legacy.cfg'),'-mcpu=mosw65816',
  '-Os','-flto=full','-fnonreentrant','-fno-stack-protector','-ffunction-sections','-fdata-sections',
  '-nostdlib','-Wl,--gc-sections','-Wl,--undefined=optional_sram_read','-Wl,--undefined=optional_sram_write','-Wl,--undefined=optional_sram_available',
  '-Wl,-T,'+linux(out/'probe.ld'),'-Wl,-Map,'+linux(out/'probe.map'),
  str(ROOT/'src/optional_sram.c'),linux(out/'raw.s'),'-o',linux(out/'probe.elf')]
 # WSL must receive Linux source paths as well as Linux tool paths.
 cmd[cmd.index(str(ROOT/'src/optional_sram.c'))]=linux(ROOT/'src/optional_sram.c')
 subprocess.run(cmd,cwd=ROOT,check=True)
 sections,gate,_=read(out/'probe.elf');code=sections['.text'];assert code['size']<=816
 modified=bytearray(rom);start=code['address']-0x8000
 modified[start:start+code['size']]=code['data']
 redirects=[]
 for name in ['sram_read','sram_write']:
  at=symbols[name]-0x8000;target=gate['optional_'+name]
  modified[at:at+3]=bytes([0x4c,target&255,target>>8]);redirects.append({'offset':at,'target':target})
 modified[0x7fd6]=0;modified[0x7fd8]=0
 modified[0x7fdc:0x7fe0]=bytes(4);checksum=(sum(modified)+510)&65535
 struct.pack_into('<HH',modified,0x7fdc,checksum^65535,checksum)
 assert len(modified)==524288 and sum(modified)&65535==checksum
 allowed=set(range(start,start+code['size']))|set(range(0x7fc0,0x8000))
 for patch in redirects:allowed.update(range(patch['offset'],patch['offset']+3))
 for i,(a,b)in enumerate(zip(rom,modified)):assert a==b or i in allowed,hex(i)
 report={'status':'built','base_sha256':hashlib.sha256(rom).hexdigest(),
  'rom_sha256':hashlib.sha256(modified).hexdigest(),'bytes':len(modified),'cartridge_type':0,'sram_size':0,
  'code_bytes':code['size'],'code_address':code['address'],'redirects':redirects,
  'gate_symbols':gate,'accepted':fields,'command':cmd,
  'sources':{s:hashlib.sha256((ROOT/s).read_bytes()).hexdigest()for s in ['src/optional_sram.c','tools/no_sram.py']}}
 (out/'adaptation.json').write_text(json.dumps(report,indent=2)+'\n')
 return bytes(modified),report

def main():
 p=argparse.ArgumentParser();p.add_argument('--rom',type=Path,required=True);p.add_argument('--map',type=Path,required=True);p.add_argument('--out',type=Path,required=True);args=p.parse_args()
 accepted=Path(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')).read_text()
 fields={k.strip():v.strip().split('  ')[0]for line in accepted.splitlines()if '='in line for k,v in [line.split('=',1)]}
 rom,report=adapt(args.rom.read_bytes(),args.map,args.out,fields)
 (args.out/'SNESCollection.sfc').write_bytes(rom)
 print('Built',args.out/'SNESCollection.sfc','gate bytes',report['code_bytes'])
if __name__=='__main__':main()
