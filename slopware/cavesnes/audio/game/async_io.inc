; Owned audio reservation $02D0..$02FF, outside compiler frames ($0309+).
.ENUM $00D0
aio_state DSB 1       ; 0 idle, 1 next packet, 2 pointer ACK, 3 BRR ACK,
                      ; 4 scanline stream, 5 complete, 6 fatal timeout,
                      ; 7 burst packet (99-byte bursts remain)
aio_owner DSB 1
aio_source DSB 3
aio_destination DSB 2
aio_remaining DSB 2
aio_triples DSB 1
aio_blocks DSB 1
aio_watchdog DSB 2
aio_yield DSB 1
aio_patch DSB 1
aio_slot DSB 1
aio_total DSB 2
aio_enabled DSB 1
aio_inside DSB 1
aio_command DSB 1
aio_budget DSB 1
aio_pointer_dirty DSB 1
music_work DSB 1        ; 0 idle, 1 prefill, 2 refill
music_partial DSB 1     ; slot invalid until all changed blocks arrive
music_offset DSB 2
aio_cursor DSB 2
aio_packet_end DSB 2
.ENDE
.ENUM $00EF
stream_queue DSB 1
.ENDE
.ENUM $0307
service_defer DSB 1
.ENDE
.ENUM $00F0
aio_preloaded DSB 1
aio_stream_end DSB 3
aio_stream_left DSB 2
aio_stream_final DSB 1
aio_reserved DSB 1
.ENDE

.ACCU 8
; Carry set while a packet owns the ports. A fatal timeout retains ownership.
AsyncBusBusy:
  lda aio_state
  cmp #8
  beq _aio_busy
  cmp #7
  beq _aio_busy
  cmp #6
  beq _aio_busy
  cmp #2
  bcc _aio_free
  cmp #5
  bcs _aio_free
_aio_busy:
  sec
  rts
_aio_free:
  clc
  rts

; Continue at most one bounded packet while ACKs are ready. A short 64-poll
; window yields during long SPC tracker work; Y is saved only on yielding.
; Pattern service at packet boundaries is accounted separately in profiling.
; The C VBlank wait uses short steps so it can recheck its scanline cutoff.
AsyncPollIdle:
  ; Main-thread gameplay checkpoints historically also pump during VBlank.
  ; Keep their small cap; the larger beam-bounded batch is visible-only.
  lda $4212
  bpl _aio_idle_visible
  lda aio_state
  cmp #7
  bne _aio_idle_blank
  lda aio_enabled
  beq _aio_idle_blank
  lda.w song_phase
  bne _aio_idle_blank
  ; The idle wait has nothing else to do until this VBlank ends: let a
  ; burst packet use those lines too. 255 stands for the end of the frame.
  lda #255
  sta irq_deadline
  jsr _burst_visible
  stz irq_deadline
  rts
_aio_idle_blank:
  lda #8
  jmp AsyncPollBudget
_aio_idle_visible:
  ; Amortize the native/C entry cost during existing idle time. The beam
  ; deadline, not an ACK wait, bounds this larger batch before PPU DMA.
  lda #208
  sta irq_deadline
  lda #64
  jsr AsyncPollBudget
  stz irq_deadline
  rts
AsyncPoll:
  lda #32
AsyncPollBudget:
  sta aio_budget
  lda.w song_phase
  beq _aio_step
  jsr AsyncTimeRemaining
  bcc +
  rts
+:
  jmp SongPoll
_aio_step:
  jsr AsyncTimeRemaining
  bcc +
  rts
+:
  lda aio_enabled
  bne +
  rts
+:
  lda aio_state
  bne _aio_has_job
  lda.w service_defer
  bne _aio_return
  jsr GameService
  lda aio_state
  beq _aio_return
  jmp AsyncAgain
_aio_has_job:
  cmp #8
  beq _aio_wait_ack
  cmp #7
  bne +
  jmp AsyncBurst
+:
  cmp #4
  bne +
  jmp StreamStep
+:
  cmp #5
  bne +
  lda aio_owner
  cmp #3
  bne _aio_try_music_commit
  jsr FXPacketCommit
  jmp AsyncAgain
_aio_try_music_commit:
  cmp #5
  bne _aio_try_page_commit
  jsr MusicPacketCommit
  jmp AsyncAgain
