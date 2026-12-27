from pathlib import Path
import struct,sys
p=Path(sys.argv[1]);r=p.read_bytes()
assert len(r)==262144,'256 KiB ROM expected'
assert r[0x7fc0:0x7fd5].rstrip() in (b'SNES DIGGY GAME',b'SNES DIGGY GAME 50X'),'Title'
assert r[0x7fd5:0x7fd9]==bytes((0x20,0,8,0)),'LoROM size/type'
com,check=struct.unpack_from('<HH',r,0x7fdc)
assert com^check==65535 and sum(r)&65535==check,'Checksum'
for off in (0x7fea,0x7ffa,0x7ffc):
    v=struct.unpack_from('<H',r,off)[0]
    assert 0x8000<=v<0xffc0,'Vector outside code bank'
print('PASS ROM: header, size, native/emulation NMI, reset, checksum %04X'%check)
