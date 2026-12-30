.ACCU 8
; Ring zero never changes. The other slots count as empty until refilled.
InvalidatePianoCache:
  ldx #3
  lda #0
-:
  sta music_cache,x
  inx
  cpx #12
  bcc -
  stz music_work
  stz music_partial
  lda #255
  sta music_trigger
  rts

; MusicFill has already derived ptr, the cache index and changed block range.
QueueMusicPacket:
  stz aio_patch
  rep #$20
  .ACCU 16
  jsr MusicPlanPacket
  sta temporary
  sep #$20
  .ACCU 8
  sta aio_slot
  rep #$20
  .ACCU 16
  asl a
  asl a
  asl a
  clc
  adc temporary
  sta aio_remaining
  sta aio_total
  lda ptr
  clc
  adc music_offset
  sta aio_source
  sep #$20
  .ACCU 8
  lda ptr+2
  adc #0
  sta aio_source+2
  jsr MusicDestination
  rep #$20
  .ACCU 16
  lda param
  clc
  adc music_offset
  cmp aio_destination
  beq +
  sta aio_destination
  sep #$20
  .ACCU 8
  lda #1
  sta aio_pointer_dirty
  bra _music_queue_ready
+:
  sep #$20
  .ACCU 8
_music_queue_ready:
  stz aio_command
  stz aio_yield
  stz aio_watchdog
  stz aio_watchdog+1
  lda #5
  sta aio_owner
  lda #1
  sta aio_state
  rts

MusicPacketCommit:
  rep #$20
  .ACCU 16
  lda aio_slot
  and #255
  sta temporary
  lda aio_patch
  bit #$0040
  beq +
  lda music_resident_table
  sec
  sbc temporary
  sta music_resident_table
+:
  lda music_run_blocks
  sec
  sbc temporary
  sta music_run_blocks
  lda music_offset
  clc
  adc aio_total
  sta music_offset
  lda music_run_blocks
  sep #$20
  .ACCU 8
  stz aio_state
  stz aio_owner
  beq _music_packet_done
  rts
_music_packet_done:
  stz music_partial
  stz $02BA
  rep #$20
  .ACCU 16
  lda music_previous
  sta ptr
  sep #$20
  .ACCU 8
  lda music_previous+2
  sta ptr+2
  jsr _music_cache_commit
  lda music_work
  cmp #1
  bne +
  jmp _music_prefill_ok
+:
  jmp _music_refill_ok

FXPacketCommit:
  rep #$20
  .ACCU 16
  lda fx_work_offset
  clc
  adc aio_total
  sta fx_work_offset
  lda fx_work_left
  sec
  sbc aio_total
  sta fx_work_left
  sep #$20
  .ACCU 8
  stz aio_state
  stz aio_owner
  beq +
  rts
+:
  jmp FXPieceCommit
