; Validate cached groups and build eligible spatial buckets without C's
; per-actor pointer arithmetic. Independent actor state remains untouched.
.section .zp.bss,"aw",@nobits
.global cp_enemy,cp_phase,cp_slot,cp_x,cp_y,cp_ptr,cp_minx,cp_miny,cp_dirty,cp_count,cp_candidate
cp_slot: .zero 2
cp_ptr: .zero 2
cp_j: .zero 2
cp_count: .zero 2
cp_enemy: .zero 2
cp_cache: .zero 2
cp_dirty: .zero 2
cp_phase: .zero 2
cp_minx: .zero 2
cp_miny: .zero 2
cp_maxx: .zero 2
cp_maxy: .zero 2
cp_x: .zero 2
cp_y: .zero 2
cp_bin: .zero 2
cp_head: .zero 2
cp_candidate: .zero 2
cp_newx: .zero 2
cp_newy: .zero 2
cp_translate: .zero 2
cp_free: .zero 2
hr_left: .zero 2
hr_budget: .zero 2
.global cluster_heads,cluster_counts
.equ cluster_heads,0x7fa000
.equ cluster_counts,0x7fa100
.section .bss,"aw",@nobits
cluster_search_left: .zero 2
cluster_search_heads: .zero 2
cluster_search_rows: .zero 2
cluster_refresh_deferred: .zero 2
.section .render_helpers,"ax",@progbits
.Lcp_index:
 .byte 0x85,cp_enemy
 asl a
 tax
 .byte 0xbf
 .short enemy_addresses-0x0b0000
 .byte 0x8b
 tax
 rts
.Lcp_eligible:
 lda 4,x
 .byte 0x29,255,0
 beq .Lcp_no
 lda 5,x
 .byte 0x29,255,0
 bne .Lcp_no
 lda 10,x
 .byte 0x29,255,0
 bne .Lcp_no
 lda 0,x
 sec
 sbc !g+32
 clc
 .byte 0x69,8,0
 .byte 0xc9,16,1
 bcs .Lcp_no
 lda 2,x
 sec
 sbc !g+34
 clc
 .byte 0x69,8,0
 .byte 0xc9,192,0
 bcs .Lcp_no
 .byte 0xa9,1,0
 rts
.Lcp_no:
 .byte 0xa9,0,0
 rts
.Lfar_native_cluster_prepare:
 rep #$30
 .byte 0x64,cp_free
 .byte 0xa2,94,0
 .byte 0xa9,0,0
.Lcp_clearused:
 sta !used,x
 dex
 dex
 bpl .Lcp_clearused
 .byte 0x64,cp_slot
 .byte 0x64,cp_ptr
 lda !g+4
 lsr a
 lsr a
 lsr a
 .byte 0x29,1,0
 .byte 0x85,cp_phase
.Lcp_group:
 .byte 0xa6,cp_ptr
 lda !clusters+12,x
 .byte 0x29,255,0
 .byte 0x85,cp_count
 .byte 0xc9,2,0
 bcs .Lcp_hasgroup
 .byte 0x4c
 .short .Lcp_nextgroup-0x0b0000
.Lcp_hasgroup:
 ; Evict a cached texture that could not be refreshed last update.
 ; Its actors already use the individual draw path; do not repeatedly
 ; validate stale geometry while waiting for optional composition time.
 .byte 0xa4,cp_slot
 lda !cluster_dirty,y
 .byte 0x29,255,0
 beq .Lcp_keepgroup
 lda !clusters+13,x
 .byte 0x29,255,0
 beq .Lcp_keepgroup
 lda !cluster_phase_valid,y
 .byte 0x29,255,0
 bne .Lcp_keepgroup
 .byte 0xa9,0,0
 sta !clusters+12,x
 .byte 0x4c
 .short .Lcp_nextgroup-0x0b0000
.Lcp_keepgroup:
 ; Unchanged actors can reuse the validated geometry. The conservative
 ; viewport/target checks fall back to the exact path near any boundary.
 .byte 0x64,cp_dirty
 .byte 0x64,cp_translate
 lda !clusters+13,x
 .byte 0x29,255,0
 bne .Lcp_fastvalid
 .byte 0x4c
 .short .Lcp_slowgroup-0x0b0000
.Lcp_fastvalid:
 lda !clusters,x
 sec
 sbc !g+32
 clc
 .byte 0x69,16,0
 .byte 0xc9,0,1
 bcc .Lcp_fastx
 .byte 0x4c
 .short .Lcp_slowgroup-0x0b0000
.Lcp_fastx:
 lda !clusters+2,x
 sec
 sbc !g+34
 clc
 .byte 0x69,16,0
 .byte 0xc9,176,0
 bcc .Lcp_fastviewport
 .byte 0x4c
 .short .Lcp_slowgroup-0x0b0000
.Lcp_fastviewport:
 lda !clusters,x
 clc
 .byte 0x69,8,0
 .byte 0x85,cp_candidate
 .byte 0xa5,cp_slot
 asl a
 tax
 lda !g+1668
 cmp !cluster_cache_target,x
 beq .Lcp_fasttarget
 .byte 0xc5,cp_candidate
 bcs .Lcp_fastright
 lda !cluster_cache_target,x
 .byte 0xc5,cp_candidate
 bcc .Lcp_fasttarget
 .byte 0x4c
 .short .Lcp_slowgroup-0x0b0000
.Lcp_fastright:
 .byte 0xa5,cp_candidate
 clc
 .byte 0x69,17,0
 .byte 0x85,cp_candidate
 lda !g+1668
 .byte 0xc5,cp_candidate
 bcs .Lcp_fastnewright
 .byte 0x4c
 .short .Lcp_slowgroup-0x0b0000
