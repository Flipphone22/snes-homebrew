// memcpy, memmove and memset with MVN and MVP, which want the banks in the instruction: it is
// put together at $DC in the direct page. Pointers: __rc2-5 to, __rc6-9 from. RAM objects do not
// cross banks, what is in the WAD may.
#define op  <0xdc
#define opd <0xdd
#define ops <0xde
#define ret <0xdf
#define CALL jsl 0x0000dc

.macro FN name
.section .text.\name,"0x20000006",@progbits
.globl \name
\name:
.endm

// opcode, to, from, rtl
.macro PREPARE opcode
  sep #32
  lda #\opcode
  sta op
  lda <__rc4
  sta opd
  lda <__rc8
  sta ops
  lda #107
  sta ret
  rep #32
.endm

FN memmove
  pha
  lda <__rc4
  eor <__rc8
  and #mos16(255)
  bne 1f                // other banks, or
  lda <__rc6
  cmp <__rc2
  bcc 2f                // towards lower addresses: forwards
1:
  pla
  jmp >memcpy
2:
  pla
  cmp #mos16(0)
  beq 3f
  phb
  dec
  pha
  PREPARE 68
  lda 1, s
  clc
  adc <__rc2
  tay
  lda 1, s
  clc
  adc <__rc6
  tax
  pla
  CALL
  plb
3:
  rtl

FN memcpy                // the length in A, less than 64 KB
  cmp #mos16(0)
  beq 3f
  phb
  dec
  pha
  clc
  adc <__rc6
  bcs 4f
  PREPARE 84
  ldx <__rc6
  ldy <__rc2
  pla
  CALL
  plb
3:
  rtl
4:                      // across the bank's end: byte by byte
  pla
  tax
  ldy #mos16(0)
  sep #32
5:
  lda [<__rc6], y
  sta [<__rc2], y
  iny
  dex
  bpl 5b
  rep #32
  plb
  rtl

FN memset                // the byte in A, the length in X
  cpx #mos16(0)
  beq 3f
  sep #32
  sta [<__rc2]
  rep #32
  dex
  beq 3f
  phb
  sep #32               // each byte from the one before
  lda #84
  sta op
  lda <__rc4
  sta opd
  sta ops
  lda #107
  sta ret
  rep #32
  txa
  dec
  ldx <__rc2
  txy
  iny
  CALL
  plb
3:
  rtl