_aio_try_page_commit:
  cmp #6
  bne _aio_c_completion
  jsr PagePacketCommit
  jmp AsyncAgain
_aio_c_completion:
  ; IRQ may complete a C-owned upload while the main thread is busy.
  ; Retain its completion separately so music/SFX deadlines can progress.
  sta audio_completion
  stz aio_state
  stz aio_owner
  rts
+:
  cmp #5
  bcs _aio_return
  cmp #1
  beq _aio_begin
_aio_wait_ack:
  lda sequence
  ldx #64
  lda irq_deadline
  beq +
  ldx #16
+:
  lda sequence
_aio_short_ack:
  cmp $2141
  bne +
  jmp _aio_ack
+:
  dex
  bne _aio_short_ack
  rep #$20
  .ACCU 16
  inc aio_watchdog
  lda aio_watchdog
  sep #$20
  .ACCU 8
  bne _aio_return
  lda #6
  sta aio_state
  lda #1
  sta error
_aio_return:
  rts
_aio_begin:
  lda aio_yield
  beq _aio_start_packet
  stz aio_yield
  lda aio_inside
  bne _aio_start_packet
  lda.w service_defer
  bne _aio_start_packet
  ; Music/page uploads get the port between packets. Their urgent hook
  ; can finish another packet without recursively entering this service.
  jsr GameService
  rts
_aio_start_packet:
  lda aio_owner
  cmp #16
  beq +
  cmp #7
  bcc +
  jmp ControlDispatch
+:
  lda aio_command
  beq +
  sta $2140
  lda aio_owner
  cmp #6
  beq _aio_page_command
  stz $2142
  stz $2143
  bra _aio_command_parameters_ready
_aio_page_command:
  lda aio_destination
  sta $2142
  lda aio_destination+1
  sta $2143
_aio_command_parameters_ready:
  jsr AsyncCommandToken
  lda #2
  sta aio_state
  jmp AsyncAgain
+:
  rep #$20
  .ACCU 16
  lda aio_remaining
  beq _aio_empty
  cmp #757
  bcc +
  lda #756
+:
  ; n is a positive multiple of9 and at most756. floor(n*57/512)
  ; is exactly n/9 on this domain; n*64 fits16 bits. Fixed cost avoids
  ; a variable-length setup loop inside an otherwise bounded timer IRQ.
  sta temporary
  asl a
  asl a
  asl a
  sta aio_packet_end
  asl a
  asl a
  asl a
  sec
  sbc aio_packet_end
  clc
  adc temporary
  xba
  and #255
  lsr a
  tax
  sep #$20
  .ACCU 8
  txa
  sta aio_blocks
  asl a
  clc
  adc aio_blocks
  sta aio_triples
  rep #$20
  .ACCU 16
  lda #$FFFF
  sta aio_packet_end
  sep #$20
  .ACCU 8
  lda aio_patch
  beq _aio_patch_position_ready
  rep #$20
  .ACCU 16
  lda aio_remaining
  sec
  sbc #9
  sta aio_packet_end
  sep #$20
  .ACCU 8
_aio_patch_position_ready:
  lda aio_pointer_dirty
  bne +
  jmp _aio_send_brr
+:
  lda aio_destination
  sta $2142
  lda aio_destination+1
  sta $2143
  lda #13
  sta $2140
  jsr AsyncCommandToken
  lda #2
  sta aio_state
  jmp AsyncAgain
_aio_empty:
  sep #$20
  .ACCU 8
  lda #5
  sta aio_state
  rts
_aio_ack:
  stz aio_watchdog
  stz aio_watchdog+1
  lda aio_state
  cmp #8
  bne +
  jmp ControlWordAck
+:
  cmp #2
  bne _aio_after_pointer_ack
  lda aio_owner
  cmp #16
  beq +
  cmp #7
  bcc +
  jmp ControlCommandAck
+:
  lda aio_command
  bne +
  jmp _aio_send_brr
+:
  cmp #13
  bne +
  lda aio_owner
  cmp #6
  bne +
  jmp PagePointerReady
+:
  stz aio_command
  lda #5
  sta aio_state
  rts
_aio_after_pointer_ack:
  lda aio_state
  cmp #3
  bne +
  lda aio_patch
  bit #$40
  beq _aio_raw_brr_ack
  jmp MusicFillAck
