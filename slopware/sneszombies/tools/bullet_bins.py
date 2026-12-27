"""Compile clamped projectile query bounds for every world coordinate."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def generate():
 lines=['; Exact clamped bounds for the original 13x15 projectile hit box.\n.section .render_helpers,"ax",@progbits\n']
 for name,values in [('x_min',[max(0,x-6)//32 for x in range(512)]),('x_max',[min(15,(x+6)//32)for x in range(512)]),('y_min',[max(0,y-7)//32 for y in range(384)]),('y_max',[min(11,(y+7)//32)for y in range(384)])]:
  lines.append('.global bullet_'+name+'\nbullet_'+name+':\n')
  for row in range(0,len(values),32):lines.append(' .byte '+','.join(map(str,values[row:row+32]))+'\n')
 (ROOT/'build/bullet-bins.s').write_text(''.join(lines))
 print('Compiled projectile bounds for all 896 world coordinates')
if __name__=='__main__':generate()
