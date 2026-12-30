; Publish a preloaded SFX ring without blocking on any SPC acknowledgement.
; The directory, final generation, mask and KON form one uninterrupted lease.
.ACCU 8
ControlStreamStart:
  rep #$20
  .ACCU 16
  lda fx_ring_base
  sta aio_total
  lda #$0340
  sta aio_destination
  sep #$20
  .ACCU 8
  lda stream_mask
  sta $02CE
  lda #11
  sta aio_owner
  lda #13
  jmp ControlQueue
StreamStartCommandAck:
  lda aio_slot
  beq _start_pointer_ack
  cmp #3
  beq _start_pointer_ack
  cmp #5
  beq _start_pointer_ack
  cmp #7
  beq _start_kon_ack
  cmp #8
  beq _start_release_ack
  jmp _control_raw_word
_start_pointer_ack:
  inc aio_slot
  jmp _control_word_command
_start_kon_ack:
  lda $2140
  sta aio_blocks
  lda #8
  sta aio_slot
  jmp _control_release
_start_release_ack:
  lda aio_blocks
  beq +
  sta error
  bra _start_done
+:
  lda stream_final
  beq +
  lda #1
+:
  inc a
  sta stream_active
  lda #255
  sta loaded_fx
_start_done:
  stz aio_command
  lda #5
  sta aio_state
  rts
StreamStartWordAck:
  lda aio_slot
  cmp #1
  beq _start_loop_word
  cmp #2
  beq _start_final_pointer
  cmp #4
  beq _start_mask_pointer
  ; Mask/generation word acknowledged; finally start the voice.
  lda #7
  sta aio_slot
  lda stream_mask
  sta aio_destination
  lda #7
  sta aio_destination+1
  lda #23
  sta aio_command
  jmp ControlDispatch
_start_loop_word:
  inc aio_slot
  rep #$20
  .ACCU 16
  lda fx_ring_base
  clc
  adc fx_half_bytes
  sta aio_total
  sep #$20
  .ACCU 8
  jmp _control_word_command
_start_final_pointer:
  lda #3
  sta aio_slot
  lda stream_final
  sta aio_total
  stz aio_total+1
  rep #$20
  .ACCU 16
  lda #APU_FX_FINAL
  bra _start_pointer
.ACCU 8
_start_mask_pointer:
  lda #5
  sta aio_slot
  lda stream_mask
  sta aio_total
  lda stream_generation
  sta aio_total+1
  rep #$20
  .ACCU 16
  lda #APU_FX_MASK
_start_pointer:
  sta aio_destination
  sep #$20
  .ACCU 8
  lda #13
  sta aio_command
  jmp ControlDispatch