.Lcp_fastnewright:
 lda !cluster_cache_target,x
 .byte 0xc5,cp_candidate
 bcs .Lcp_fasttarget
 .byte 0x4c
 .short .Lcp_slowgroup-0x0b0000
.Lcp_fasttarget:
 .byte 0x64,cp_j
.Lcp_fastmember:
 .byte 0xa5,cp_ptr
 clc
 .byte 0x65,cp_j
 tay
 lda !clusters+4,y
 .byte 0x29,255,0
 tax
 lda !enemy_visual_dirty,x
 .byte 0x29,255,0
 beq .Lcp_fastclean
 .byte 0x4c
 .short .Lcp_slowgroup-0x0b0000
.Lcp_fastclean:
 .byte 0xe6,cp_j
 .byte 0xa5,cp_j
 .byte 0xc5,cp_count
 bcc .Lcp_fastmember
 .byte 0xa5,cp_slot
 asl a
 tax
 lda !g+1668
 sta !cluster_cache_target,x
 .byte 0x4c
 .short .Lcp_phases-0x0b0000
.Lcp_slowgroup:
 .byte 0xa6,cp_ptr
 .byte 0x64,cp_dirty
 lda !clusters+13,x
 .byte 0x29,255,0
 bne .Lcp_valid
 .byte 0xe6,cp_dirty
.Lcp_valid:
 .byte 0x64,cp_head
 .byte 0x64,cp_translate
 .byte 0xa5,cp_slot
 asl a
 asl a
 asl a
 asl a
 .byte 0x85,cp_cache
 .byte 0xa9,255,255
 .byte 0x85,cp_minx
 .byte 0x85,cp_miny
 .byte 0x64,cp_maxx
 .byte 0x64,cp_maxy
 .byte 0x64,cp_j
.Lcp_member:
 .byte 0xa5,cp_ptr
 clc
 .byte 0x65,cp_j
 tay
 lda !clusters+4,y
 .byte 0x29,255,0
 .byte 0x20
 .short .Lcp_index-0x0b0000
 .byte 0x20
 .short .Lcp_eligible-0x0b0000
 bne .Lcp_memberok
 .byte 0x4c
 .short .Lcp_invalidate-0x0b0000
.Lcp_memberok:
 lda 0,x
 .byte 0x85,cp_x
 .byte 0xc5,cp_minx
 bcs .Lcp_notminx
 .byte 0x85,cp_minx
.Lcp_notminx:
 .byte 0xc5,cp_maxx
 bcc .Lcp_notmaxx
 .byte 0x85,cp_maxx
.Lcp_notmaxx:
 lda 2,x
 .byte 0x85,cp_y
 .byte 0xc5,cp_miny
 bcs .Lcp_notminy
 .byte 0x85,cp_miny
.Lcp_notminy:
 .byte 0xc5,cp_maxy
 bcc .Lcp_notmaxy
 .byte 0x85,cp_maxy
.Lcp_notmaxy:
 .byte 0xa6,cp_cache
 .byte 0xa5,cp_x
 sec
 sbc !cluster_cache_x,x
 .byte 0x85,cp_candidate
 .byte 0xa5,cp_j
 bne .Lcp_comparex
 .byte 0xa5,cp_candidate
 .byte 0x85,cp_newx
 bra .Lcp_offsety
.Lcp_comparex:
 .byte 0xa5,cp_candidate
 .byte 0xc5,cp_newx
 beq .Lcp_offsety
 .byte 0xe6,cp_head
 .byte 0xe6,cp_dirty
.Lcp_offsety:
 .byte 0xa5,cp_y
 sec
 sbc !cluster_cache_y,x
 .byte 0x85,cp_candidate
 .byte 0xa5,cp_j
 bne .Lcp_comparey
 .byte 0xa5,cp_candidate
 .byte 0x85,cp_newy
 bra .Lcp_facing
.Lcp_comparey:
 .byte 0xa5,cp_candidate
 .byte 0xc5,cp_newy
 beq .Lcp_facing
 .byte 0xe6,cp_head
 .byte 0xe6,cp_dirty
.Lcp_facing:
 lda !cluster_cache_x,x
 .byte 0x85,cp_candidate
 .byte 0xa5,cp_slot
 asl a
 tax
 .byte 0xa5,cp_candidate
 cmp !cluster_cache_target,x
 .byte 0xa9,0,0
 rol a
 .byte 0x85,cp_candidate
 .byte 0xa5,cp_x
 cmp !g+1668
 .byte 0xa9,0,0
 rol a
 .byte 0xc5,cp_candidate
 beq .Lcp_still
 .byte 0xe6,cp_head
 .byte 0xe6,cp_dirty
.Lcp_still:
 .byte 0xe6,cp_cache
 .byte 0xe6,cp_cache
 .byte 0xe6,cp_j
 .byte 0xa5,cp_j
 .byte 0xc5,cp_count
 bcs .Lcp_bounds
 .byte 0x4c
 .short .Lcp_member-0x0b0000
.Lcp_bounds:
 .byte 0xa5,cp_maxx
 sec
 .byte 0xe5,cp_minx
 .byte 0xc9,17,0
 bcc .Lcp_boundsx
 .byte 0x4c
 .short .Lcp_invalidate-0x0b0000
.Lcp_boundsx:
 .byte 0xa5,cp_maxy
 sec
 .byte 0xe5,cp_miny
 .byte 0xc9,17,0
 bcc .Lcp_boundsy
 .byte 0x4c
 .short .Lcp_invalidate-0x0b0000
