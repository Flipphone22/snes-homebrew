; Exact C0/zero BRR runs. The descriptor shares otherwise unused high bits
; of the existing delta record: length9, suffix1, trailing-literal-block1.
; No sample RAM staging or CPU-side byte scan is required.
.ACCU 16
MusicPlanPacket:
  lda music_resident_table
  and #$01FF
  beq _zero_literal
  sta temporary
  lda music_resident_table
  and #$0200
  beq _zero_fill
  lda music_run_blocks
  sec
  sbc temporary
  tax
  lda music_resident_table
  and #$0400
  beq +
  dex
+:
  txa
  bne _burst_plan
_zero_fill:
  sep #$20
  .ACCU 8
  lda #$40
  sta aio_patch
  rep #$20
  .ACCU 16
  lda temporary
  bra _zero_limit
_zero_literal:
  lda music_run_blocks
_burst_plan:
  ; Literal runs of three or more blocks of a bus song (mode 128) travel
  ; as bursts (command 28 with port3 set); the receiver exists only in
  ; those songs' images. One or two blocks, and every other streamed
  ; song, keep the acknowledged triple protocol.
  cmp #3
  bcc _zero_limit
  pha
  sep #$20
  .ACCU 8
  ldy #MUSIC_MODE
  lda (music_desc),y
  cmp #128
  bne _burst_plan_triples
  lda #$20
  sta aio_patch
  rep #$20
  .ACCU 16
  pla
  ; One burst packet can carry a whole run: fewer commands and closes.
  cmp #256
  bcc _burst_plan_done
  lda #255
_burst_plan_done:
  rts
_burst_plan_triples:
  rep #$20
  .ACCU 16
  pla
_zero_limit:
  cmp #85
  bcc +
  lda #84
+:
  rts
.ACCU 8
MusicFillAck:
  rep #$20
  .ACCU 16
  lda aio_destination
  clc
  adc aio_total
  sta aio_destination
  sep #$20
  .ACCU 8
  lda #5
  sta aio_state
  jmp AsyncAgain
