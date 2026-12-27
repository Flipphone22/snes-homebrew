; Reset native private state at the frontend game-start boundary.
.section .shim,"axB",@progbits
.global native_overlay_shim
native_overlay_shim:
 sep #32
 lda !overlay_command
 cmp #4
 bne .Lshim_old
 .byte 0x22
 .short native_worker_reset-0x8a0000
 .byte 0x8a
.Lshim_old:
 .byte 0x22,0,32,126
 rts
.section .text.native_worker_bridge,"axB",@progbits
.global native_worker_reset,native_worker_bridge,native_worker_c_begin,native_worker_c_end
native_worker_reset:
 php
 rep #48
 pha
 phx
 .byte 0xa2,254,0
 .byte 0xa9,0,0
.Lreset_dp:
 sta >0x7f6000,x
 dex
 dex
 bpl .Lreset_dp
 ; Software stack and dynamic frame head, as required by the native CRT.
 .byte 0xa9,0,24
 sta >0x7f6040
 .byte 0xa9,0,0
 sta >0x7f6200
 plx
 pla
 plp
 rtl
native_worker_bridge:
 php
 rep #48
 pha
 phx
 phy
 phb
 phd
 sep #32
.Lworker_wait:
 lda !async_pending
 beq .Lworker_disable
 wai
 bra .Lworker_wait
.Lworker_disable:
 lda #1
 sta !0x4200
 rep #32
 .byte 0xa9,0,0
 tcd
 .byte 0xa2,254,0
.Lworker_swap_in:
 lda !0,x
 sta >0x7f6100,x
 lda >0x7f6000,x
 sta !0,x
 dex
 dex
 bpl .Lworker_swap_in
 ; The native SDK stack is fixed at $1000..$17FF. The actor worker
 ; never accesses effects/settings/rail history; borrow $1624..$17FF and preserve
 ; those bytes across the activation. Native ABI tests enforce this bound.
 .byte 0xa2,218,1
.Lworker_stack_save:
 lda !0x1624,x
 sta >0x7f6300,x
 dex
 dex
 bpl .Lworker_stack_save
 lda >0x7f6200
 bne native_worker_c_begin
 ; Initialization runs under the same D/DBR/interrupt contract as C.
 jsl __mos_native_zero_globals_table_v1
 jsl __mos_native_initialize_memory
 .byte 0xa9,1,0
 sta >0x7f6200
native_worker_c_begin:
 jsl native_game_step
native_worker_c_end:
 rep #48
 .byte 0xa2,218,1
.Lworker_stack_restore:
 lda >0x7f6300,x
 sta !0x1624,x
 dex
 dex
 bpl .Lworker_stack_restore
 .byte 0xa2,254,0
.Lworker_swap_out:
 lda !0,x
 sta >0x7f6000,x
 lda >0x7f6100,x
 sta !0,x
 dex
 dex
 bpl .Lworker_swap_out
 pld
 plb
 ply
 plx
 pla
 plp
 ; The native C activation has ended and the frontend's DP is restored.
 sep #32
 lda #129
 sta !0x4200
 rtl
