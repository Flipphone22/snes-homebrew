"""Private emulator fixtures may provide storage; production headers never do."""
import struct

def supplied_storage(rom):
 data=bytearray(rom);data[0x7fd6]=2;data[0x7fd8]=1
 data[0x7fdc:0x7fe0]=bytes(4);checksum=(sum(data)+510)&65535
 struct.pack_into('<HH',data,0x7fdc,checksum^65535,checksum)
 assert all(a==b or i in [0x7fd6,0x7fd8,0x7fdc,0x7fdd,0x7fde,0x7fdf]for i,(a,b)in enumerate(zip(rom,data)))
 return bytes(data)