.Lcp_boundsy:
 .byte 0xa5,cp_head
 bne .Lcp_phases
 .byte 0xa6,cp_ptr
 lda !clusters+13,x
 .byte 0x29,255,0
 beq .Lcp_phases
 .byte 0xe6,cp_translate
 lda !clusters,x
 clc
 .byte 0x65,cp_newx
 sta !clusters,x
 lda !clusters+2,x
 clc
 .byte 0x65,cp_newy
 sta !clusters+2,x
 .byte 0xa5,cp_slot
 asl a
 tax
 lda !g+1668
 sta !cluster_cache_target,x
.Lcp_phases:
 .byte 0xa6,cp_slot
 .byte 0xa5,cp_dirty
 beq .Lcp_tryphase
 sep #$20
 stz !cluster_phase_valid,x
 rep #$20
 bra .Lcp_phasedone
.Lcp_tryphase:
 .byte 0xa4,cp_phase
 lda !cluster_phase_bits,y
 and !cluster_phase_valid,x
 .byte 0x29,255,0
 beq .Lcp_missingphase
 .byte 0xa5,cp_phase
 sep #$20
 sta !cluster_cache_phase,x
 rep #$20
 bra .Lcp_phasedone
.Lcp_missingphase:
 .byte 0xe6,cp_dirty
.Lcp_phasedone:
 .byte 0xa5,cp_dirty
 sep #$20
 sta !cluster_dirty,x
 rep #$20
 .byte 0xa5,cp_slot
 asl a
 asl a
 asl a
 asl a
 .byte 0x85,cp_cache
 .byte 0x64,cp_j
.Lcp_mark:
 .byte 0xa5,cp_ptr
 clc
 .byte 0x65,cp_j
 tay
 lda !clusters+4,y
 .byte 0x29,255,0
 tax
 sep #$20
 lda #1
 sta !used,x
 rep #$20
 .byte 0xa5,cp_translate
 beq .Lcp_marknext
 txa
 .byte 0x20
 .short .Lcp_index-0x0b0000
 .byte 0xa4,cp_cache
 lda 0,x
 sta !cluster_cache_x,y
 lda 2,x
 sta !cluster_cache_y,y
.Lcp_marknext:
 .byte 0xe6,cp_cache
 .byte 0xe6,cp_cache
 .byte 0xe6,cp_j
 .byte 0xa5,cp_j
 .byte 0xc5,cp_count
 bcc .Lcp_mark
 bra .Lcp_nextgroup
.Lcp_invalidate:
 .byte 0xa6,cp_ptr
 .byte 0xa9,0,0
 sta !clusters+12,x
.Lcp_nextgroup:
 .byte 0xa6,cp_ptr
 lda !clusters+12,x
 .byte 0x29,255,0
 bne .Lcp_occupied
 .byte 0xe6,cp_free
.Lcp_occupied:
 .byte 0xa5,cp_ptr
 clc
 .byte 0x69,14,0
 .byte 0x85,cp_ptr
 .byte 0xe6,cp_slot
 .byte 0xa5,cp_slot
 .byte 0xc9,8,0
 bcs .Lcp_groupsdone
 .byte 0x4c
 .short .Lcp_group-0x0b0000
.Lcp_groupsdone:
 .byte 0xa2,94,0
 .byte 0xa9,0,0
.Lcp_cleardirty:
 sta !enemy_visual_dirty,x
 dex
 dex
 bpl .Lcp_cleardirty
 .byte 0xa5,cp_free
 bne .Lcp_searchpending
 stz !cluster_search_left
 .byte 0x4c
 .short .Lcp_done-0x0b0000
.Lcp_searchpending:
 lda !cluster_search_left
 bne .Lcp_done
 lda !g+4
 .byte 0x29,3,0
 beq .Lcp_buckets
 .byte 0x4c
 .short .Lcp_done-0x0b0000
.Lcp_buckets:
 .byte 0x20
 .short .Lhr_time-0x0b0000
 bne .Lcp_grid_time
 .byte 0x4c
 .short .Lcp_done-0x0b0000
.Lcp_grid_time:
 ; Projectile and compositor queries share the same 32-pixel actor grid.
 ; Copy links for a resumable destructive search; live eligibility and
 ; geometry are checked when each candidate is consumed.
 sep #$30
 .byte 0x22
 .short .Lcluster_callback_native_enemy_grid
 .byte 0x80
 rep #$30
 .byte 0x64,cp_bin
 .byte 0xa9,192,0
 sta !cluster_search_left
 .byte 0xa2,190,0
.Lcp_copyheads:
 lda !enemy_head,x
 .byte 0x9f,0,160,0x7f
 dex
 dex
 bpl .Lcp_copyheads
 .byte 0xa2,94,0
.Lcp_copynext:
 lda !enemy_next,x
 sta !cluster_next,x
 dex
 dex
 bpl .Lcp_copynext
.Lcp_done:
 sep #$30
 rts

; Allocate two slots per movement phase to spread validation/refresh work.
; At least four actors must share a composite to repay validation/refresh.
.Lfar_native_cluster_build:
 rep #$30
 .byte 0xa5,cp_free
 bne .Lcb_available
 sep #$30
 rts
.Lcb_available:
 .byte 0x20
 .short .Lhr_time-0x0b0000
 bne .Lcb_search_time
 sep #$30
 rts
