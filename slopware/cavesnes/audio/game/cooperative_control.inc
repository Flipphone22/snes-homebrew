; Cached KON and busy queries share the acknowledged transfer scheduler.
; Owner7: pointer, two directory words, KON, response release.
; Owner8: busy-mask query, response release.
; No response or cache ownership is published before the final ACK.
.ACCU 8
ControlLoaderCommand:
  lda $02C1
  cmp #3
  beq _loader_command_valid
  cmp #5
  beq _loader_command_valid
  cmp #27
  bne _loader_command_invalid
  stz mode
  stz music_work
  stz music_partial
  stz.w page_work
_loader_command_valid:
  sta command
  rep #$20
  .ACCU 16
  lda $02CC
  sta aio_destination
  sep #$20
  .ACCU 8
  lda #17
  sta aio_owner
  lda command
  jmp ControlQueue
_loader_command_invalid:
  lda #2
  sta error
  rts
ControlDataBlock:
  rep #$20
  .ACCU 16
  lda $02CC
  cmp #$0200
  bcc _loader_block_invalid
  sta aio_destination
  lda $02CA
  beq _loader_block_invalid
  cmp #757
  bcs _loader_block_invalid
  sta aio_remaining
  sta aio_total
  clc
  adc aio_destination
  bcs _loader_block_invalid
  cmp #$FFDF
  bcs _loader_block_invalid
  lda aio_remaining
_loader_block_multiple:
  sec
  sbc #9
  bcc _loader_block_invalid
  bne _loader_block_multiple
  sep #$20
  .ACCU 8
  stz aio_command
  stz aio_yield
  stz aio_patch
  stz aio_cursor
  stz aio_cursor+1
  stz aio_watchdog
  stz aio_watchdog+1
  lda #1
  sta aio_pointer_dirty
  sta aio_state
  lda #16
  sta aio_owner
  rts
_loader_block_invalid:
  sep #$20
  .ACCU 8
  lda #2
  sta error
  rts
ControlPlay:
  rep #$20
  .ACCU 16
  lda $02CC
  sta aio_total
  lda #$0340
  sta aio_destination
  sep #$20
  .ACCU 8
  lda $02CE
  sta aio_patch
  lda #7
  sta aio_owner
  lda #13
  jmp ControlQueue
ControlBusy:
  rep #$20
  .ACCU 16
  lda #APU_SFX_MASK
  sta aio_destination
  sep #$20
  .ACCU 8
  lda #8
  sta aio_owner
  lda #15
  jmp ControlQueue
ControlStopVoice:
  lda $02CE
  sta aio_destination
  and stream_mask
  beq +
  stz stream_active
  stz fx_work
+:
  stz aio_destination+1
  lda #12
  sta aio_owner
  lda #24
  jmp ControlQueue
ControlVolume:
  stz aio_destination
  lda $02C2
  sta aio_destination+1
  lda #13
  sta aio_owner
  lda #5
  jmp ControlQueue
ControlStopMusic:
  ; Only called at an idle port boundary. Existing SFX/ring pins survive.
  stz mode
  stz music_work
  stz music_partial
  stz.w page_work
  stz aio_destination
  stz aio_destination+1
  lda #14
  sta aio_owner
  lda #5                 ; volume0, then selective stop under one port lease
  jmp ControlQueue
ControlStreamBusy:
  jsr ControlBusy
  lda #9
  sta aio_owner
  rts
ControlFinal:
  lda stream_generation
  clc
  adc #4
  sta aio_total
  stz aio_total+1
  rep #$20
  .ACCU 16
  lda #APU_FX_FINAL
  sta aio_destination
  sep #$20
  .ACCU 8
  lda #10
  sta aio_owner
  lda #13
  jmp ControlQueue
ControlDataWord:
  rep #$20
  .ACCU 16
  lda $02CC
  cmp #$0200
  bcs _control_word_ram
  cmp #APU_RESIDENT_FLAG
  beq _control_word_valid
  cmp #$00F1
  beq _control_word_valid
  cmp #$00F2
  beq _control_word_valid
  bra _control_word_invalid
_control_word_ram:
  cmp #$FFDD
  bcc _control_word_valid
_control_word_invalid:
  sep #$20
  .ACCU 8
  lda #2
  sta error
  rts
