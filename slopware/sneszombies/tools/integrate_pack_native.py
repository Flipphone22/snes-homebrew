"""Wire the common pack rules into the native kernels."""
from pathlib import Path
import re
r=Path(__file__).resolve().parents[1]

# Crowd queries retain the ordinary one-body primitive for each member.
p=r/'platform/crowd.s';s=p.read_text();assert 'native_crowd_fits_one'not in s
callbacks='\n.section .text,"ax",@progbits\n'
for name,rule in [('fits','fits'),('claim','claim'),('release','release')]:
    label='.Lcrowd_'+('fit' if name=='fits' else name)
    s=s.replace(label+':\n',label+'_one:\n',1)
    wrappers=f'''\n.section .text,"ax",@progbits
.global native_crowd_{name}_one
native_crowd_{name}_one:
 .byte 0x22
 .short {label}_one-0x0b0000
 .byte 0x8b
 sep #$30
 rts
.Lpack_crowd_{name}_callback:
 jsr game_pack_{rule}_impl
 rtl
.section .render_helpers,"ax",@progbits
{label}:
 rep #$30
 lda !crowd_actor
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 lda 5,x
 .byte 0x29,240,0
 beq {label}_ordinary
 sep #$30
 .byte 0x22
 .short .Lpack_crowd_{name}_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 rtl
{label}_ordinary:
 .byte 0x4c
 .short {label}_one-0x0b0000
'''
    s+=wrappers
s=s.replace('.Lcrowd_accept:\n', '''.Lcrowd_accept:
 ldx !crowd_ptr
 lda 5,x
 .byte 0x29,240,0
 beq .Lcrowd_accept_one
 sep #$30
 .byte 0x22
 .short .Lpack_commit_callback
 .byte 0x80
 rep #$30
 rtl
.Lcrowd_accept_one:
''')
s+='\n.section .text,"ax",@progbits\n.Lpack_commit_callback:\n jsr game_pack_commit_impl\n rtl\n'
s=s.replace('.Lcrowd_blocker:\n', '''.Lcrowd_blocker:
 .byte 0xdf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 beq .Lcrowd_blocker_clear
''')
s=s.replace(' beq .Lcrowd_blocker_clear\n lda 0,x', ' beq .Lcrowd_blocker_clear\n lda 5,x\n .byte 0x29,240,0\n bne .Lcrowd_blocker_clear\n lda 0,x')
p.write_text(s)

# Terrain: a full four-member formation is an exact 3x3 occupancy selector.
# Injured formations use the common per-member rule until they can dissolve.
p=r/'platform/collision.s';s=p.read_text();s=s.replace('native_fits:\n rep #$30', '''native_fits:
 rep #$30
 lda !pack_motion_mask
 .byte 0x29,255,0
 beq .Lcc_one
 .byte 0xc9,15,0
 beq .Lcc_full_pack
 sep #$30
 jmp game_pack_terrain_impl
.Lcc_full_pack:
 lda !collision_x
 .byte 0xc9,12,0
 bcc .Lcc_pack_blocked
 .byte 0xc9,244,1
 bcs .Lcc_pack_blocked
 lda !collision_y
 .byte 0xc9,11,0
 bcc .Lcc_pack_blocked
 .byte 0xc9,117,1
 bcs .Lcc_pack_blocked
 stz !collision_open
 jmp .Lcc_yhigh
.Lcc_pack_blocked:
 jmp .Lcc_blocked
.global native_fits_one
native_fits_one:
 rep #$30
.Lcc_one:''')
s=s.replace(' .byte 0xbf,0,0x80,0x8b\n .byte 0x25,cc_mask', ''' lda !pack_motion_mask
 .byte 0x29,255,0
 .byte 0xc9,15,0
 bne .Lcc_one_selector
 .byte 0xbf
 .short pack_collision_selectors-0x0c0000
 .byte 0x8c
 bra .Lcc_selected
.Lcc_one_selector:
 .byte 0xbf,0,0x80,0x8b
.Lcc_selected:
 .byte 0x25,cc_mask''');p.write_text(s)

p=r/'platform/steer.s';s=p.read_text().replace('.Lroute_signs:\n', '.Lroute_signs:\n lda !pack_motion_mask\n .byte 0x29,255,0\n bne .Lroute_slow_signs\n').replace('.Lroute_vector:\n', '.Lroute_vector:\n lda !pack_motion_mask\n .byte 0x29,255,0\n bne .Lroute_legacy_move\n');p.write_text(s)