.Lcb_search_time:
 ; Continue the same destructive bucket walk over four display updates.
 ; Bound empty-bin and head searches instead of doing all 192 at once.
 lda !cluster_search_left
 beq .Lcb_earlydone
 .byte 0xa9,2,0
 sta !cluster_search_heads
 .byte 0xa9,48,0
 sta !cluster_search_rows
.Lcb_bin:
 lda !cluster_search_heads
 beq .Lcb_earlydone

 .byte 0xa6,cp_bin
 bra .Lcb_pop
.Lcb_earlydone:
 sep #$30
 rts
.Lcb_pop:
 .byte 0xbf,0,160,0x7f
 .byte 0x29,255,0
 .byte 0xc9,255,0
 bne .Lcb_head
 .byte 0x4c
 .short .Lcb_nextbin-0x0b0000
.Lcb_head:
 .byte 0x85,cp_head
 tay
 sep #$20
 lda !cluster_next,y
 .byte 0x9f,0,160,0x7f
 lda !used,y
 rep #$20
 .byte 0x29,255,0
 beq .Lcb_free
 .byte 0x4c
 .short .Lcb_bin-0x0b0000
.Lcb_free:
 dec !cluster_search_heads
 .byte 0xa5,cp_head
 .byte 0x20
 .short .Lcp_index-0x0b0000
 .byte 0x20
 .short .Lcp_eligible-0x0b0000
 bne .Lcb_livehead
 .byte 0x4c
 .short .Lcb_bin-0x0b0000
.Lcb_livehead:
 .byte 0xa5,cp_head
 asl a
 tax
 lda !g+4
 sec
 .byte 0xff,0,217,127
 .byte 0xc9,4,0
 bcs .Lcb_settled_head
 .byte 0x4c
 .short .Lcb_bin-0x0b0000
.Lcb_settled_head:
 ; A phase owns exactly two slots; avoid scanning the other six.
 .byte 0xa5,cp_head
 .byte 0x29,3,0
 .byte 0x85,cp_slot
 asl a
 tax
 lda !cluster_offsets,x
 .byte 0x85,cp_ptr
 tax
 lda !clusters+12,x
 .byte 0x29,255,0
 beq .Lcb_create
 .byte 0xa5,cp_slot
 clc
 .byte 0x69,4,0
 .byte 0x85,cp_slot
 asl a
 tax
 lda !cluster_offsets,x
 .byte 0x85,cp_ptr
 tax
 lda !clusters+12,x
 .byte 0x29,255,0
 beq .Lcb_create
 .byte 0x4c
 .short .Lcb_bin-0x0b0000
.Lcb_create:
 .byte 0xa9,1,0
 .byte 0x85,cp_phase
.Lcb_retry:
 .byte 0xa6,cp_ptr
 .byte 0xa5,cp_head
 sep #$20
 sta !clusters+4,x
 rep #$20
 .byte 0xa9,1,0
 .byte 0x85,cp_count
 .byte 0xa5,cp_head
 .byte 0x20
 .short .Lcp_index-0x0b0000
 lda 0,x
 .byte 0x85,cp_minx
 .byte 0x85,cp_maxx
 lda 2,x
 .byte 0x85,cp_miny
 .byte 0x85,cp_maxy
 .byte 0xa6,cp_head
 lda !cluster_next,x
 .byte 0x29,255,0
 .byte 0x85,cp_candidate
.Lcb_candidate:
 .byte 0xa5,cp_candidate
 .byte 0xc9,255,0
 bne .Lcb_check
 .byte 0x4c
 .short .Lcb_finish-0x0b0000
.Lcb_check:
 tax
 lda !used,x
 .byte 0x29,255,0
 beq .Lcb_unused
 .byte 0x4c
 .short .Lcb_nextcandidate-0x0b0000
.Lcb_unused:
 ; New mixed-phase groups should form from settled packs. Moving actors
 ; remain individual and existing coherent groups retain normal validation.
 .byte 0xa5,cp_candidate
 asl a
 tax
 lda !g+4
 sec
 .byte 0xff,0,217,127
 .byte 0xc9,4,0
 bcs .Lcb_settled
 .byte 0x4c
 .short .Lcb_nextcandidate-0x0b0000
.Lcb_settled:
 .byte 0xa5,cp_candidate
 .byte 0x20
 .short .Lcp_index-0x0b0000
 .byte 0x20
 .short .Lcp_eligible-0x0b0000
 bne .Lcb_livecandidate
 .byte 0x4c
 .short .Lcb_nextcandidate-0x0b0000
.Lcb_livecandidate:
 lda 0,x
 .byte 0x85,cp_newx
 clc
 .byte 0x69,16,0
 .byte 0xc5,cp_maxx
 bcs .Lcb_xlow
 .byte 0x4c
 .short .Lcb_nextcandidate-0x0b0000
.Lcb_xlow:
 .byte 0xa5,cp_minx
 clc
 .byte 0x69,16,0
 .byte 0xc5,cp_newx
 bcs .Lcb_xhigh
 .byte 0x4c
 .short .Lcb_nextcandidate-0x0b0000
.Lcb_xhigh:
 lda 2,x
 .byte 0x85,cp_newy
 clc
 .byte 0x69,16,0
 .byte 0xc5,cp_maxy
 bcs .Lcb_ylow
 .byte 0x4c
 .short .Lcb_nextcandidate-0x0b0000
.Lcb_ylow:
 .byte 0xa5,cp_miny
 clc
 .byte 0x69,16,0
 .byte 0xc5,cp_newy
 bcc .Lcb_nextcandidate
 .byte 0xa5,cp_ptr
 clc
 .byte 0x65,cp_count
 tax
 .byte 0xa5,cp_candidate
 sep #$20
 sta !clusters+4,x
 rep #$20
 .byte 0xe6,cp_count
 .byte 0xa5,cp_newx
 .byte 0xc5,cp_minx
 bcs .Lcb_minx
 .byte 0x85,cp_minx
