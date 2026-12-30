; EXPERIMENTAL, EXCLUDED FROM THE BUILD: missed refill deadlines in the
; controller test. Retained as a reproducer; the runtime uses StreamService.
; Cooperative refill producer. The byte pump owns port handshakes; tracker
; service can interleave only at complete BRR-packet boundaries.
.ACCU 8
StreamService:
  lda aio_enabled
  beq _async_stream_legacy
  jmp AsyncStreamService
_async_stream_legacy:
  jmp StreamServiceLegacy

AsyncStreamService:
  lda stream_active
  cmp #1
  beq _async_stream_running
  jmp StreamServiceLegacy
_async_stream_running:
  lda aio_state
  beq _async_stream_check
  cmp #5
  bne _async_stream_return
  lda aio_owner
  cmp #3
  bne _async_stream_return
  jmp AsyncStreamCommit
_async_stream_check:
  jsr StreamReadGeneration
  sec
  sbc stream_generation
  beq _async_stream_return
  cmp #3
  bcc +
  sta $02B7
  lda stream_generation
  sta $02B8
  lda #4
  sta $02B6
  jmp AsyncStreamUnderrun
+:
  inc stream_generation
  inc stream_boundaries
  bne +
  inc stream_boundaries+1
+:
  jsr StreamDestination
  rep #$20
  .ACCU 16
  lda stream_destination
  sta aio_destination
  lda fx_ptr
  sta aio_source
  lda stream_remaining
  cmp fx_half_bytes
  bcc _async_stream_last
  beq _async_stream_last
  lda fx_half_bytes
  sta aio_remaining
  sta aio_total
  sep #$20
  .ACCU 8
  lda #1
  sta aio_patch
  stz stream_final
  bra _async_stream_publish
_async_stream_last:
  sta aio_remaining
  sta aio_total
  sep #$20
  .ACCU 8
  stz aio_patch
  lda #1
  sta stream_final
_async_stream_publish:
  lda fx_ptr+2
  sta aio_source+2
  stz aio_command
  stz aio_yield
  stz aio_watchdog
  stz aio_watchdog+1
  lda #1
  sta aio_pointer_dirty
  lda #3
  sta aio_owner
  lda #1
  sta aio_state
_async_stream_return:
  rts

AsyncStreamCommit:
  rep #$20
  .ACCU 16
  lda aio_source
  sta fx_ptr
  lda stream_remaining
  sec
  sbc aio_total
  sta stream_remaining
  sep #$20
  .ACCU 8
  lda aio_source+2
  sta fx_ptr+2
  lda stream_half
  inc a
  and #3
  sta stream_half
  stz aio_state
  stz aio_owner
  jsr StreamReadGeneration
  sec
  sbc stream_generation
  cmp #3
  bcc +
  sta $02B7
  lda stream_generation
  sta $02B8
  lda #5
  sta $02B6
  jmp AsyncStreamUnderrun
+:
  lda stream_final
  beq _async_stream_return
  lda #APU_FX_FINAL&255
  sta param
  lda #APU_FX_FINAL>>8
  sta param+1
  jsr Pointer
  lda stream_generation
  clc
  adc #4
  sta param
  stz param+1
  jsr WriteWord
  lda #2
  sta stream_active
  rts

AsyncStreamUnderrun:
  jsr StreamUnderrun
  lda #6
  sta aio_state
  rts