p=r/'platform/simulation.s';s=p.read_text().replace('.global sim_ptr,sim_id,sim_oldx,sim_oldy','.global sim_ptr,sim_id,sim_oldx,sim_oldy,sim_target')
s=s.replace('.Lsim_live:\n', '''.Lsim_live:
 lda 5,x
 .byte 0x29,240,0
 beq .Lsim_live_one
 lsr a
 lsr a
 lsr a
 lsr a
 sep #$20
 sta !pack_motion_mask
 rep #$20
 .byte 0x20
 .short .Lsim_shared-0x0e0000
 sep #$20
 stz !pack_motion_mask
 rep #$20
 rts
.Lsim_live_one:
''')
s=s.replace(' lda 5,x\n beq .Lsim_speed_ready', ' lda 5,x\n cmp #1\n bne .Lsim_speed_ready')
s=s.replace('.Lsim_contact:\n', '''.Lsim_contact:
 .byte 0xa6,sim_ptr
 lda 5,x
 .byte 0x29,240,0
 beq .Lsim_contact_one
 sep #$30
 .byte 0x22
 .short .Lsim_pack_contact_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 beq .Lsim_pack_no_contact
 .byte 0xa6,sim_ptr
 .byte 0xa4,sim_target
 .byte 0x4c
 .short .Lsim_contact_range-0x0e0000
.Lsim_pack_no_contact:
 .byte 0x4c
 .short .Lsim_move-0x0e0000
.Lsim_contact_one:
''')
s=s.replace(' lda 8,y\n .byte 0x29,255,0\n beq .Lsim_hurt', '.Lsim_contact_range:\n lda 8,y\n .byte 0x29,255,0\n beq .Lsim_hurt')
s=s.replace('.Lsim_knock_motion:\n', '''.Lsim_knock_motion:
 lda !pack_motion_mask
 .byte 0x29,255,0
 beq .Lsim_knock_one
 .byte 0x4c
 .short .Lsim_knocklegacy-0x0e0000
.Lsim_knock_one:
''')
s+='\n.section .text,"ax",@progbits\n.Lsim_pack_contact_callback:\n jsr game_pack_contact_impl\n rtl\n';p.write_text(s)

# Every count used for wave logic is the number of bodies, not entity slots.
p=r/'platform/enemies.s';s=p.read_text();needle=' tya\n sep #$30\n rts\n.global batch_left';assert needle in s
s=s.replace(needle,''' rep #$20
 tya
 sta !population_alive
 lda !pack_entities
 .byte 0x29,255,0
 beq .Lpool_weighted_done
 .byte 0xa2,0,0
.Lpool_pack_count:
 lda !g+1744,x
 .byte 0x29,255,0
 beq .Lpool_pack_next
 lda !g+1745,x
 .byte 0x29,240,0
 beq .Lpool_pack_next
 lsr a
 lsr a
 lsr a
 lsr a
 phx
 tax
 lda !pack_body_counts,x
 .byte 0x29,255,0
 dec a
 clc
 adc !population_alive
 sta !population_alive
 plx
.Lpool_pack_next:
 txa
 clc
 .byte 0x69,11,0
 tax
 .byte 0xe0,32,4
 bcc .Lpool_pack_count
.Lpool_weighted_done:
 tya
 sep #$30
 rts
.section .rodata,"a",@progbits
pack_body_counts: .byte 0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4
.section .text,"ax",@progbits
.global batch_left''');p.write_text(s)