.Lcb_minx:
 .byte 0xc5,cp_maxx
 bcc .Lcb_maxx
 .byte 0x85,cp_maxx
.Lcb_maxx:
 .byte 0xa5,cp_newy
 .byte 0xc5,cp_miny
 bcs .Lcb_miny
 .byte 0x85,cp_miny
.Lcb_miny:
 .byte 0xc5,cp_maxy
 bcc .Lcb_maxy
 .byte 0x85,cp_maxy
.Lcb_maxy:
 .byte 0xa5,cp_count
 .byte 0xc9,8,0
 beq .Lcb_finish
.Lcb_nextcandidate:
 .byte 0xa6,cp_candidate
 lda !cluster_next,x
 .byte 0x29,255,0
 .byte 0x85,cp_candidate
 .byte 0x4c
 .short .Lcb_candidate-0x0b0000
.Lcb_finish:
 .byte 0xa6,cp_ptr
 .byte 0xa5,cp_count
 .byte 0xc9,4,0
 bcs .Lcb_group
 .byte 0xa9,0,0
 sta !clusters+12,x
 .byte 0x4c
 .short .Lcb_bin-0x0b0000
.Lcb_group:
 ; Store count with valid=0; the refresh budget will populate the texture.
 sta !clusters+12,x
 .byte 0xc6,cp_free
 .byte 0xa6,cp_slot
 sep #$20
 stz !cluster_phase_valid,x
 rep #$20
 .byte 0x64,cp_j
.Lcb_mark:
 .byte 0xa5,cp_ptr
 clc
 .byte 0x65,cp_j
 tay
 lda !clusters+4,y
 .byte 0x29,255,0
 tax
 sep #$20
 lda #1
 sta !used,x
 rep #$20
 .byte 0xe6,cp_j
 .byte 0xa5,cp_j
 .byte 0xc5,cp_count
 bcc .Lcb_mark
 ; Only one new group can be textured per update.
 bra .Lcb_done
.Lcb_nextbin:
 .byte 0xe6,cp_bin
 dec !cluster_search_left
 beq .Lcb_done
 dec !cluster_search_rows
 beq .Lcb_done
 .byte 0x4c
 .short .Lcb_bin-0x0b0000
.Lcb_done:
 sep #$30
 rts

.Lfar_native_cluster_refresh:
 rep #$30
 lda !cluster_refresh_slot
 .byte 0x29,255,0
 .byte 0x85,cp_slot
 asl a
 tax
 lda !cluster_offsets,x
 .byte 0x85,cp_ptr
 tax
 lda !clusters+12,x
 .byte 0x29,255,0
 .byte 0x85,cp_count
 .byte 0xa9,255,255
 .byte 0x85,cp_minx
 .byte 0x85,cp_miny
 .byte 0x64,cp_j
.Lcr_min:
 .byte 0xa5,cp_ptr
 clc
 .byte 0x65,cp_j
 tay
 lda !clusters+4,y
 .byte 0x29,255,0
 .byte 0x20
 .short .Lcp_index-0x0b0000
 lda 0,x
 .byte 0xc5,cp_minx
 bcs .Lcr_minx
 .byte 0x85,cp_minx
.Lcr_minx:
 lda 2,x
 .byte 0xc5,cp_miny
 bcs .Lcr_miny
 .byte 0x85,cp_miny
.Lcr_miny:
 .byte 0xe6,cp_j
 .byte 0xa5,cp_j
 .byte 0xc5,cp_count
 bcc .Lcr_min
 .byte 0xa6,cp_ptr
 .byte 0xa5,cp_minx
 sec
 .byte 0xe9,8,0
 sta !clusters,x
 .byte 0xa5,cp_miny
 sec
 .byte 0xe9,8,0
 sta !clusters+2,x
 .byte 0xa5,cp_slot
 xba
 asl a
 sta !compose_dest
 lda !g+4
 .byte 0x29,8,0
 beq .Lcr_phasebase
 lda !compose_dest
 .byte 0x09,0,0x10
 sta !compose_dest
.Lcr_phasebase:
 sep #$30
 .byte 0x22
 .short .Lcluster_callback_cluster_clear
 .byte 0x80
 rep #$30
 .byte 0xa5,cp_slot
 asl a
 asl a
 asl a
 asl a
 .byte 0x85,cp_cache
 .byte 0x64,cp_j
 .byte 0xa9,255,255
 .byte 0x85,cp_newx
 .byte 0x85,cp_newy
.Lcr_member:
 .byte 0xa5,cp_ptr
 clc
 .byte 0x65,cp_j
 tay
 lda !clusters+4,y
 .byte 0x29,255,0
 .byte 0x20
 .short .Lcp_index-0x0b0000
 lda 0,x
 .byte 0x85,cp_x
 lda 2,x
 .byte 0x85,cp_y
 .byte 0xa6,cp_cache
 .byte 0xa5,cp_x
 sta !cluster_cache_x,x
 sec
 .byte 0xe5,cp_minx
 .byte 0x85,cp_maxx
 .byte 0xa5,cp_y
 sta !cluster_cache_y,x
 sec
 .byte 0xe5,cp_miny
 .byte 0x85,cp_maxy
 .byte 0xa9,0,0
 .byte 0x85,cp_phase
 .byte 0xa5,cp_x
 cmp !g+1668
 bcc .Lcr_facing
 .byte 0xa9,2,0
 .byte 0x85,cp_phase