_aio_raw_brr_ack:
  ; Music (5) and effect-ring (3) packets plan bursts; other owners use
  ; this bit for their own flags.
  bit #$20
  beq _aio_triple_packet
  lda aio_owner
  cmp #5
  beq _aio_burst_packet
  cmp #3
  beq _aio_burst_packet
  cmp #1
  beq _aio_burst_packet
_aio_triple_packet:
  rts                     ; streams have no command answer to wait for
_aio_burst_packet:
  lda #7
  sta aio_state
  jmp AsyncBurst
+:
  rts
_aio_packet_acknowledged:
  sty aio_cursor
  rep #$20
  .ACCU 16
  lda aio_remaining
  sec
  sbc aio_cursor
  sta aio_remaining
  lda aio_source
  clc
  adc aio_cursor
  sta aio_source
  sep #$20
  .ACCU 8
  bcc +
  inc aio_source+2
+:
  rep #$20
  .ACCU 16
  lda aio_cursor
  clc
  adc aio_destination
  sta aio_destination
  stz aio_cursor
  lda aio_remaining
  sep #$20
  .ACCU 8
  beq _aio_finished
  lda #1
  sta aio_state
  sta aio_yield
  rts
_aio_finished:
  lda #5
  sta aio_state
  lda aio_owner
  cmp #3
  beq _aio_internal_finished
  cmp #5
  beq _aio_internal_finished
  cmp #6
  beq _aio_internal_finished
  rts
_aio_internal_finished:
  jmp AsyncAgain
_aio_send_brr:
  lda aio_owner
  cmp #1
  bne +
  jsr AsyncEffectBurstPlan
+:
  stz aio_cursor
  stz aio_cursor+1
  stz aio_pointer_dirty
  lda aio_blocks
  sta $2142
  stz $2143
  lda aio_patch
  bit #$40
  beq _aio_raw_brr_command
  lda #28
  bra _aio_brr_command_ready
_aio_raw_brr_command:
  bit #$20
  beq +
  ; Music (5), effect-ring (3) and cached-effect (1) packets plan bursts.
  lda aio_owner
  cmp #5
  beq _aio_burst_command
  cmp #1
  beq _aio_burst_command
  cmp #3
  bne +
_aio_burst_command:
  lda #1
  sta $2143
  lda #28
  bra _aio_brr_command_ready
+:
  lda aio_patch           ; the SPC sets the loop flag in the last block
  asl a
  lda #0
  rol a
  sta $2143
  lda #18
  sta $2140
  jsr StreamToken
  sta sequence
  sta $2141
  jmp StreamOpen          ; its answer already asks for the first run
_aio_brr_command_ready:
  sta $2140
  jsr AsyncCommandToken
  lda #3
  sta aio_state
  jmp AsyncAgain
; Burst sender for music packets (state 7). Each burst is a lead triple
; with a token, then k four-byte units, k a multiple of three up to 24, so
; every burst and every remainder stays a multiple of three bytes. The
; receiver free-runs once the token is confirmed: interrupts stay masked
; and both source mappings are prepared first. k follows the visible lines
; left. A final token with k = 31 closes the packet.
; Scratch reuses packet fields that are dead in this state:
;   aio_watchdog/aio_yield  first source mapping
;   vm_address              offset where the second mapping begins
;   aio_budget/aio_pointer_dirty  vm_address - 3
;   aio_blocks              units left      aio_triples  expected ACK
;   vm_prefetch0..2, aio_command  next unit
AsyncBurst:
  lda $4212
  bpl _burst_visible
  rts
_burst_visible:
  php
  sei
  ; Nothing is mapped yet: an empty first mapping that ends at the cursor
  ; and a second that covers nothing, so the common path maps the piece.
  rep #$20
  .ACCU 16
  lda aio_cursor
  sta vm_address
  sta vm_end
  sep #$20
  .ACCU 8
_burst_again:
  lda irq_deadline
  bne _burst_limit_ready
  lda #224
