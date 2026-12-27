"""Minimal ELF32 sections/symbol reader used by the local ROM packer."""
import struct
from pathlib import Path

def absolute_objects(path):
 """Absolute data symbols, including compiler-promoted direct-page objects."""
 data=Path(path).read_bytes();shoff=struct.unpack_from('<I',data,32)[0]
 stride,count=struct.unpack_from('<HH',data,46)
 sections=[struct.unpack_from('<IIIIIIIIII',data,shoff+i*stride)for i in range(count)]
 result=[]
 for section in sections:
  if section[1]!=2:continue
  strings=sections[section[6]];names=data[strings[4]:strings[4]+strings[5]]
  for at in range(section[4],section[4]+section[5],section[9]):
   name,value,size,info,other,index=struct.unpack_from('<IIIBBH',data,at)
   if index==0xfff1 and info&15==1 and size:
    result.append((names[name:names.index(0,name)].decode(),value,size))
 return result

def read(path):
 data=Path(path).read_bytes();assert data[:7]==b'\x7fELF\x01\x01\x01';entry,phoff,shoff=struct.unpack_from('<III',data,24);phsize,phnum,shsize,shnum,shstr=struct.unpack_from('<HHHHH',data,42)
 raw=[struct.unpack_from('<IIIIIIIIII',data,shoff+i*shsize)for i in range(shnum)];strings=data[raw[shstr][4]:raw[shstr][4]+raw[shstr][5]]
 def string(tab,i):return tab[i:tab.index(0,i)].decode()
 sections={};symbols={}
 for s in raw:
  name=string(strings,s[0])if s[0]else'';sections[name]={'type':s[1],'flags':s[2],'address':s[3],'data':data[s[4]:s[4]+s[5]]if s[1]!=8 else b'','size':s[5]}
  if s[1]==2:
   st=raw[s[6]];tab=data[st[4]:st[4]+st[5]]
   for at in range(s[4],s[4]+s[5],s[9]):
    n,v,z,info,other,index=struct.unpack_from('<IIIBBH',data,at)
    if n and index:symbols[string(tab,n)]=v
 return sections,symbols,entry
