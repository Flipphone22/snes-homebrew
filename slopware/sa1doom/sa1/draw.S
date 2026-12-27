// A column for the SNES to draw, see segs.S.
#define LIST_N    0x0003d2
#define LIST_DONE 0x0003d4
#define LIST_P    0x0003d6
#define LIST_END  0x000116
#define frac <0xf0
#define step <0xf2
#define rows <0xf4

// void sa1_column(uint16_t frac, uint16_t step, uint16_t count, const uint8_t* source,
//   const uint8_t* colormap, uint16_t to): the lowest pixel first, step from there upwards; to is
// where it goes in bank $41. With no texels it is a shadow's column, for the SNES to darken, from
// the top down.
.section .text.sa1_column,"0x20000006",@progbits
.globl sa1_column
sa1_column:
  sta frac
  stx step
  tya
  xba
  sta rows
  lda >LIST_P
  bit #mos16(255)       // another quarter of the list: are its 64 entries free?
  bne 2f
1:
  lda >LIST_DONE        // the SNES may be writing it
  cmp >LIST_DONE
  bne 1b
  sbc >LIST_N           // the carry is set
  cmp #mos16(65536-192)
  bcs 3f
  cmp #mos16(0)         // none left at all
  bne 1b
3:
  lda >LIST_P
  cmp >LIST_END
  bne 2f
  clc
  adc #mos16(256*12)
2:
  sec
  sbc #mos16(12)
  tax
  sta >LIST_P
  lda <__rc4
  and #mos16(255)
  ora rows
  sta >0x41000a, x
  lda <__rc2
  sta >0x410008, x
  lda step
  sta >0x410006, x
  lda frac
  sta >0x410004, x
  lda <__rc6
  sta >0x410002, x
  lda <__rc10
  sta >0x410000, x
  lda >LIST_N
  inc
  sta >LIST_N
  rtl