_burst_limit_ready:
  ; The idle wait's 208 keeps 17 lines before VBlank for ACK probes that
  ; can stall. A burst's length is fixed in advance: it may run to 216.
  cmp #208
  beq _burst_limit_idle
  cmp #255
  beq _burst_limit_store
  cmp #224
  beq _burst_limit_store
  ; Timer interrupt: its deadline is six lines before the next slot. When
  ; the foreground is busy for many fields this is the only sender, so a
  ; burst may use the slot up to its end; if it runs over, the exit path
  ; re-arms the timer from the beam. Never past line 216.
  ; A bus song two or more chunks behind may keep sending to line 216: in
  ; saturated rooms (PAL Labyrinth M) the slots alone ran out of lines and
  ; the music stopped (error 15). Gameplay gives up that time only then.
  pha
  jsr AsyncMusicUrgent
  bcc _burst_slot_limit
  pla
  bra _burst_limit_idle
_burst_slot_limit:
  pla
  clc
  adc #6
  bcs _burst_limit_idle
  cmp #217
  bcc _burst_limit_store
_burst_limit_idle:
  lda #216
_burst_limit_store:
  sta aio_triples
  ; Nothing left to send: only the short closing token remains, which
  ; needs no burst time and may run from the timer interrupt as well.
  rep #$20
  .ACCU 16
  lda aio_remaining
  cmp aio_cursor
  sep #$20
  .ACCU 8
  bne _burst_needs_time
  jmp _burst_close
_burst_needs_time:
  jsr _burst_time
  bcc _burst_has_time
  jmp _burst_leave
_burst_has_time:
  ; Units by bytes left: (R-3)/12 groups of three, at most eight.
  lda #8
  sta aio_blocks
  rep #$20
  .ACCU 16
  lda aio_remaining
  sec
  sbc aio_cursor
  cmp #99
  bcs _burst_count_ready
  sec
  sbc #3
  ldx #0
_burst_divide:
  cmp #12
  bcc _burst_divided
  sbc #12
  inx
  bra _burst_divide
_burst_divided:
  txa
  sep #$20
  .ACCU 8
  sta aio_blocks
_burst_count_ready:
  sep #$20
  .ACCU 8
  ; [vm_address, vm_end) is readable through vm_pointer and everything
  ; below vm_address through the first mapping. A burst reads at most 103
  ; bytes, less than one 128-byte piece, so one more piece always suffices.
_burst_map_check:
  ldy aio_cursor
  rep #$20
  .ACCU 16
  tya
  clc
  adc #103
  cmp vm_end
  sep #$20
  .ACCU 8
  bcc _burst_mapped
  beq _burst_mapped
  lda vm_pointer
  sta aio_watchdog
  lda vm_pointer+1
  sta aio_watchdog+1
  lda vm_pointer+2
  sta aio_yield
  rep #$20
  .ACCU 16
  lda vm_end
  pha
  tay
  sep #$20
  .ACCU 8
  jsr VMMapAIO
  rep #$20
  .ACCU 16
  pla
  sta vm_address
  sec
  sbc #3
  bcs _burst_budget_ready
  lda #0                  ; a split at offsets 0..2 leaves no whole unit below it
_burst_budget_ready:
  sta aio_budget
  sep #$20
  .ACCU 8
  ; A fresh entry can start near the end of its piece: check again.
  bra _burst_map_check
_burst_mapped:
  ; Lead triple onto the ports, then the first unit ready in scratch, so
  ; nothing but the unit count remains to be decided once the echo comes.
  jsr _burst_load
  lda vm_prefetch0
  sta $2140
  lda vm_prefetch1
  sta $2142
  lda vm_prefetch2
  sta $2143
  dey
  jsr _burst_load
  jsr _burst_offer
  bcc _burst_echoed
  jmp _burst_leave
_burst_echoed:
  ; Fit the unit count to the lines that are left now: three units need
  ; just over three lines, allow four, after six lines of fixed cost.
  jsr _burst_line
  bcc _burst_line_known
  lda aio_triples
_burst_line_known:
  eor #$FF
  sec
  adc aio_triples
  sec
  sbc #6
  bcs _burst_lines_left
  lda #0
_burst_lines_left:
  lsr a
  lsr a
  cmp aio_blocks
  bcs _burst_units_ready
  sta aio_blocks
_burst_units_ready:
  lda aio_blocks
  asl a
  adc aio_blocks
  sta aio_blocks
  ; Expect token+1; answer (token^$80)+k.
  lda sequence
  inc a
  sta aio_triples
  dec a
  eor #$80
  clc
  adc aio_blocks
  sta $2141
  sta sequence
  ldx #60
  lda aio_triples
