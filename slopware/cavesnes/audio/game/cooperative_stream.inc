; Resumable SFX ring fill through the shared ACK pump, at most 84 BRR blocks
; per queued packet. Slot completion/final arming waits for every byte.
.ENUM $00F8
fx_work_left DSB 2
fx_work_size DSB 2
fx_work_offset DSB 2
fx_work_final DSB 1
fx_work DSB 1
.ENDE
.ACCU 8
StreamService:
  lda aio_state
  beq +
  rts
+:
  lda stream_active
  cmp #1
  beq _fx_piece_running
  jmp StreamServiceLegacy
_fx_piece_running:
  lda fx_work
  beq _fx_piece_queue
  jmp FXFillPiece
_fx_piece_queue:
  lda $2142
  sec
  sbc stream_generation
  bne +
  rts
+:
  cmp #3
  bcc +
  lda #1
  sta $02B6
  jmp StreamUnderrun
+:
  inc stream_generation
  inc stream_boundaries
  bne +
  inc stream_boundaries+1
+:
  stz fx_work_offset
  stz fx_work_offset+1
  stz fx_work_final
  rep #$20
  .ACCU 16
  lda stream_remaining
  cmp fx_half_bytes
  bcc _fx_piece_last
  beq _fx_piece_last
  lda fx_half_bytes
  bra _fx_piece_size
_fx_piece_last:
  sep #$20
  .ACCU 8
  inc fx_work_final
  rep #$20
  .ACCU 16
  lda stream_remaining
_fx_piece_size:
  sta fx_work_left
  sta fx_work_size
  sec
  sbc #9
  sta stream_patch_at
  sep #$20
  .ACCU 8
  lda #1
  sta fx_work
FXFillPiece:
  lda $2142
  sec
  sbc stream_generation
  cmp #3
  bcc +
  lda #2
  sta $02B6
  jmp StreamUnderrun
+:
  ; Packet size and kind. Burst ($20, the music packets' sender and the
  ; SPC's free-running receiver) for whole packets and for all but the last
  ; block of a piece; that block alone, per triple, when it needs the loop
  ; patch (not the final piece). A triple per handshake starved the ring
  ; in busy rooms: a quarter of 1008 bytes is 336 handshakes.
  ; Only while a bus song plays. The burst receiver lies in the echo page and
  ; exists only in those songs; anywhere else the SPC refuses the command and
  ; the packet never ends (Running Hell lost its piano, its patterns and all
  ; effects that way). The other songs take the scanline stream.
  stz aio_patch
  jsr AsyncBusSong
  bcs _fx_burst_plan
  ; Per triple, as before: the loop patch on a non-final piece's last packet.
  rep #$20
  .ACCU 16
  lda fx_work_left
  cmp #757
  bcc +
  lda #756
  bra _fx_size_ready
+:
  sep #$20
  .ACCU 8
  lda fx_work_final
  bne _fx_whole_last
  inc aio_patch
  bra _fx_whole_last
_fx_burst_plan:
  lda #$20
  sta aio_patch
  rep #$20
  .ACCU 16
  lda fx_work_left
  cmp #757
  bcc +
  lda #756
  bra _fx_size_ready
+:
  sep #$20
  .ACCU 8
  lda fx_work_final
  bne _fx_whole_last      ; final piece: no patch, all burst
  rep #$20
  .ACCU 16
  lda fx_work_left
  cmp #10
  bcc _fx_patch_tail
  sbc #9                  ; carry set: all but the patched block
  bra _fx_size_ready
_fx_patch_tail:
  sep #$20
  .ACCU 8
  lda #1                  ; the patched block alone, per triple
  sta aio_patch
_fx_whole_last:
  rep #$20
  .ACCU 16
  lda fx_work_left
_fx_size_ready:
  sta aio_remaining
  sta aio_total
  lda fx_ptr
  clc
  adc fx_work_offset
  sta aio_source
  sep #$20
  .ACCU 8
  lda fx_ptr+2
  adc #0
  sta aio_source+2
  jsr StreamDestination
  rep #$20
  .ACCU 16
  lda param
  clc
  adc fx_work_offset
  cmp aio_destination
  beq +
  sta aio_destination
  sep #$20
  .ACCU 8
  lda #1
  sta aio_pointer_dirty
  bra _fx_packet_ready
+:
  sep #$20
  .ACCU 8
_fx_packet_ready:
  stz aio_command
  stz aio_yield
  stz aio_watchdog
  stz aio_watchdog+1
  lda #3
  sta aio_owner
  lda #1
  sta aio_state
  clc
  rts
FXPieceCommit:
  rep #$20
  .ACCU 16
  lda fx_ptr
  clc
  adc fx_work_size
  sta fx_ptr
  sep #$20
  .ACCU 8
  bcc +
  inc fx_ptr+2
+:
  rep #$20
  .ACCU 16
  lda stream_remaining
  sec
  sbc fx_work_size
  sta stream_remaining
  sep #$20
  .ACCU 8
  stz fx_work
  lda stream_half
  inc a
  and #3
  sta stream_half
  lda $2142
  sec
  sbc stream_generation
  cmp #3
  bcc +
  lda #3
  sta $02B6
  jmp StreamUnderrun
+:
  lda fx_work_final
  bne +
  clc
  rts
+:
  jmp ControlFinal
