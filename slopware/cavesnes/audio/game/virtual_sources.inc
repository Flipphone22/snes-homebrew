; Experimental source dictionary. CPU-only: original SPC bytes/tokens remain.
; These eight bytes were unused diagnostics, inside the owned audio block.
; The foreground/IRQ lease serializes them. No C, SDK math, or PPU access.
.ENUM $00B2
vm_pointer DSB 3
vm_bank DSB 1
.ENDE
.ENUM $00BC
vm_end DSB 2
vm_address DSB 2
.ENDE
.DEFINE vm_prefetch0 aio_packet_end
.DEFINE vm_prefetch1 aio_packet_end+1
.DEFINE vm_prefetch2 aio_reserved
.ACCU 8
.INDEX 16

VMMapAIO:
  phx
  rep #$20
  .ACCU 16
  lda temporary
  pha
  tya
  sta temporary
  clc
  adc aio_source
  sta vm_address
  sep #$20
  .ACCU 8
  lda aio_source+2
  adc #0
  sta vm_bank
  jmp VMMapAddress
VMMapPtr:
  phx
  rep #$20
  .ACCU 16
  lda temporary
  pha
  tya
  sta temporary
  clc
  adc ptr
  sta vm_address
  sep #$20
  .ACCU 8
  lda ptr+2
  adc #0
  sta vm_bank
  jmp VMMapAddress
VMMapPrevious:
  phx
  rep #$20
  .ACCU 16
  lda temporary
  pha
  tya
  sta temporary
  clc
  adc music_previous
  sta vm_address
  sep #$20
  .ACCU 8
  lda music_previous+2
  adc #0
  sta vm_bank
VMMapAddress:
  lda vm_bank
  and #$C0
  cmp #$80
  beq VMMapMain
  lda vm_bank
  and #$F0
  cmp #$10
  beq VMMapBonus
  jmp VMMapRaw
VMMapMain:
  rep #$20
  .ACCU 16
  lda vm_address
  and #127
  pha
  lda vm_address
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  sta vm_address
  lda vm_bank
  and #$003F
  xba
  asl a
  ora vm_address
  tax
  bra VMMapLookup
VMMapBonus:
  rep #$20
  .ACCU 16
  lda vm_address
  and #127
  pha
  lda vm_address
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  sta vm_address
  lda vm_bank
  and #$000F
  xba
  asl a
  ora vm_address
  ora #$8000
  tax
VMMapLookup:
  sep #$20
  .ACCU 8
  lda.l AUDIO_SOURCE_MAP_LOW,x
  sta vm_pointer
  lda.l AUDIO_SOURCE_MAP_HIGH,x
  sta vm_pointer+1
  lda.l AUDIO_SOURCE_MAP_BANK,x
  sta vm_pointer+2
  rep #$20
  .ACCU 16
  pla
  sta vm_address
  lda temporary
  clc
  adc #128
  sec
  sbc vm_address
  sta vm_end
  lda vm_pointer
  clc
  adc vm_address
  sta vm_pointer
  sep #$20
  .ACCU 8
  lda vm_pointer+2
  adc #0
  sta vm_pointer+2
  rep #$20
  .ACCU 16
  lda vm_pointer
  sec
  sbc temporary
  sta vm_pointer
  sep #$20
  .ACCU 8
  lda vm_pointer+2
  sbc #0
  sta vm_pointer+2
  bra VMMapReturn
VMMapRaw:
  rep #$20
  .ACCU 16
  lda vm_address
  sec
  sbc temporary
  sta vm_pointer
  sep #$20
  .ACCU 8
  lda vm_bank
  sbc #0
  sta vm_pointer+2
  rep #$20
  .ACCU 16
  lda #$FFFF
  sta vm_end
VMMapReturn:
  rep #$20
  .ACCU 16
  pla
  sta temporary
  plx
  sep #$20
  .ACCU 8
  rts

VMReadPtr8:
  php
  jsr VMMapPtr
  lda [vm_pointer],y
  plp
  ora #0
  rts
VMReadPrevious8:
  php
  jsr VMMapPrevious
  lda [vm_pointer],y
  plp
  ora #0
  rts
VMReadPtr16:
  sep #$20
  .ACCU 8
  jsr VMReadPtr8
  pha
  iny
  jsr VMReadPtr8
  sta vm_prefetch1
  dey
  pla
  sta vm_prefetch0
  rep #$20
  .ACCU 16
  lda vm_prefetch0
  rts
VMReadPrevious16:
  sep #$20
  .ACCU 8
  jsr VMReadPrevious8
  pha
  iny
  jsr VMReadPrevious8
  sta vm_prefetch1
  dey
  pla
  sta vm_prefetch0
  rep #$20
  .ACCU 16
  lda vm_prefetch0
  rts
VMCompareWord:
  jsr VMReadPtr16
  pha
  jsr VMReadPrevious16
  sta vm_prefetch0
  pla
  cmp vm_prefetch0
  rts
.ACCU 8
VMCompareByte:
  jsr VMReadPtr8
  pha
  jsr VMReadPrevious8
  sta vm_prefetch2
  pla
  cmp vm_prefetch2
  rts

VMPrefetchPtr:
  rep #$20
  .ACCU 16
  tya
  clc
  adc #2
  cmp vm_end
  sep #$20
  .ACCU 8
  bcs VMPrefetchPtrSlow
VMPrefetchFast:
  lda [vm_pointer],y
  sta vm_prefetch0
  iny
  lda [vm_pointer],y
  sta vm_prefetch1
  iny
  lda [vm_pointer],y
  sta vm_prefetch2
  dey
  dey
  rts
VMPrefetchPtrSlow:
  cpy vm_end
  bcc +
  jsr VMMapPtr
+:
  lda [vm_pointer],y
  sta vm_prefetch0
  iny
  cpy vm_end
  bcc +
  jsr VMMapPtr
+:
  lda [vm_pointer],y
  sta vm_prefetch1
  iny
  cpy vm_end
  bcc +
  jsr VMMapPtr
+:
  lda [vm_pointer],y
  sta vm_prefetch2
  dey
  dey
  rts
