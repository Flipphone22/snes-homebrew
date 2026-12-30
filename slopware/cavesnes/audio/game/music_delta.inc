; Binary search immutable, independently reconstructed BRR replacement ranges.
; music_resident_table plus its adjacent count byte form a temporary far pointer.
; Scratch belongs to MusicFill; neither lookup nor fallback waits for a port.
MusicDeltaRange:
  lda music_partial
  bmi _delta_search       ; retain binary-search bounds across a time yield
  ldy #MUSIC_MODE
  lda (music_desc),y
  cmp #128
  beq +
  sec
  rts
+:
  rep #$20
  .ACCU 16
  lda #$8002
  sta music_resident_table
  stz music_run_start
  lda.l $6F8000
  sta music_run_end
  sep #$20
  .ACCU 8
  lda #$6F
  sta music_resident_table+2
_delta_search:
  jsr AsyncTimeRemaining
  bcc +
  jmp _delta_yield
+:
  rep #$20
  .ACCU 16
  lda music_run_start
  cmp music_run_end
  bcc +
  jmp _delta_miss
+:
  clc
  adc music_run_end
  lsr a
  sta music_offset
  asl a
  sta temporary
  asl a
  asl a
  clc
  adc temporary
  sta temporary
  clc
  adc #2
  tay
  sep #$20
  .ACCU 8
  lda [music_resident_table],y
  cmp ptr+2
  beq _delta_current_word
  bcc _delta_lower_byte
  jmp _delta_upper_byte
_delta_current_word:
  ldy temporary
  rep #$20
  .ACCU 16
  lda [music_resident_table],y
  cmp ptr
  beq _delta_previous_bank
  bcc _delta_lower
  jmp _delta_upper
_delta_previous_bank:
  lda temporary
  clc
  adc #5
  tay
  sep #$20
  .ACCU 8
  lda [music_resident_table],y
  cmp music_previous+2
  beq _delta_previous_word
  bcc _delta_lower_byte
  bra _delta_upper_byte
_delta_previous_word:
  rep #$20
  .ACCU 16
  lda temporary
  clc
  adc #3
  tay
  lda [music_resident_table],y
  cmp music_previous
  beq _delta_found
  bcc _delta_lower
  bra _delta_upper
_delta_lower_byte:
  rep #$20
  .ACCU 16
_delta_lower:
  lda music_offset
  inc a
  sta music_run_start
  sep #$20
  .ACCU 8
  jmp _delta_search
_delta_upper_byte:
  rep #$20
  .ACCU 16
_delta_upper:
  lda music_offset
  sta music_run_end
  sep #$20
  .ACCU 8
  jmp _delta_search
_delta_found:
  rep #$20
  .ACCU 16
  lda temporary
  clc
  adc #6
  tay
  lda [music_resident_table],y
  sta music_run_start
  iny
  iny
  lda [music_resident_table],y
  sta music_run_blocks
  ; The source pointer is dead after these two reads. Reuse its low word
  ; for the exact zero-run descriptor; timed searches retain the pointer.
  lda music_run_start
  xba
  and #$00F0
  lsr a
  lsr a
  lsr a
  lsr a
  sta temporary
  lda music_run_blocks
  and #$FE00
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  ora temporary
  sta music_resident_table
  lda music_run_start
  and #$0FFF
  sta music_run_start
  lda music_run_blocks
  and #$01FF
  sta music_run_blocks
  asl a
  asl a
  asl a
  clc
  adc music_run_blocks
  clc
  adc music_run_start
  sta music_run_end
  sep #$20
  .ACCU 8
  stz music_partial
  clc
  rts
_delta_miss:
  sep #$20
  .ACCU 8
  stz music_partial
  stz music_resident_table
  stz music_resident_table+1
  sec
  rts
_delta_yield:
  lda #128
  sta music_partial
  sec
  rts
