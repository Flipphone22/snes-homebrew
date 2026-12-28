; The frame interrupt starts here (see supervision.c). It may come again
; before the last one has finished; then it only counts the frame.

        .section .bss.svBusy, "aw", @nobits
        .global svBusy
svBusy:                                 ; the frame interrupt has not finished
        .byte   0

        .section .text.sv_frameStart, "ax"
        .global sv_frameStart
sv_frameStart:
        pha
        lda     svBusy
        bne     late
        inc     svBusy
        lda     #>finished              ; where the interrupt's own rti goes
        pha
        lda     #<finished
        pha
        php
        jmp     sv_frameInterrupt
finished:
        lda     #0
        sta     svBusy
        pla
        rti
late:
        inc     GLOBAL_FrameCount
        bne     1f
        inc     GLOBAL_FrameCount + 1
1:
        pla
        rti