_burst_first_poll:
  cmp $2141
  beq _burst_confirmed
  dex
  bne _burst_first_poll
  ; The receiver gave up before our answer. Port1 holds that answer, which
  ; sequence already records, so the next token differs from it.
  jmp _burst_leave
_burst_confirmed:
  lda aio_blocks
  bne _burst_unit
  ; Lead triple only: the preloaded unit stays unsent.
  dey
  dey
  dey
  dey
  jmp _burst_final
_burst_unit:
  lda vm_prefetch0
  sta $2140
  lda vm_prefetch1
  sta $2141
  lda vm_prefetch2
  sta $2142
  lda aio_command
  sta $2143
  inc aio_triples
  dec aio_blocks
  beq _burst_last
  cpy aio_budget
  bcs _burst_second_mapping
  lda [aio_watchdog],y
  sta vm_prefetch0
  iny
  lda [aio_watchdog],y
  sta vm_prefetch1
  iny
  lda [aio_watchdog],y
  sta vm_prefetch2
  iny
  lda [aio_watchdog],y
  sta aio_command
  iny
_burst_loaded:
  ldx #255
  lda aio_triples
_burst_unit_poll:
  cmp $2141
  beq _burst_unit
  dex
  bne _burst_unit_poll
  jmp _burst_fatal
_burst_second_mapping:
  cpy vm_address
  bcs _burst_later_mapping
  jsr _burst_load
  bra _burst_loaded
_burst_later_mapping:
  lda [vm_pointer],y
  sta vm_prefetch0
  iny
  lda [vm_pointer],y
  sta vm_prefetch1
  iny
  lda [vm_pointer],y
  sta vm_prefetch2
  iny
  lda [vm_pointer],y
  sta aio_command
  iny
  bra _burst_loaded
_burst_last:
  lda vm_prefetch1
  sta sequence
  lda aio_triples
  jsr _burst_wait
  bcc +
  jmp _burst_fatal
+:
  ; The receiver stores this unit and then publishes the last port1 byte.
  ; When that byte equals the acknowledgement just seen, the port cannot
  ; show the difference and the wait below would pass at once. An offer
  ; written now would be read by the receiver as that last byte and echoed:
  ; a close offer then looks accepted while the packet stays open (song 43
  ; lost a row this way). Give the receiver its 46 cycles first.
  lda sequence
  cmp aio_triples
  bne _burst_final
  ldx #80
-:
  dex
  bne -
_burst_final:
  ; The receiver closes each burst by echoing the last port1 value.
  lda sequence
  jsr _burst_wait
  bcc _burst_stored
  jmp _burst_fatal
_burst_stored:
  stz aio_command
  sty aio_cursor
  jmp _burst_again
_burst_close:
  jsr _burst_offer
  bcs _burst_leave
  eor #$80
  clc
  adc #31
  sta $2141
  sta sequence
  ldx #60
_burst_close_poll:
  cmp $2141
  beq _burst_closed
  dex
  bne _burst_close_poll
  bra _burst_leave
_burst_closed:
  jsr _burst_clear
  plp
  ldy aio_cursor
  jmp _aio_packet_acknowledged
_burst_fatal:
  jsr _burst_clear
  lda #6
  sta aio_state
  lda #1
  sta error
  plp
  rts
_burst_leave:
  sep #$20
  .ACCU 8
  jsr _burst_clear
  plp
  rts
_burst_clear:
  stz aio_command
  stz aio_watchdog
  stz aio_watchdog+1
  stz aio_yield
  stz aio_pointer_dirty
  lda #1
  sta aio_budget
  ; A timer interrupt held off by the masked burst would run late and, with
  ; the foreground lock set, schedule its successor from the stale slot.
  ; Retire it here and take the next slot from the real beam instead.
  lda $4211
  bpl _burst_irq_ready
  lda $213F
  lda $2137
  lda $213D
  xba
  lda $213D
  and #1
  bne _burst_irq_wrap
  xba
  cmp #189
  bcs _burst_irq_wrap
  clc
  adc #4
  and #$E0
  clc
  adc #32
  cmp #193
  bcc _burst_irq_slot
_burst_irq_wrap:
  rep #$20
  .ACCU 16
  inc.w audio_epoch
  sep #$20
  .ACCU 8
  jsr AsyncWrapSlot
_burst_irq_slot:
  sta irq_scanline
  sta $4209
  stz $420A
_burst_irq_ready:
  rts
