"""One-time relocation of native routines to make near-code/RAM room for packs.

All inputs are backed up in build/before-real-packs before this migration.
Only this project's sources are changed; no compiler or SDK files are touched.
"""
from pathlib import Path
import re
r=Path(__file__).resolve().parents[1]

def calls(text,bank,externals,prefix):
    callbacks=[]
    for name in externals:
        cb=f'.L{prefix}_{name}'
        text=text.replace(' jsr '+name+'\n',f' .byte 0x22\n .short {cb}\n .byte 0x80\n')
        callbacks.append(f'{cb}:\n jsr {name}\n rtl\n')
    text=re.sub(r' (jsr|jmp) (\.L\w+)\n',lambda m:f' .byte {"0x20" if m[1]=="jsr" else "0x4c"}\n .short {m[2]}-0x{bank:02x}0000\n',text)
    return text,'\n.section .text,"ax",@progbits\n'+''.join(callbacks)

p=r/'platform/simulation.s';s=p.read_text();assert '.sim_native'not in s
s=s.replace('.section .text,"ax",@progbits','.section .sim_native,"ax",@progbits',1)
s=s.replace('.global native_enemy_simulate','.section .text,"ax",@progbits\n.global native_enemy_simulate')
s=s.replace('.short .Lsim_far\n .byte 0x80','.short .Lsim_far-0x0e0000\n .byte 0x8e')
s=s.replace('.Lsim_far:\n','.section .sim_native,"ax",@progbits\n.Lsim_far:\n')
s=s.replace('.section .text,"ax",@progbits\n.Lsim_run:', '.section .sim_native,"ax",@progbits\n.Lsim_run:')
s=re.sub(r'(\.Lsim_phase[0-3])-1',r'\1-1-0x0e0000',s)
s,cb=calls(s,14,['native_route_begin','native_steer','native_fits','game_enemy_event','native_grid_move'],'sim_callback');p.write_text(s+cb)

p=r/'platform/clusters.s';s=p.read_text();names=re.findall(r'^\.global (native_cluster_\w+)$',s,re.M)
for name in names:s=s.replace('.global '+name+'\n','');s=re.sub(r'\b'+name+r'\b','.Lfar_'+name,s)
s=s.replace('.section .text,"ax",@progbits','.section .render_helpers,"ax",@progbits')
s,cb=calls(s,11,['native_enemy_grid','cluster_clear','cluster_blit','sprite_budget'],'cluster_callback')
wrappers='\n.section .text,"ax",@progbits\n';bridges='\n.section .render_helpers,"ax",@progbits\n'
for name in names:
    wrappers+=f'.global {name}\n{name}:\n .byte 0x22\n .short .Lbridge_{name}-0x0b0000\n .byte 0x8b\n rts\n'
    bridges+=f'.Lbridge_{name}:\n .byte 0x20\n .short .Lfar_{name}-0x0b0000\n rtl\n'
p.write_text(s+cb+wrappers+bridges)

p=r/'platform/objects.s';s=p.read_text();a=s.index('.section .text,"ax",@progbits');b=s.index('; Same particle lifetime',a);body=s[a:b]
body=body.replace('.section .text,"ax",@progbits','.section .render_helpers,"ax",@progbits').replace('.global native_misc\n','').replace('native_misc:','.Lfar_native_misc:')
body,cb=calls(body,11,[],'misc_callback')
wrapper='''.section .text,"ax",@progbits
.global native_misc
native_misc:
 .byte 0x22
 .short .Lbridge_native_misc-0x0b0000
 .byte 0x8b
 rts
.section .render_helpers,"ax",@progbits
.Lbridge_native_misc:
 .byte 0x20
 .short .Lfar_native_misc-0x0b0000
 rtl
'''
p.write_text(s[:a]+wrapper+body+cb+s[b:])

p=r/'platform/hud.s';s=p.read_text().replace('hud_shadow: .zero 88','.equ hud_shadow,0x7f6f00')
ops={'lda':'0xaf','sta':'0x8f','cmp':'0xcf'}
s=re.sub(r'^ (lda|sta|cmp) !(hud_shadow\+\d+)\s*$',lambda m:' .byte '+ops[m[1]]+'\n .short '+m[2]+'-0x7f0000\n .byte 0x7f',s,flags=re.M);p.write_text(s)
p=r/'platform/link.ld';s=p.read_text().replace(' .move15 :',' .sim_native : { KEEP(*(.sim_native)) } > move14\n .move15 :');p.write_text(s)
print('Relocated simulation, compositor and object drawing; HUD shadow uses far WRAM')
