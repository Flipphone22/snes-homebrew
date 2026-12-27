; Native-mode NMI, adapted from SNES Celeste. No C calls or imaginary-register
; changes: safe at every interrupted instruction, including 16-bit operations
; and the lighting block moves, which temporarily select a different DBR.
.section .text,"ax",@progbits
.global NMI
NMI:
    rep #$30
    pha
    phx
    phy
    phb
    sep #$20
    lda #0
    pha
    plb
    lda $4210
    rep #$20
    lda frame_count
    inc a
    sta frame_count
    plb
    ply
    plx
    pla
    rti
.global IRQ
IRQ:
    rti