; Publish a fresh token and wait for its echo while visible lines remain
; (aio_triples holds the line limit). Carry set: no echo in time.
_burst_offer:
  inc sequence
_burst_offer_wait:
  lda sequence
  sta $2141
  ldx #128
_burst_offer_poll:
  cmp $2141
  beq _burst_offer_echo
  dex
  bne _burst_offer_poll
  jsr _burst_time
  bcc _burst_offer_wait
  rts
_burst_offer_echo:
  clc
  rts
; Carry clear while at least 18 lines remain before aio_triples.
_burst_time:
  jsr _burst_line
  bcs _burst_time_done
  clc
  adc #18
  bcs _burst_time_done
  cmp aio_triples
_burst_time_done:
  rts
; A = current line on the scale of aio_triples; carry set when none remain.
; A limit of 255 means "this VBlank": lines 225..261 (NTSC) or 225..311
; (PAL) are shifted so that the last line of the frame reads 254. Once the
; counter wraps into the next field the visible-line call takes over.
_burst_line:
  lda $213F
  lda $2137
  lda $213D
  xba
  lda $213D
  and #1
  xba
  pha
  lda aio_triples
  cmp #255
  beq _burst_line_blank
  pla
  xba
  lsr a
  xba
  rts
_burst_line_blank:
  pla
  bit $4212
  bmi _burst_line_in_blank
  sec
  rts
_burst_line_in_blank:
  rep #$20
  .ACCU 16
  sec
  sbc #7
  pha
  sep #$20
  .ACCU 8
  lda $213F
  and #$10
  beq _burst_line_ready
  rep #$20
  .ACCU 16
  pla
  sec
  sbc #50
  pha
  sep #$20
  .ACCU 8
_burst_line_ready:
  rep #$20
  .ACCU 16
  pla
  sep #$20
  .ACCU 8
  clc
  rts
; Carry clear once the receiver publishes the value in A.
_burst_wait:
  ldx #255
_burst_wait_poll:
  cmp $2141
  beq _burst_wait_done
  dex
  bne _burst_wait_poll
  sec
  rts
_burst_wait_done:
  clc
  rts
; Next four source bytes; Y advances. vm_address splits the two mappings.
_burst_load:
  cpy vm_address
  bcs _burst_load_b0
  lda [aio_watchdog],y
  bra _burst_load_s0
_burst_load_b0:
  lda [vm_pointer],y
_burst_load_s0:
  sta vm_prefetch0
  iny
  cpy vm_address
  bcs _burst_load_b1
  lda [aio_watchdog],y
  bra _burst_load_s1
_burst_load_b1:
  lda [vm_pointer],y
_burst_load_s1:
  sta vm_prefetch1
  iny
  cpy vm_address
  bcs _burst_load_b2
  lda [aio_watchdog],y
  bra _burst_load_s2
_burst_load_b2:
  lda [vm_pointer],y
_burst_load_s2:
  sta vm_prefetch2
  iny
  cpy vm_address
  bcs _burst_load_b3
  lda [aio_watchdog],y
  bra _burst_load_s3
_burst_load_b3:
  lda [vm_pointer],y
_burst_load_s3:
  sta aio_command
  iny
  rts
AsyncAgain:
  lda aio_budget
  beq +
  dec aio_budget
  beq +
  jmp _aio_step
+:
  rts

; IRQ and foreground serialize the counter latch with irq_lock. Foreground
; calls have no deadline; no port or transfer state changes in this check.
AsyncTimeRemaining:
  lda irq_deadline
  beq _aio_time_available
  lda $213F
  lda $2137
  lda $213D
  pha
  lda $213D
  and #1
  beq +
  pla
  sec
  rts
+:
  pla
  cmp irq_deadline
  bcc _aio_time_available
  sec
  rts
_aio_time_available:
  clc
  rts

; Dictionary comparisons can map both operands before yielding. Give this
; indivisible work three more return lines than an ordinary ACK probe.
AsyncScanTimeRemaining:
  lda irq_deadline
  beq _aio_time_available
  pha
  sec
  sbc #3
  sta irq_deadline
  jsr AsyncTimeRemaining
  php
  lda 2,s
  sta irq_deadline
  plp
  pla
  rts

AsyncCommandToken:
  inc sequence
  bne +
  inc sequence
+:
  lda sequence
  sta $2141
  rts

