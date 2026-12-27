"""Allocate only linker padding in the current established-ABI Zombies ROM."""
from pathlib import Path
import re,json
from lzss import compress,decompress
r=Path(__file__).resolve().parents[1];base=r/'build/optimized';raw=(base/'SNESZombies.sfc').read_bytes();mapping=(base/'SNESZombies.map').read_text();used=[];code_end=0;constants_end=0
for line in mapping.splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\d+\s+(\.[\w.]+)\s*$',line)
 if not m:continue
 v,l,n=map(lambda x:int(x,16),m.group(1,2,3));name=m[4]
 if l<0x8000 or name in ['.bss','.noinit','.zp.bss','.zp.data']:continue
 off=((l>>16)&127)*32768+(l&32767)
 if name=='.overlay':off=0x20000
 if off+n<=len(raw):used.append((off,off+n,name))
 if l>>16==0 and name!='.header':constants_end=max(constants_end,l+n)
 if l>>16==11:code_end=max(code_end,l+n)
constant_budget=2816  # Diggy currently uses 2668 bytes; retain 148 bytes of headroom.
constant_at=(constants_end+15)&~15;assert constant_at+constant_budget<=0xfc60,(hex(constant_at),'bank-zero constants do not fit')
code_at=((code_end+15)&~15)-0xb8000+0x58000;assert 0x58000<=code_at<0x60000
used += [(constant_at-0x8000,constant_at-0x8000+constant_budget,'Dig constants'),(0x10400,0x15b00,'Dig graphics/lookup'),(0x50000,0x57b2c,'Dig lighting'),(code_at,0x60000,'Dig compressed code'),(0x7e000,0x7e800,'launcher'),(0x7c60,0x7fc0,'bank-zero dispatch')]
free=[]
for bank in range(16):
 start=bank*32768;end=start+32768;intervals=sorted((max(a,start),min(b,end))for a,b,_ in used if a<end and b>start);cursor=start
 for a,b in intervals:
  if cursor<a:free.append([cursor,a])
  cursor=max(cursor,b)
 if cursor<end:free.append([cursor,end])
def allocate(n):
 for span in free:
  a=(span[0]+15)&~15
  if a+n<=span[1]:span[0]=a+n;return a
 raise RuntimeError('No ROM padding span for '+str(n))
tree_at=allocate(1020);tail_capacity=4608;tail_at=allocate(tail_capacity)
audio=(r/'vendor/diggame/audio/build/payload.bin').read_bytes();stored=audio.rstrip(b'\0');chunks=[]
for at in range(0,len(stored),1024):
 part=stored[at:at+1024];packed=compress(part);assert decompress(packed,len(part))==part;dest=allocate(len(packed));chunks.append({'logical':at,'rom_offset':dest,'bytes':len(packed),'raw_bytes':len(part),'bank':dest//32768,'offset':0x8000+dest%32768})
header='#define MULTICART_AUDIO_STORED_BYTES %du\n'%len(stored)+'static const unsigned char multicart_audio_bank[%d]={%s};\nstatic const unsigned short multicart_audio_offset[%d]={%s};\nstatic const unsigned short multicart_audio_size[%d]={%s};\n'%(len(chunks),','.join(str(c['bank'])for c in chunks),len(chunks),','.join(str(c['offset'])for c in chunks),len(chunks),','.join(str(c['raw_bytes'])for c in chunks))
(r/'vendor/diggame/audio/build/multicart_audio.h').write_text(header)
layout={'base':'build/optimized','dig_constants':constant_at,'dig_constants_budget':constant_budget,'dig_code':code_at,'dig_code_capacity':0x60000-code_at,'dig_code_tail':tail_at,'dig_code_tail_capacity':tail_capacity,'huffman_tree':tree_at,'audio':chunks,'free_after_reservations':sum(b-a for a,b in free),'free_spans':free,'audio_logical_bytes':len(audio),'audio_stored_bytes':len(stored),'audio_compressed_bytes':sum(c['bytes']for c in chunks)}
(r/'build/dig-overlay').mkdir(parents=True,exist_ok=True)
(r/'build/dig-overlay/layout.json').write_text(json.dumps(layout,indent=2)+'\n')
link=r/'vendor/diggame/shared/port/llvm-mos/multicart.ld';text=link.read_text();text=re.sub(r'constants \(r\) : ORIGIN = 0x[0-9a-f]+, LENGTH = 0x[0-9a-f]+',f'constants (r) : ORIGIN = 0x{constant_at:x}, LENGTH = 0x{constant_budget:x}',text);text=re.sub(r'ASSERT\(ADDR\(\.rodata\).*',f'ASSERT(ADDR(.rodata)+SIZEOF(.rodata)+SIZEOF(.data)<=0x{constant_at+constant_budget:x},"Diggy constants exceed ROM padding")',text);link.write_text(text)
print('Dig constants',hex(constant_at),'code capacity',layout['dig_code_capacity'],'plus',tail_capacity,'byte tail; SPC zeros saved',len(audio)-len(stored),'free',layout['free_after_reservations'])
