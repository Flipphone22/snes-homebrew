from pathlib import Path
import sys,re,struct,json,hashlib,subprocess
from elf32 import read
from lzss import compress,decompress
from huffman import encode_blocks,decode
r=Path(__file__).resolve().parents[1];out=r/'build/multicart';out.mkdir(exist_ok=True);layout=json.loads((r/'build/dig-overlay/layout.json').read_text());base=r/layout['base'];rom=bytearray((base/'SNESZombies.sfc').read_bytes());sections,dig,entry=read(r/'build/dig-overlay/dig.elf');code=sections['.text']['data'];dlz=compress(code);tree,blocks=encode_blocks([dlz]);packed=blocks[0]
assert decode(packed,len(dlz),tree)==dlz and decompress(dlz,len(code))==code
capacity=layout['dig_code_capacity'];assert len(packed)<=capacity+layout['dig_code_tail_capacity'];assert len(tree)<=1020
syms={};mapping=(base/'SNESZombies.map').read_text()
for line in mapping.splitlines():
 m=re.match(r'^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+([\w.]+)\s*$',line)
 if m:syms[m[2]]=int(m[1],16)
def address(off):return((off//32768)|128,0x8000+(off%32768))
db,do=address(layout['dig_code']);tb,to=address(layout['huffman_tree']);xb,xo=address(layout['dig_code_tail'])
meta={'DIG_CONST_OFFSET':sections['.rodata']['address'],'DIG_CONST_BYTES':sections['.rodata']['size']+sections['.data']['size'],'DIG_NMI':dig['NMI'],'DIG_ENTRY':entry,'ZOMBIE_ENTRY':int.from_bytes(rom[0x7ffc:0x7ffe],'little'),'ZOMBIE_NMI':syms['NMI'],'ZOMBIE_UPLOAD':syms['upload'],'DIG_HUFF_OFFSET':do,'DIG_HUFF_BANK':db,'DIG_HUFF_TAIL_OFFSET':xo,'DIG_HUFF_TAIL_BANK':xb,'DIG_LZ_BYTES':len(dlz),'DIG_CODE_BYTES':len(code),'ZOMBIE_HUFF_OFFSET':0,'ZOMBIE_HUFF_BANK':0,'ZOMBIE_LZ_BYTES':0,'ZOMBIE_CODE_BYTES':0,'ZOMBIE_CODE_DEST':0,'TREE_OFFSET':to,'TREE_BANK':tb}
(r/'multicart/meta.inc').write_text('\n'.join('.equ %s,%d'%p for p in meta.items())+'\n')
accepted=Path(__import__('os').environ.get('SNES_TOOLCHAIN','toolchains/CURRENT-ACCEPTED.txt')).read_text();print(accepted,flush=True);fields={k.strip():v.strip().split('  ')[0]for line in accepted.splitlines()if '='in line for k,v in [line.split('=',1)]}
def linux(p):s=str(Path(p).resolve()).replace('\\','/');return'/mnt/'+s[0].lower()+s[2:]
cmd=['wsl','-d','Ubuntu','--cd',linux(r/'multicart'),'--',linux(Path(fields['toolchain'])/'clang'),'--config='+linux(r/'toolchains/native-sdk/bin/zombies-legacy.cfg'),'-mcpu=mosw65816','-nostdlib','-T','loader.ld','loader.s','-Wl,-Map,'+linux(out/'loader.map'),'-o',linux(out/'loader.elf')]
subprocess.run(cmd,check=True);loader,ls,_=read(out/'loader.elf');assert loader['.boot']['size']<=2048
regions=[]
def place(off,data,name):
 assert 0<=off<=off+len(data)<=524288
 assert not any(rom[off:off+len(data)]),(name,hex(off))
 assert not any(off<v['rom_offset']+v['bytes'] and off+len(data)>v['rom_offset'] for v in regions),name
 rom[off:off+len(data)]=data;regions.append({'name':name,'rom_offset':off,'bytes':len(data)})
constants=sections['.rodata']['data']+sections['.data']['data'];place(layout['dig_constants']-0x8000,constants,'Dig constants and initializers')
for name in ['.graphics','.tile_lookup','.terrain_lookup','.lighting']:
 s=sections[name];place((s['address']>>16)*32768+(s['address']&32767),s['data'],'Dig '+name)
place(layout['dig_code'],packed[:capacity],'Dig code compressed')
if len(packed)>capacity:place(layout['dig_code_tail'],packed[capacity:],'Dig code compressed tail')
place(layout['huffman_tree'],tree,'Huffman tree')
audio=(r/'vendor/diggame/audio/build/payload.bin').read_bytes();reconstructed=bytearray(len(audio))
for chunk in layout['audio']:
 raw=audio[chunk['logical']:chunk['logical']+chunk['raw_bytes']];data=compress(raw);assert len(data)==chunk['bytes'];place(chunk['rom_offset'],data,'SPC compressed page');reconstructed[chunk['logical']:chunk['logical']+len(raw)]=decompress(data,len(raw))
assert bytes(reconstructed)==audio
for name in ['.entry','.boot']:
 s=loader[name];place((s['address']>>16)*32768+(s['address']&32767),s['data'],'Launcher '+name)
for at in [0x7fea,0x7ffa]:struct.pack_into('<H',rom,at,ls['multicart_nmi'])
struct.pack_into('<H',rom,0x7ffc,ls['multicart_reset']);rom[0x7fc0:0x7fd5]=b'SNES ZOMBIES + DIGGY'.ljust(21,b' ')
rom[0x7fd6]=0;rom[0x7fd8]=0
assert len(rom)==524288 and rom[0x7fd5]==0x30
rom[0x7fdc:0x7fe0]=b'\xff\xff\0\0';checksum=sum(rom)&65535;struct.pack_into('<HH',rom,0x7fdc,checksum^65535,checksum);assert sum(rom)&65535==checksum
(out/'SNESCollection.sfc').write_bytes(rom)
for n,v in dig.items():
 if re.match(r'^\w+$',n):syms['dig_'+n]=v
for n,v in ls.items():
 if re.match(r'^\w+$',n):syms['mc_'+n]=v|0x800000 if v>=0x10000 else v
syms['mc_choice']=0x1d00;syms['mc_boot_phase']=0x1d01
syms['mc_dig_constants']=sections['.rodata']['address']
(out/'symbols.lua').write_text('return {'+','.join('%s=%d'%p for p in syms.items()if re.match(r'^\w+$',p[0]))+'}\n')
(out/'dig-code.bin').write_bytes(code);(out/'dig-constants.bin').write_bytes(constants);(out/'dig-code.huf').write_bytes(packed);(out/'huffman.bin').write_bytes(tree)
resident=re.search(r'^\s*8000\s+8000\s+([0-9a-f]+)\s+\d+\s+\.text\s*$',mapping,re.M);size=int(resident[1],16);(out/'zombies-code.bin').write_bytes((base/'SNESZombies.sfc').read_bytes()[:size])
report={'status':'built','rom_sha256':hashlib.sha256(rom).hexdigest(),'standalone_sha256':hashlib.sha256((base/'SNESZombies.sfc').read_bytes()).hexdigest(),'bytes':len(rom),'format':'FastROM LoROM','checksum':hex(checksum),'dig_code_bytes':len(code),'dig_compressed_bytes':len(packed),'dig_code_tail_bytes':max(0,len(packed)-capacity),'zombies_code_replaced_bytes':0,'decoder_bytes':loader['.entry']['size']+loader['.boot']['size'],'huffman_bytes':len(tree),'audio_payload_bytes':len(audio),'audio_rom_bytes':layout['audio_compressed_bytes'],'spc_zero_bytes_saved':len(audio)-layout['audio_stored_bytes'],'spc_lz_bytes_saved':layout['audio_stored_bytes']-layout['audio_compressed_bytes'],'spc_bytes_saved':len(audio)-layout['audio_compressed_bytes'],'free_after_reservations':layout['free_after_reservations'],'regions':regions,'metadata':meta,'accepted':fields,'sources':{p:hashlib.sha256((r/p).read_bytes()).hexdigest()for p in ['tools/build_multicart.py','tools/lzss.py','tools/huffman.py','tools/elf32.py','tools/layout_multicart.py','tools/build_dig_overlay.py','multicart/loader.s','multicart/loader.ld','multicart/meta.inc','build/dig-overlay/dig.elf','build/dig-overlay/layout.json','build/optimized/SNESZombies.sfc','build/optimized/SNESZombies.map']}}
(out/'build-report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k not in ['regions','sources','metadata','accepted']},indent=2))
