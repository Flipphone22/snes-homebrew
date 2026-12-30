; Pattern data is copied into the inactive slot in bounded shared-bus jobs.
; These seven bytes are in the existing $0200..$0308 audio reservation.
.ENUM $0300
page_offset DSB 2
page_total DSB 2
page_work DSB 1          ; 0 idle,1 copy,2 pointer,3 publish,4 stop on failure
page_turn DSB 1
page_fault DSB 1
.ENDE
.ACCU 8
PageService:
  lda.w song_phase
  beq +
  rts
+:
  lda aio_state
  beq +
  rts
+:
  ; Start a due SFX refill before a page lease.
  lda stream_active
  cmp #1
  bne _page_priority_ready
  lda $2142
  sec
  sbc stream_generation
  cmp #1
  bcc _page_priority_ready
  jmp StreamService
_page_priority_ready:
  lda.w page_work
  beq _page_scan
  jmp PageWorkService
_page_scan:
  lda page_desc
  ora page_desc+1
  beq _page_idle
  lda mode
  beq _page_idle
  lda $2143
  cmp page_order
  bne _page_changed
_page_idle:
  rts
_page_changed:
  cmp #200
  bcc +
  jmp PageFailure
+:
  sta page_order
  rep #$20
  .ACCU 16
  and #255
  clc
  adc #8
  tay
  sep #$20
  .ACCU 8
  lda [page_desc],y
  sta page_current
  cmp page_zero
  beq _page_current_zero
  cmp page_one
  beq _page_current_one
  jmp PageFailure
_page_current_zero:
  lda #1
  bra _page_target_ready
_page_current_one:
  lda #0
_page_target_ready:
  sta page_target
  lda page_order
  rep #$20
  .ACCU 16
  and #255
  clc
  adc #208
  tay
  sep #$20
  .ACCU 8
  lda [page_desc],y
  rep #$20
  .ACCU 16
  and #255
  clc
  adc #8
  tay
  sep #$20
  .ACCU 8
  lda [page_desc],y
  cmp page_zero
  beq _page_idle
  cmp page_one
  beq _page_idle
  sta page_next
  jsr PageRecord
  iny
  iny
  iny
  rep #$20
  .ACCU 16
  lda [page_desc],y
  sta.w page_total
  stz.w page_offset
  sep #$20
  .ACCU 8
  lda page_target
  rep #$20
  .ACCU 16
  and #255
  asl a
  tay
  lda [page_desc],y
  sta page_destination
  sep #$20
  .ACCU 8
  lda #1
  sta.w page_work
  stz.w page_turn
  jmp PageQueueCopy

PageWorkService:
  lda.w page_work
  cmp #4
  beq _page_stop_job
  lda $2143
  cmp page_order
  beq +
  jmp PageFailure
+:
  ; Give music/SFX one scheduling opportunity between page packets.
  lda.w page_turn
  beq +
  stz.w page_turn
  rts
+:
  lda.w page_work
  cmp #1
  beq PageQueueCopy
  cmp #2
  beq _page_pointer_job
  rep #$20
  .ACCU 16
  lda page_destination
  sta aio_destination
  sep #$20
  .ACCU 8
  lda #19
  jmp PageQueueCommand
_page_pointer_job:
  rep #$20
  .ACCU 16
  lda page_next
  and #255
  clc
  adc #$1EE8
  sta aio_destination
  sep #$20
  .ACCU 8
  lda #13
  jmp PageQueueCommand
_page_stop_job:
  stz aio_destination
  stz aio_destination+1
  lda #4
  jmp PageQueueCommand

PageRecord:
  rep #$20
  .ACCU 16
  lda page_next
  and #255
  sta temporary
  asl a
  asl a
  clc
  adc temporary
  clc
  adc #408
  tay
  sep #$20
  .ACCU 8
  rts

PageQueueCopy:
  jsr PageRecord
  rep #$20
  .ACCU 16
  lda [page_desc],y
  clc
  adc.w page_offset
  sta aio_source
  sep #$20
  .ACCU 8
  iny
  iny
  lda [page_desc],y
  adc #0
  sta aio_source+2
  rep #$20
  .ACCU 16
  lda.w page_total
  sec
  sbc.w page_offset
  cmp #127
  bcc +
  lda #126
+:
  sta aio_remaining
  sta aio_total
  lda page_destination
  clc
  adc.w page_offset
  sta aio_destination
  sep #$20
  .ACCU 8
  stz aio_command
  bra PageQueueReady

PageQueueCommand:
  sta aio_command
  stz aio_remaining
  stz aio_remaining+1
PageQueueReady:
  stz aio_patch
  stz aio_yield
  stz aio_watchdog
  stz aio_watchdog+1
  lda #1
  sta aio_pointer_dirty
  sta aio_state
  lda #6
  sta aio_owner
  rts

PagePacketCommit:
  stz aio_state
  stz aio_owner
  lda #1
  sta.w page_turn
  lda.w page_work
  cmp #1
  beq _page_copy_committed
  cmp #2
  beq _page_pointer_committed
  cmp #3
  beq _page_publish_committed
  stz.w page_work
  rts
; Pointer13 and publish19 are one port lease: no other job may change the
; SPC write pointer between their acknowledgements.
PagePointerReady:
  lda page_destination
  sta $2142
  lda page_destination+1
  sta $2143
  lda #19
  sta aio_command
  sta $2140
  jsr AsyncCommandToken
  lda #3
  sta.w page_work
  lda #2
  sta aio_state
  rts
_page_copy_committed:
  rep #$20
  .ACCU 16
  lda.w page_offset
  clc
  adc aio_total
  sta.w page_offset
  cmp.w page_total
  sep #$20
  .ACCU 8
  bne +
  lda #2
  sta.w page_work
+:
  rts
_page_pointer_committed:
  lda #3
  sta.w page_work
  rts
_page_publish_committed:
  lda page_target
  beq _page_publish_zero
  lda page_next
  sta page_one
  bra _page_published
_page_publish_zero:
  lda page_next
  sta page_zero
_page_published:
  stz.w page_work
  lda $2143
  cmp page_order
  beq +
  jmp PageFailure
+:
  rts
PageFailure:
  lda #14
  sta error
  sta.w page_fault
  stz mode
  lda #4
  sta.w page_work
  jmp _page_stop_job