; Used only for explicit control changes and existing synchronous music
; uploads. Finish the current bounded packet, not the entire queued sample.
AsyncDrainPacket:
  lda aio_state
  cmp #1
  bne +
  stz aio_yield
  jsr AsyncPoll
+:
_aio_drain_wait:
  jsr AsyncBusBusy
  bcc _aio_drain_done
  lda aio_state
  cmp #6
  beq _aio_drain_error
  jsr AsyncPoll
  bra _aio_drain_wait
_aio_drain_done:
  clc
  rts
_aio_drain_error:
  lda #1
  sta error
  sec
  rts

; A cancelled burst packet ends at its last complete burst: only the
; closing token remains. The slot stays partial, as with any cancelled
; packet, and the caller is stopping or replacing the music anyway.
; Cached-effect uploads (owner 1) travel as bursts while a bus song plays:
; only bus songs (mode 128) carry the SPC's burst receiver, and per-triple
; uploads held the port for 18% of Toroko's streamed fight (S2 trace), with
; no music moving meanwhile. They carry no loop patch. Decided per packet;
; a per-triple packet gets no patch position (aio_patch is the burst flag).
AsyncEffectBurstPlan:
  stz aio_patch
  lda aio_blocks
  cmp #3
  bcc _effect_burst_no
  jsr AsyncBusSong
  bcc _effect_burst_no
  lda #$20
  sta aio_patch
  rts
_effect_burst_no:
  rep #$20
  .ACCU 16
  lda #$FFFF
  sta aio_packet_end
  sep #$20
  .ACCU 8
  rts

; Carry set while a bus song is two or more chunks behind (SPC generation
; minus the CPU's). Y changes.
AsyncMusicUrgent:
  jsr AsyncBusSong
  bcc _music_urgent_no
  lda $2140
  and #31
  sec
  sbc music_generation
  and #31
  cmp #2
  rts                     ; carry set when the backlog is 2 or more
_music_urgent_no:
  rts

; First timer slot of the next field: line 32, or line 8 while the music is
; urgent. A permanent line-8 slot cost calm play about 1% (aud20/aud22); PAL
; fields of Toroko's theme still underran without it (aud23). The line-8
; IRQ's next slot is 32, below the IRQ pump's wrap test, so it takes the
; end-of-field deadline. A changes; X is kept; Y changes.
AsyncWrapSlot:
  jsr AsyncMusicUrgent
  lda #32
  bcc +
  lda #8
+:
  rts

; Carry set while a bus song (descriptor mode 128) plays. `mode` itself is
; only 0 or 1 in the game, so it cannot tell bus songs apart. Y changes.
AsyncBusSong:
  lda mode
  beq _bus_song_no
  lda music_desc
  ora music_desc+1
  beq _bus_song_no
  ldy #MUSIC_MODE
  lda (music_desc),y
  cmp #128
  bne _bus_song_no
  sec
  rts
_bus_song_no:
  clc
  rts

AsyncBurstTruncate:
  lda aio_state
  cmp #7
  bne _burst_truncate_done
  rep #$20
  .ACCU 16
  lda aio_cursor
  sta aio_remaining
  sep #$20
  .ACCU 8
_burst_truncate_done:
  rts

AsyncCancel:
  ; Not truncated here: this also cancels C-owned uploads while music keeps
  ; playing, and a music packet cut short would leave its slot stale. The
  ; drain below completes it. Only the song stop sequence truncates.
  ; A query/KON response must be released even if cancellation arrives in
  ; its first queued state. Otherwise the SPC keeps the bus in response mode.
  lda aio_owner
  cmp #7
  bcc _aio_cancel_packet
_aio_cancel_control:
  lda aio_owner
  cmp #7
  bcc _aio_cancel_packet
  lda aio_state
  cmp #5
  beq _aio_cancel_packet
  cmp #6
  beq _aio_cancel_error
  jsr AsyncPoll
  bra _aio_cancel_control
_aio_cancel_packet:
  jsr AsyncBusBusy
  bcc +
  jsr AsyncDrainPacket
  bcs _aio_cancel_error
+:
  stz aio_state
  stz aio_owner
  stz aio_yield
  stz aio_command
  stz aio_preloaded
  rts
_aio_cancel_error:
  jmp _aio_drain_error    ; out of 8-bit branch range of the code above
