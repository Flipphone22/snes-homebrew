"""Generate the exact four-body occupancy selectors; no extra sprite bank."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
lines=['.section .pack_native,"a",@progbits','.global pack_collision_selectors','pack_collision_selectors:']
for y in range(16):
    row=[]
    for x in range(16):
        mask=0
        for dy in [-8,8]:
            for dx in [-8,8]:
                for cy in [-3,3]:
                    for cx in [-4,4]:
                        xx=(x+dx+cx)//16;yy=(y+dy+cy)//16
                        assert -1<=xx<=1 and -1<=yy<=1
                        mask|=1<<((yy+1)*3+xx+1)
        row.append(mask)
    lines.append(' .short '+','.join(map(str,row)))
(r/'build/pack-selectors.s').write_text('\n'.join(lines)+'\n')
print('Generated 256 exact four-body terrain selectors')