.Lcr_facing:
 lda !g+4
 lsr a
 lsr a
 lsr a
 clc
 .byte 0x65,cp_enemy
 .byte 0x29,1,0
 clc
 .byte 0x65,cp_phase
 asl a
 asl a
 asl a
 .byte 0x85,cp_phase
 .byte 0xa5,cp_maxx
 .byte 0x29,7,0
 .byte 0x05,cp_phase
 sta !compose_src
 .byte 0xa5,cp_maxy
 .byte 0x29,7,0
 asl a
 .byte 0x85,cp_y
 .byte 0xa5,cp_maxy
 .byte 0x29,24,0
 asl a
 asl a
 asl a
 asl a
 clc
 .byte 0x65,cp_y
 adc !compose_dest
 sta !compose_at
 .byte 0xa5,cp_maxx
 .byte 0x29,24,0
 asl a
 asl a
 clc
 adc !compose_at
 sta !compose_at
 .byte 0xc5,cp_newx
 bne .Lcr_stamp
 lda !compose_src
 .byte 0xc5,cp_newy
 beq .Lcr_stamped
 lda !compose_at
.Lcr_stamp:
 .byte 0x85,cp_newx
 lda !compose_src
 .byte 0x85,cp_newy
 sep #$30
 .byte 0x22
 .short .Lcluster_callback_cluster_blit
 .byte 0x80
 rep #$30
.Lcr_stamped:
 .byte 0xe6,cp_cache
 .byte 0xe6,cp_cache
 .byte 0xe6,cp_j
 .byte 0xa5,cp_j
 .byte 0xc5,cp_count
 bcs .Lcr_finish
 .byte 0x4c
 .short .Lcr_member-0x0b0000
.Lcr_finish:
 .byte 0xa5,cp_slot
 asl a
 tax
 lda !g+1668
 sta !cluster_cache_target,x
 .byte 0xa6,cp_slot
 lda !g+4
 lsr a
 lsr a
 lsr a
 .byte 0x29,1,0
 .byte 0x85,cp_phase
 tay
 sep #$20
 sta !cluster_cache_phase,x
 lda !cluster_phase_bits,y
 ora !cluster_phase_valid,x
 sta !cluster_phase_valid,x
 stz !cluster_dirty,x
 rep #$20
 .byte 0xa6,cp_ptr
 sep #$20
 lda #1
 sta !clusters+13,x
 rep #$30
 .byte 0xa5,cp_phase
 asl a
 asl a
 asl a
 clc
 .byte 0x65,cp_slot
 tax
 .byte 0xa9,1,0
 .byte 0xe0,0,0
 beq .Lcr_mask
.Lcr_shift:
 asl a
 dex
 bne .Lcr_shift
.Lcr_mask:
 ora !cluster_upload
 sta !cluster_upload
 sep #$30
 rts

.section .rodata,"a",@progbits
cluster_offsets: .short 0,14,28,42,56,70,84,98
cluster_phase_bits: .byte 1,2
cluster_big_bits: .byte 2,8,32,128
cluster_left_bits: .byte 1,4,16,64
.section .render_helpers,"ax",@progbits
.Lfar_native_cluster_draw:
 rep #$30
 .byte 0xa2,94,0
 .byte 0xa9,0,0
.Lcd_clear:
 sta !used,x
 dex
 dex
 bpl .Lcd_clear
 stz !render_grouped
 stz !render_clusters
 lda !g+4
 .byte 0x29,7,0
 .byte 0x85,cp_slot
 .byte 0xa9,8,0
 .byte 0x85,cp_phase
.Lcd_slot:
 .byte 0xa5,cp_slot
 asl a
 tax
 lda !cluster_offsets,x
 .byte 0x85,cp_ptr
 tax
 lda !clusters+12,x
 .byte 0x29,255,0
 .byte 0x85,cp_count
 .byte 0xc9,2,0
 bcs .Lcd_countok
 .byte 0x4c
 .short .Lcd_next-0x0b0000
.Lcd_countok:
 lda !clusters+13,x
 .byte 0x29,255,0
 bne .Lcd_valid
 .byte 0x4c
 .short .Lcd_next-0x0b0000
.Lcd_valid:
 ; A deferred refresh must draw its actors individually this update.
 .byte 0xa4,cp_slot
 lda !cluster_dirty,y
 .byte 0x29,255,0
 beq .Lcd_current
 .byte 0x4c
 .short .Lcd_next-0x0b0000
.Lcd_current:
 lda !clusters,x
 sec
 sbc !g+32
 .byte 0x85,cp_minx
 clc
 .byte 0x69,31,0
 .byte 0xc9,31,1
 bcc .Lcd_xok
 .byte 0x4c
 .short .Lcd_next-0x0b0000
.Lcd_xok:
 lda !clusters+2,x
 sec
 sbc !g+34
 clc
 .byte 0x69,32,0
 .byte 0x85,cp_miny
 .byte 0xc9,208,0
 bcc .Lcd_yhigh
 .byte 0x4c
 .short .Lcd_next-0x0b0000
.Lcd_yhigh:
 .byte 0xc9,1,0
 bcs .Lcd_yok
 .byte 0x4c
 .short .Lcd_next-0x0b0000
.Lcd_yok:
 lda !sprites
 .byte 0x29,255,0
 .byte 0xc9,128,0
 bcc .Lcd_space
 .byte 0x4c
 .short .Lcd_done-0x0b0000
