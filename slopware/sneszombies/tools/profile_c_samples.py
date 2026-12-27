"""Attribute emulator end-frame PC samples to ELF function ranges.

Statistical diagnostic only: sample shares are not exact cycle measurements.
"""
from pathlib import Path
from collections import Counter
import json,struct,sys

ROOT=Path(__file__).resolve().parents[1]
OUT=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'build/c-native'
data=(OUT/'trial.elf').read_bytes()
shoff=struct.unpack_from('<I',data,32)[0]
shsize,shnum=struct.unpack_from('<HH',data,46)
sections=[struct.unpack_from('<IIIIIIIIII',data,shoff+i*shsize)for i in range(shnum)]
functions=[]
for s in sections:
 if s[1]!=2:continue
 strings=sections[s[6]];table=data[strings[4]:strings[4]+strings[5]]
 for offset in range(s[4],s[4]+s[5],s[9]):
  name,start,size,info,other,index=struct.unpack_from('<IIIBBH',data,offset)
  if name and index and size and info&15==2:
   functions.append((start,start+size,table[name:table.index(0,name)].decode()))
functions.sort()
def owner(pc):
 for start,end,name in functions:
  if start<=pc<end:return name
 return '<unattributed>'
reports=[]
for samples in json.loads((OUT/'pc-samples.json').read_text()):
 counts=Counter();blocks=Counter();total=sum(samples.values())
 for address,n in samples.items():
  pc=int(address);counts[owner(pc)]+=n;blocks[pc&~63]+=n
 reports.append({'samples':total,'scope':'end-frame statistical PC samples during timed updates',
  'functions':[{'function':name,'samples':n,'sample_percent':100*n/total}for name,n in counts.most_common()],
  'hot_64_byte_blocks':[{'address':hex(pc),'function':owner(pc),'samples':n}for pc,n in blocks.most_common(16)]})
(OUT/'pc-profile.json').write_text(json.dumps(reports,indent=2)+'\n')
for report in reports:
 print('Samples:',report['samples'])
 for row in report['functions'][:12]:print('%6.2f%% %s'%(row['sample_percent'],row['function']))
