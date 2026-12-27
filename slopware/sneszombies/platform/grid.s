; Linked spatial buckets for bullet collision. Each living enemy remains an
; independent node; this replaces only index construction.
.section .zp.bss,"aw",@nobits
grid_bin: .zero 2
.section .bss,"aw",@nobits
grid_cached_count: .zero 2
grid_cached_tick: .zero 2
.global grid_moved_count
grid_moved_count: .zero 2
grid_actor: .zero 2
grid_old_bin: .zero 2
grid_new_bin: .zero 2
grid_node: .zero 2
grid_prev: .zero 2
grid_queue_at: .zero 2
grid_successor: .zero 2
.global grid_predecessors
.equ grid_predecessors,0x7fb0c0
.section .text,"ax",@progbits
.global native_enemy_grid
native_enemy_grid:
 .byte 0x22
 .short .Lgrid_far
 .byte 0x80
 rts
.Lgrid_far:
 jsr .Lgrid_run
 rtl
.Lgrid_run:
 rep #$30
 lda !grid_stale
 .byte 0x29,255,0
 bne .Lgrid_rebuild
 ; Rewinds also invalidate scripted state replacement and clock wrap.
 lda !g+4
 cmp !grid_cached_tick
 bcc .Lgrid_rebuild
 lda !render_alive
 .byte 0x29,255,0
 cmp !grid_cached_count
 beq .Lgrid_population_ready
 lda !grid_moved_count
 beq .Lgrid_rebuild
.Lgrid_population_ready:
 lda !g+4
 sta !grid_cached_tick
 jsr .Lgrid_drain
 rep #$30
 lda !render_alive
 .byte 0x29,255,0
 sta !grid_cached_count
 sep #$30
 rts
.Lgrid_rebuild:
 lda !g+4
 sta !grid_cached_tick
 lda !render_alive
 .byte 0x29,255,0
 sta !grid_cached_count
 stz !grid_moved_count
 .byte 0xa2,94,0
 .byte 0xa9,0,0
.Lgrid_pending_clear:
 .byte 0x9f,0,0xb0,0x7f
 dex
 dex
 bpl .Lgrid_pending_clear
 .byte 0xa2,94,0
 .byte 0xa9,255,255
.Lgrid_prev_clear:
 .byte 0x9f,0xc0,0xb0,0x7f
 dex
 dex
 bpl .Lgrid_prev_clear
 sep #$20
 stz !grid_stale
 rep #$20
 .byte 0xa2,190,0
 .byte 0xa9,255,255
.Lgridclear:
 sta !enemy_head,x
 dex
 dex
 bpl .Lgridclear
 .byte 0xa2,0,0
 .byte 0xa0,0,0
.Lgridactor:
 .byte 0xa9,255,0
 .byte 0x9f,0,0xbc,0x7f
 lda !g+1744,x
 .byte 0x29,255,0
 beq .Lgridnext
 lda !g+1742,x
 .byte 0x29,224,1
 lsr a
 .byte 0x85,grid_bin
 lda !g+1740,x
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,grid_bin
 .byte 0xc9,192,0
 bcs .Lgridnext
 sep #$20
 .byte 0x9f,0,0xbc,0x7f
 rep #$20
 phx
 tax
 sep #$20
 lda !enemy_head,x
 sta !enemy_next,y
 cmp #255
 beq .Lgrid_first_in_bin
 phx
 tax
 tya
 .byte 0x9f,0xc0,0xb0,0x7f
 plx
.Lgrid_first_in_bin:
 tya
 sta !enemy_head,x
 rep #$20
 plx
.Lgridnext:
 txa
 clc
 .byte 0x69,11,0
 tax
 iny
 .byte 0xc0,96,0
 bcc .Lgridactor
 sep #$30
 rts

; Enqueue each changed actor once. X/Y survive the simulation callback.
.global native_grid_move
native_grid_move:
 phx
 phy
 tax
 lda !grid_stale
 .byte 0x29,255,0
 bne .Lgrid_move_done
 .byte 0xbf,0,0xb0,0x7f
 .byte 0x29,255,0
 bne .Lgrid_move_done
 sep #$20
 lda #1
 .byte 0x9f,0,0xb0,0x7f
 txa
 pha
 rep #$20
 ldx !grid_moved_count
 sep #$20
 pla
 .byte 0x9f,0x60,0xb0,0x7f
 rep #$20
 inc !grid_moved_count
.Lgrid_move_done:
 ply
 plx
 rts

; Remove/reinsert changed actors in descending ID order, matching a full
; ascending-ID rebuild exactly. The renderer keeps the same coarse bins.
.Lgrid_drain:
 .byte 0x22
 .short .Lgrid_drain_far-0x0b0000
 .byte 0x8b
 rts
.Lgrid_force_rebuild:
 jsr .Lgrid_rebuild
 rtl
.section .render_helpers,"ax",@progbits
.Lgrid_drain_far:
 stz !grid_queue_at
.Lgrid_queue:
 lda !grid_queue_at
 cmp !grid_moved_count
 bcc .Lgrid_queued
 stz !grid_moved_count
 rtl