.Lcd_space:
 .byte 0xa5,cp_miny
 lsr a
 lsr a
 lsr a
 sep #$20
 sta !budget_top
 lda #4
 sta !budget_cost
 rep #$20
 .byte 0xa5,cp_miny
 clc
 .byte 0x69,31,0
 .byte 0xc9,224,0
 bcc .Lcd_bottom
 .byte 0xa9,223,0
.Lcd_bottom:
 lsr a
 lsr a
 lsr a
 inc a
 sep #$20
 sta !budget_bottom
 sep #$30
 .byte 0x22
 .short .Lcluster_callback_sprite_budget
 .byte 0x80
 bne .Lcd_draw
 rep #$30
 .byte 0x4c
 .short .Lcd_next-0x0b0000
.Lcd_draw:
 rep #$30
 lda !sprites
 .byte 0x29,255,0
 asl a
 asl a
 tax
 .byte 0xa5,cp_minx
 .byte 0x29,255,0
 .byte 0x85,cp_x
 .byte 0xa5,cp_miny
 xba
 .byte 0x05,cp_x
 sta !oam,x
 .byte 0xa5,cp_slot
 .byte 0x29,4,0
 asl a
 asl a
 asl a
 asl a
 .byte 0x85,cp_x
 .byte 0xa5,cp_slot
 .byte 0x29,3,0
 asl a
 asl a
 .byte 0x05,cp_x
 .byte 0x09,0,0x35
 .byte 0x85,cp_x
 .byte 0xa4,cp_slot
 lda !cluster_cache_phase,y
 .byte 0x29,1,0
 beq .Lcd_phasezero
 .byte 0xa5,cp_x
 .byte 0x09,128,0
 bra .Lcd_phasetile
.Lcd_phasezero:
 .byte 0xa5,cp_x
.Lcd_phasetile:
 sta !oam+2,x
 lda !sprites
 .byte 0x29,3,0
 tax
 sep #$20
 lda !cluster_big_bits,x
 .byte 0x85,cp_dirty
 rep #$20
 .byte 0xa5,cp_minx
 .byte 0x29,0,1
 beq .Lcd_bits
 sep #$20
 .byte 0xa5,cp_dirty
 ora !cluster_left_bits,x
 .byte 0x85,cp_dirty
 rep #$20
.Lcd_bits:
 lda !sprites
 .byte 0x29,255,0
 lsr a
 lsr a
 tax
 sep #$20
 lda !oam+512,x
 .byte 0x05,cp_dirty
 sta !oam+512,x
 inc !sprites
 rep #$20
 inc !render_clusters
 lda !render_grouped
 clc
 .byte 0x65,cp_count
 sta !render_grouped
 .byte 0x64,cp_j
.Lcd_mark:
 .byte 0xa5,cp_ptr
 clc
 .byte 0x65,cp_j
 tay
 lda !clusters+4,y
 .byte 0x29,255,0
 tax
 sep #$20
 lda #1
 sta !used,x
 rep #$20
 .byte 0xe6,cp_j
 .byte 0xa5,cp_j
 .byte 0xc5,cp_count
 bcc .Lcd_mark
.Lcd_next:
 .byte 0xa5,cp_slot
 inc a
 .byte 0x29,7,0
 .byte 0x85,cp_slot
 .byte 0xc6,cp_phase
 beq .Lcd_done
 .byte 0x4c
 .short .Lcd_slot-0x0b0000
.Lcd_done:
 sep #$30
 rts

.Lfar_native_cluster_budget:
 rep #$30
 .byte 0xa9,8,0
 .byte 0x85,hr_left
 .byte 0xa9,1,0
 .byte 0x85,hr_budget
.Lhr_loop:
 lda !cluster_cursor
 .byte 0x29,255,0
 tay
 inc a
 .byte 0x29,7,0
 sep #$20
 sta !cluster_cursor
 rep #$20
 tya
 asl a
 tax
 lda !cluster_offsets,x
 tax
 lda !clusters+12,x
 .byte 0x29,255,0
 .byte 0xc9,2,0
 bcc .Lhr_next
 lda !clusters+13,x
 .byte 0x29,255,0
 beq .Lhr_refresh
 lda !cluster_dirty,y
 .byte 0x29,255,0
 beq .Lhr_next
.Lhr_refresh:
 .byte 0x20
 .short .Lhr_time-0x0b0000
 bne .Lhr_refresh_now
 inc !cluster_refresh_deferred
 bra .Lhr_done
.Lhr_refresh_now:
 tya
 sep #$20
 sta !cluster_refresh_slot
 sep #$30
 .byte 0x20
 .short .Lfar_native_cluster_refresh-0x0b0000
 rep #$30
 .byte 0xc6,hr_budget
 beq .Lhr_done
.Lhr_next:
 .byte 0xc6,hr_left
 bne .Lhr_loop
.Lhr_done:
 sep #$30
 rts
; Reserve time for the complete individual actor draw and presentation.
; Optional texture construction cannot consume the next display deadline.
.Lhr_time:
 lda !g+3253
 .byte 0x29,255,0
 beq .Lhr_slow_time
 .byte 0xc9,2,0
 beq .Lhr_fast_time
 lda !last_frame
 inc a
 bra .Lhr_compare_time
.Lhr_slow_time:
 lda !last_frame
 clc
 .byte 0x69,3,0
 bra .Lhr_compare_time
.Lhr_fast_time:
 lda !last_frame
.Lhr_compare_time:
 sec
 sbc !frame_count
 beq .Lhr_latch_time
 bpl .Lhr_time_yes
 bra .Lhr_time_no