_control_word_valid:
  sta aio_destination
  lda $02CA
  sta aio_total
  sep #$20
  .ACCU 8
  lda #15
  sta aio_owner
  lda #13
  jmp ControlQueue
ControlQueue:
  sta aio_command
  stz aio_slot
  stz aio_yield
  stz aio_watchdog
  stz aio_watchdog+1
  lda #1
  sta aio_state
  rts
ControlDispatch:
  lda aio_command
  sta $2140
  lda aio_destination
  sta $2142
  lda aio_destination+1
  sta $2143
  jsr AsyncCommandToken
  lda #2
  sta aio_state
  rts
ControlCommandAck:
  lda aio_owner
  cmp #17
  bne +
  sta audio_completion
  stz aio_state
  stz aio_owner
  stz aio_command
  rts
+:
  lda aio_owner
  cmp #15
  bne +
  lda aio_slot
  beq _control_word_pointer
  jmp _control_raw_word
_control_word_pointer:
  inc aio_slot
  jmp _control_word_command
+:
  lda aio_owner
  cmp #14
  bne +
  lda aio_command
  cmp #5
  bne _control_simple_done
  lda #27
  sta aio_command
  jmp ControlDispatch
+:
  lda aio_owner
  cmp #12
  bcc +
_control_simple_done:
  stz aio_state
  stz aio_owner
  stz aio_command
  rts
+:
  cmp #11
  bne +
  jmp StreamStartCommandAck
+:
  cmp #10
  beq _control_final_ack
  cmp #8
  bcc +
  jmp _control_busy_ack
+:
  lda aio_slot
  beq _control_pointer_ack
  cmp #3
  beq _control_kon_ack
  cmp #4
  beq _control_play_done
  ; Command14 acknowledged: send its raw word, then yield for ACK0.
_control_raw_word:
  lda aio_total
  sta $2142
  lda aio_total+1
  sta $2143
  stz sequence
  stz $2141
  lda #8
  sta aio_state
  rts
_control_pointer_ack:
  lda #1
  sta aio_slot
  bra _control_word_command
ControlWordAck:
  lda aio_owner
  cmp #15
  bne +
  sta audio_completion
  stz aio_state
  stz aio_owner
  stz aio_command
  rts
+:
  lda aio_owner
  cmp #11
  bne +
  jmp StreamStartWordAck
+:
  cmp #10
  beq _control_final_done
  inc aio_slot
  lda aio_slot
  cmp #3
  beq _control_kon_command
_control_word_command:
  stz aio_destination
  stz aio_destination+1
  lda #14
  sta aio_command
  jmp ControlDispatch
_control_final_ack:
  lda aio_slot
  beq _control_pointer_ack
  jmp _control_raw_word
_control_final_done:
  lda #2
  sta stream_active
  stz aio_command
  stz aio_state
  stz aio_owner
  rts
_control_kon_command:
  lda aio_patch
  sta aio_destination
  lda #7
  sta aio_destination+1
  lda #23
  sta aio_command
  jmp ControlDispatch
_control_kon_ack:
  lda $2140
  sta aio_blocks
  lda #4
  sta aio_slot
  bra _control_release
_control_play_done:
  lda aio_blocks
  sta error
  bra _control_done
_control_busy_ack:
  lda aio_slot
  bne _control_busy_done
  lda $2140
  sta aio_patch
  inc aio_slot
_control_release:
  stz aio_destination
  stz aio_destination+1
  lda #21
  sta aio_command
  jmp ControlDispatch
_control_busy_done:
  lda aio_patch
  sta $02C4
  lda aio_owner
  cmp #9
  beq _control_stream_done
_control_done:
  stz aio_command
  lda #5
  sta aio_state
  rts
_control_stream_done:
  lda stream_active
  cmp #2
  bne _control_stream_return
  lda aio_patch
  and stream_mask
  bne _control_stream_return
  lda $2142
  pha
  sec
  sbc stream_generation
  clc
  adc stream_boundaries
  sta stream_boundaries
  bcc +
  inc stream_boundaries+1
+:
  pla
  sta stream_generation
  stz stream_active
_control_stream_return:
  stz aio_state
  stz aio_owner
  stz aio_command
  jmp PageService