.Lgrid_queued:
 tax
 .byte 0xbf,0x60,0xb0,0x7f
 .byte 0x29,255,0
 sta !grid_actor
 tax
 sep #$20
 lda #0
 .byte 0x9f,0,0xb0,0x7f
 rep #$20
 lda !grid_actor
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 stx !grid_node
 .byte 0xbf
 .short grid_cache_bias
 .byte 0x7f
 .byte 0x29,255,0
 sta !grid_old_bin
 lda 4,x
 .byte 0x29,255,0
 bne .Lgrid_actor_alive
 .byte 0xa9,255,0
 bra .Lgrid_actor_bin
.Lgrid_actor_alive:
 lda 2,x
 .byte 0x29,224,1
 lsr a
 .byte 0x85,grid_bin
 lda 0,x
 lsr a
 lsr a
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,grid_bin
.byte 0xc9,192,0
 bcc .Lgrid_actor_bin
 .byte 0x4c
 .short .Lgrid_rebuild_needed-0x0b0000
.Lgrid_actor_bin:
 sta !grid_new_bin
 cmp !grid_old_bin
 bne .Lgrid_changed_bin
 .byte 0x4c
 .short .Lgrid_queue_next-0x0b0000
.Lgrid_changed_bin:
 lda !grid_old_bin
 .byte 0xc9,255,0
 bne .Lgrid_have_old_bin
 .byte 0x4c
 .short .Lgrid_insert-0x0b0000
.Lgrid_have_old_bin:
 .byte 0xc9,192,0
 bcc .Lgrid_old_valid
 .byte 0x4c
 .short .Lgrid_rebuild_needed-0x0b0000
.Lgrid_old_valid:
 ldy !grid_actor
 lda !enemy_next,y
 .byte 0x29,255,0
 sta !grid_successor
 ldx !grid_actor
 .byte 0xbf,0xc0,0xb0,0x7f
 .byte 0x29,255,0
 sta !grid_prev
 .byte 0xc9,255,0
 bne .Lgrid_unlink_middle
 ldx !grid_old_bin
 sep #$20
 lda !grid_successor
 sta !enemy_head,x
 rep #$20
 bra .Lgrid_unlink_successor
.Lgrid_unlink_middle:
 ldx !grid_prev
 sep #$20
 lda !grid_successor
 sta !enemy_next,x
 rep #$20
.Lgrid_unlink_successor:
 ldx !grid_successor
 .byte 0xe0,255,0
 beq .Lgrid_insert
 lda !grid_prev
 sep #$20
 .byte 0x9f,0xc0,0xb0,0x7f
 rep #$20
.Lgrid_insert:
 lda !grid_new_bin
 .byte 0xc9,255,0
 beq .Lgrid_store_bin
 tax
 lda !enemy_head,x
 .byte 0x29,255,0
 .byte 0xc9,255,0
 beq .Lgrid_insert_head
 cmp !grid_actor
 bcs .Lgrid_insert_search
.Lgrid_insert_head:
 sta !grid_successor
 ldy !grid_actor
 sep #$20
 sta !enemy_next,y
 tya
 sta !enemy_head,x
 rep #$20
 .byte 0xa9,255,0
 sta !grid_prev
 bra .Lgrid_insert_reverse
.Lgrid_insert_search:
 tax
.Lgrid_insert_loop:
 lda !enemy_next,x
 .byte 0x29,255,0
 .byte 0xc9,255,0
 beq .Lgrid_link
 cmp !grid_actor
 bcc .Lgrid_link
 tax
 bra .Lgrid_insert_loop
.Lgrid_link:
 sta !grid_successor
 stx !grid_prev
 ldy !grid_actor
 sep #$20
 sta !enemy_next,y
 tya
 sta !enemy_next,x
 rep #$20
.Lgrid_insert_reverse:
 ldx !grid_actor
 lda !grid_prev
 sep #$20
 .byte 0x9f,0xc0,0xb0,0x7f
 rep #$20
 ldx !grid_successor
 .byte 0xe0,255,0
 beq .Lgrid_store_bin
 lda !grid_actor
 sep #$20
 .byte 0x9f,0xc0,0xb0,0x7f
 rep #$20
.Lgrid_store_bin:
 ldx !grid_node
 lda !grid_new_bin
 sep #$20
 .byte 0x9f
 .short grid_cache_bias
 .byte 0x7f
 rep #$20
 lda !grid_new_bin
 .byte 0xc9,255,0
 bne .Lgrid_queue_next
 ldx !grid_actor
 sep #$20
 lda #255
 .byte 0x9f,0xc0,0xb0,0x7f
 rep #$20
.Lgrid_queue_next:
 inc !grid_queue_at
 .byte 0x4c
 .short .Lgrid_queue-0x0b0000
.Lgrid_rebuild_needed:
 ; A queued removal must be discarded before the complete reconstruction.
 .byte 0x22
 .short .Lgrid_force_rebuild
 .byte 0x80
 rtl

.section .text,"ax",@progbits
.global native_grid_enqueue
native_grid_enqueue:
 rep #$30
 lda !grid_actor_event
 jsr native_grid_move
 sep #$30
 rts