.Lhr_latch_time:
 sep #$20
 lda $213f
 lda $2137
 lda $213d
 .byte 0x85,cp_newx
 lda $213d
 and #1
 .byte 0x85,cp_newx+1
 rep #$20
 .byte 0xa5,cp_newx
 .byte 0xc9,225,0
 bcs .Lhr_time_yes
 .byte 0xc9,24,0
 bcc .Lhr_time_yes
.Lhr_time_no:
 .byte 0xa9,0,0
 rts
.Lhr_time_yes:
 .byte 0xa9,1,0
 rts
.Lfar_native_cluster_reset:
 rep #$30
 stz !cluster_search_left
 .byte 0xa2,98,0
 .byte 0xa9,0,0
.Lhr_clear:
 sta !clusters+12,x
 txa
 sec
 .byte 0xe9,14,0
 tax
 bmi .Lhr_cleared
 .byte 0xa9,0,0
 bra .Lhr_clear
.Lhr_cleared:
 .byte 0xa9,0,0
 .byte 0xa2,94,0
.Lhr_used:
 sta !used,x
 dex
 dex
 bpl .Lhr_used
 sep #$30
 rts

; Actor addresses replace repeated multiply-by-eleven in composition loops.
.section .actor_lut,"a",@progbits
.global enemy_addresses
enemy_addresses:
 .short g+1740
 .short g+1751
 .short g+1762
 .short g+1773
 .short g+1784
 .short g+1795
 .short g+1806
 .short g+1817
 .short g+1828
 .short g+1839
 .short g+1850
 .short g+1861
 .short g+1872
 .short g+1883
 .short g+1894
 .short g+1905
 .short g+1916
 .short g+1927
 .short g+1938
 .short g+1949
 .short g+1960
 .short g+1971
 .short g+1982
 .short g+1993
 .short g+2004
 .short g+2015
 .short g+2026
 .short g+2037
 .short g+2048
 .short g+2059
 .short g+2070
 .short g+2081
 .short g+2092
 .short g+2103
 .short g+2114
 .short g+2125
 .short g+2136
 .short g+2147
 .short g+2158
 .short g+2169
 .short g+2180
 .short g+2191
 .short g+2202
 .short g+2213
 .short g+2224
 .short g+2235
 .short g+2246
 .short g+2257
 .short g+2268
 .short g+2279
 .short g+2290
 .short g+2301
 .short g+2312
 .short g+2323
 .short g+2334
 .short g+2345
 .short g+2356
 .short g+2367
 .short g+2378
 .short g+2389
 .short g+2400
 .short g+2411
 .short g+2422
 .short g+2433
 .short g+2444
 .short g+2455
 .short g+2466
 .short g+2477
 .short g+2488
 .short g+2499
 .short g+2510
 .short g+2521
 .short g+2532
 .short g+2543
 .short g+2554
 .short g+2565
 .short g+2576
 .short g+2587
 .short g+2598
 .short g+2609
 .short g+2620
 .short g+2631
 .short g+2642
 .short g+2653
 .short g+2664
 .short g+2675
 .short g+2686
 .short g+2697
 .short g+2708
 .short g+2719
 .short g+2730
 .short g+2741
 .short g+2752
 .short g+2763
 .short g+2774
 .short g+2785

.section .text,"ax",@progbits
.Lcluster_callback_native_enemy_grid:
 jsr native_enemy_grid
 rtl
.Lcluster_callback_cluster_clear:
 jsr cluster_clear
 rtl
.Lcluster_callback_cluster_blit:
 jsr cluster_blit
 rtl
.Lcluster_callback_sprite_budget:
 jsr sprite_budget
 rtl

.section .text,"ax",@progbits
.global native_cluster_prepare
native_cluster_prepare:
 .byte 0x22
 .short .Lbridge_native_cluster_prepare-0x0b0000
 .byte 0x8b
 rts
.global native_cluster_build
native_cluster_build:
 .byte 0x22
 .short .Lbridge_native_cluster_build-0x0b0000
 .byte 0x8b
 rts
.global native_cluster_refresh
native_cluster_refresh:
 .byte 0x22
 .short .Lbridge_native_cluster_refresh-0x0b0000
 .byte 0x8b
 rts
.global native_cluster_draw
native_cluster_draw:
 .byte 0x22
 .short .Lbridge_native_cluster_draw-0x0b0000
 .byte 0x8b
 rts
.global native_cluster_budget
native_cluster_budget:
 .byte 0x22
 .short .Lbridge_native_cluster_budget-0x0b0000
 .byte 0x8b
 rts
.global native_cluster_reset
native_cluster_reset:
 .byte 0x22
 .short .Lbridge_native_cluster_reset-0x0b0000
 .byte 0x8b
 rts

.section .render_helpers,"ax",@progbits
.Lbridge_native_cluster_prepare:
 .byte 0x20
 .short .Lfar_native_cluster_prepare-0x0b0000
 rtl
.Lbridge_native_cluster_build:
 .byte 0x20
 .short .Lfar_native_cluster_build-0x0b0000
 rtl
.Lbridge_native_cluster_refresh:
 .byte 0x20
 .short .Lfar_native_cluster_refresh-0x0b0000
 rtl
.Lbridge_native_cluster_draw:
 .byte 0x20
 .short .Lfar_native_cluster_draw-0x0b0000
 rtl
.Lbridge_native_cluster_budget:
 .byte 0x20
 .short .Lfar_native_cluster_budget-0x0b0000
 rtl
.Lbridge_native_cluster_reset:
 .byte 0x20
 .short .Lfar_native_cluster_reset-0x0b0000
 rtl