# Native hit paths dispatch only the packed candidates into common C rules.
p=r/'platform/bullets.s';s=p.read_text()
s=s.replace('.Lbp_search_enemies:\n', '''.Lbp_search_enemies:
 lda !pack_entities
 .byte 0x29,255,0
 beq .Lbp_small_search
 .byte 0x22
 .short native_pack_bullet_bounds-0x0c0000
 .byte 0x8c
 .byte 0x4c
 .short .Lbp_row-0x0b0000
.Lbp_small_search:
''')
s=s.replace('.Lbp_hpvalid:\n', '''.Lbp_hpvalid:
 lda 5,x
 .byte 0x29,240,0
 beq .Lbp_one_body
 .byte 0x22
 .short native_pack_bullet_hit-0x0c0000
 .byte 0x8c
 bne .Lbp_pack_hit
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_pack_hit:
 .byte 0xa5,bp_live
 .byte 0xc9,9,0
 bne .Lbp_pack_ordinary
 sep #$30
 .byte 0x22
 .short .Lbp_pack_rail_callback
 .byte 0x80
 rep #$30
 .byte 0x29,255,0
 bne .Lbp_pack_rail_new
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_pack_rail_new:
 .byte 0x20
 .short .Lbp_hit-0x0b0000
 .byte 0x4c
 .short .Lbp_nextenemy-0x0b0000
.Lbp_pack_ordinary:
 .byte 0x4c
 .short .Lbp_ordinary_hit-0x0b0000
.Lbp_one_body:
''')
needle=' .byte 0x22\n .short native_damage_far-0x0b0000\n .byte 0x8b\n rep #$30\n rts\n.Lbp_weapon_kick:';assert needle in s
s=s.replace(needle,''' rep #$20
 .byte 0xa5,bp_enemy
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 lda 5,x
 .byte 0x29,240,0
 beq .Lbp_hit_one
 sep #$30
 .byte 0x22
 .short .Lbp_pack_damage_callback
 .byte 0x80
 rep #$30
 rts
.Lbp_hit_one:
 .byte 0x22
 .short native_damage_far-0x0b0000
 .byte 0x8b
 rep #$30
 rts
.Lbp_weapon_kick:''')
s+='''
.section .text,"ax",@progbits
.Lbp_pack_damage_callback:
 jsr game_pack_damage_impl
 rtl
.Lbp_pack_rail_callback:
 jsr game_pack_rail_test_impl
 rtl
''';p.write_text(s)

p=r/'platform/blast.s';s=p.read_text();s=s.replace('.Lblast_actor:\n', '''.Lblast_actor:
 lda !g+1745,x
 .byte 0x29,240,0
 beq .Lblast_one_body
 lda !blast_radius
 clc
 .byte 0x69,8,0
 sta !pack_blast_range
 bra .Lblast_body_test
.Lblast_one_body:
 lda !blast_radius
 sta !pack_blast_range
.Lblast_body_test:
''').replace(' cmp !blast_radius',' cmp !pack_blast_range')
s=s.replace('.Lblast_hit:\n', '''.Lblast_hit:
 lda !g+1745,x
 .byte 0x29,240,0
 beq .Lblast_hit_one
 tya
 sta !blast_index
 sep #$30
 .byte 0x22
 .short .Lblast_pack_callback
 .byte 0x80
 rep #$30
 rtl
.Lblast_hit_one:
''')
s+='\n.section .bss,"aw",@nobits\npack_blast_range: .zero 2\n.section .text,"ax",@progbits\n.Lblast_pack_callback:\n jsr game_pack_blast_impl\n rtl\n';p.write_text(s)

p=r/'platform/shots.s';s=p.read_text();needle=' sta !g+3297,x\n.Lshot_return:';assert needle in s
s=s.replace(needle,''' sta !g+3297,x
 phx
 phy
 sep #$30
 .byte 0x22
 .short .Lshot_pack_rail_callback
 .byte 0x80
 rep #$30
 ply
 plx
.Lshot_return:''')
s+='\n.section .text,"ax",@progbits\n.Lshot_pack_rail_callback:\n jsr game_pack_rail_clear_impl\n rtl\n';p.write_text(s)

# HUD displays total living zombies, including pack members.
p=r/'platform/score.s';s=p.read_text().replace(' lda !render_alive\n .byte 0x29,255,0\n clc\n adc !g+25', ' lda !population_alive\n clc\n adc !g+25');p.write_text(s)
p=r/'src/render.c';s=p.read_text().replace('#include "game.h"','#include "game.h"\n#include "packs.h"',1).replace('(uint16_t)render_alive+g.remaining','population_alive+g.remaining');p.write_text(s)

p=r/'platform/link.ld';s=p.read_text().replace(' .move13 :',' .pack_native : { KEEP(*(.pack_native)) } > enemy_batch\n .move13 :');p.write_text(s)
print('Integrated native terrain/crowd dispatch, packed hits, rail masks, blast broad phase and population')
