; Exact snapshot scatter upload through the hardware IPL protocol.
; Descriptor: count, then (kind, ROM address/fill byte[3], length[2], target[2]).
UploadPacked:
  rep #$20
  .ACCU 16
  lda temporary
  and #255
  sta param
  asl a
  clc
  adc param
  tax
  sep #$20
  .ACCU 8
  lda.w PackedSongTable,x
  sta ipl_desc
  inx
  lda.w PackedSongTable,x
  sta ipl_desc+1
  inx
  lda.w PackedSongTable,x
  sta ipl_desc+2
  ldy #0
  lda [ipl_desc],y
  sta ipl_left
  iny
  lda #$CC
  sta ipl_token
_packed_segment:
  lda [ipl_desc],y
  sta ipl_kind
  iny
  lda [ipl_desc],y
  sta ptr
  sta ipl_fill
  iny
  lda [ipl_desc],y
  sta ptr+1
  iny
  lda [ipl_desc],y
  sta ptr+2
  iny
  rep #$20
  .ACCU 16
  lda [ipl_desc],y
  sta ipl_length
  iny
  iny
  lda [ipl_desc],y
  sta $2142
  iny
  iny
  sep #$20
  .ACCU 8
  phy
  lda #1
  sta $2141
  lda ipl_token
  sta $2140
_packed_segment_ack:
  cmp $2140
  bne _packed_segment_ack
  ldy #0
_packed_byte:
  lda ipl_kind
  beq _packed_literal
  lda ipl_fill
  bra _packed_byte_ready
_packed_literal:
  lda [ptr],y
_packed_byte_ready:
  sta $2141
  tya
  sta $2140
_packed_byte_ack:
  cmp $2140
  bne _packed_byte_ack
  iny
  cpy ipl_length
  bne _packed_byte
  tya
  inc a
  bne _packed_token_ready
  inc a
_packed_token_ready:
  sta ipl_token
  ply
  dec ipl_left
  bne _packed_segment
  stz $2141
  stz $2142
  lda #4
  sta $2143
  lda ipl_token
  sta $2140
_packed_execute_ack:
  cmp $2140
  bne _packed_execute_ack
  stz $2140
  rts
