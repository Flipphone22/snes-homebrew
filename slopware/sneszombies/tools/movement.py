"""Compile exact X-then-Y enemy movement selectors for cached 3x3 masks."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
DIRECTIONS=[(-1,-1),(1,-1),(-1,1),(1,1)]
def footprint(x,y):
 mask=0
 for py in (y-3,y+3):
  for px in (x-4,x+4):
   col=px//16+1;row=py//16+1;assert 0<=col<3 and 0<=row<3;mask|=1<<(row*3+col)
 return mask
def generate():
 lines=['; Generated exact two-axis selectors; each group stays inside a LoROM bank.\n.section .render_helpers,"ax",@progbits\n.global vector_groups\nvector_groups:\n']
 for group in range(40):
  bank=13 if group<21 else 14
  lines.append(f' .short .Lvector_group_{group}-0x{bank:02x}0000\n .byte {bank+128}\n')
 for group in range(40):
  speed=1+group//4;dx,dy=DIRECTIONS[group%4];bank=13 if group<21 else 14
  lines.append(f'.section .move{bank},"ax",@progbits\n.Lvector_group_{group}:\n')
  for sx,sy in [(dx*speed,0),(dx*speed,dy*speed),(0,dy*speed)]:
   values=[footprint(x+sx,y+sy)for y in range(16)for x in range(16)]
   for start in range(0,256,16):lines.append(' .short '+','.join(map(str,values[start:start+16]))+'\n')
 lines.append('.section .render_helpers,"ax",@progbits\n.global axis_groups\naxis_groups:\n')
 for group in range(48):lines.append(f' .short .Laxis_group_{group}-0x0f0000\n .byte 143\n')
 for group in range(48):
  delta=group%24-12
  if delta>=0:delta+=1
  sx,sy=(delta,0)if group<24 else(0,delta)
  lines.append(f'.section .move15,"ax",@progbits\n.Laxis_group_{group}:\n')
  values=[footprint(x+sx,y+sy)for y in range(16)for x in range(16)]
  for start in range(0,256,16):lines.append(' .short '+','.join(map(str,values[start:start+16]))+'\n')
 (ROOT/'build/vectors-move.s').write_text(''.join(lines))
 print('Compiled 30720 exact enemy movement selectors')
if __name__=='__main__':generate()
