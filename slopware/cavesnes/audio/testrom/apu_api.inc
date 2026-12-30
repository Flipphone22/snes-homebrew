; Test-harness commands. Built into the already-reserved top SPC page.
; Pointer accesses are driven by the harness's checked cache allocator.
HarnessDispatch:
    cmp a, #23
    bcc _harness_valid
    or STATUS, #$10
    jmp !CommandRet
_harness_valid:
    setc
    sbc a, #12
    asl a
    mov x, a
    jmp [!HarnessCommands+x]
HarnessCommands:
    .DW HarnessReset, HarnessPointer, HarnessWrite, HarnessPeek
    .DW HarnessFX, HarnessStopFX
    .DW HarnessBRRTransfer
    .DW HarnessPublishPattern
    .DW HarnessMusicTransfer
    ; Reserved for the independent waveform probe, installed in its private
    ; SPC image by the test runner. No test-only note player occupies game RAM.
    .DW HarnessFlushResponse
    .DW HarnessCachedCopy
HarnessReset:
    call !Module_Stop
    mov SPC_PORT2, #0
    mov SPC_CONTROL, #$80
    jmp !$FFC0
HarnessPointer:
    mov xfer_address, SPC_PORT2
    mov xfer_address+1, SPC_PORT3
    jmp !CommandRet
HarnessWrite:
    ; CPU terminates each bounded burst with transfer token zero. The main
    ; loop then services all pending music ticks before accepting another.
    call !StartTransfer
    jmp !CommandRet
HarnessPeek:
    mov a, #1
    mov !HarnessResponsePending, a
    mov m0, SPC_PORT2
    mov m0+1, SPC_PORT3
    mov y, #0
    mov a, [m0]+y
    mov SPC_PORT0, a
    jmp !CommandRet
HarnessFX:
    mov a, #1
    mov !HarnessResponsePending, a
    mov a, mod_active
    beq _harness_solo
    mov a, !MODULE+MOD_FREEMASK
    bra _harness_mask
_harness_solo:
    mov a, #$C0
_harness_mask:
    and a, #$C0
    bne _harness_fx_allowed
    or STATUS, #$10
    mov SPC_PORT0, #9
    jmp !CommandRet
_harness_fx_allowed:
    mov SPC_PORT0, #0
    mov m0, a
    mov a, sfx_mask
    eor a, #255
    and a, m0
    bne _harness_free_fx
    mov a, m0
_harness_free_fx:
    and a, #$80
    beq _harness_voice6
    mov x, #$70
    mov m0, #$80
    bra _harness_fx_setup
_harness_voice6:
    mov x, #$60
    mov m0, #$40
_harness_fx_setup:
    mov SPC_DSPA, x
    mov SPC_DSPD, #64
    inc SPC_DSPA
    mov SPC_DSPD, #64
    inc SPC_DSPA
    mov SPC_DSPD, SPC_PORT2
    inc SPC_DSPA
    mov a, SPC_PORT3
    and a, #$3F
    mov SPC_DSPD, a
    inc SPC_DSPA
    mov SPC_DSPD, #64
    inc SPC_DSPA
    mov SPC_DSPD, #0
    or SPC_DSPA, #7
    mov SPC_DSPD, #127
    mov a, sfx_mask
    or a, m0
    mov sfx_mask, a
    mov SPC_DSPA, #DSP_KOF
    mov SPC_DSPD, #0
    mov SPC_DSPA, #DSP_KON
    mov SPC_DSPD, m0
    jmp !HarnessFXFinish
HarnessStopFX:
    mov SPC_DSPA, #DSP_KOF
    mov SPC_DSPD, sfx_mask
    mov sfx_mask, #0
    mov a, !HarnessMusicEnabled
    bne _harness_keep_music_stream
    mov a, #0
    mov !HarnessStreamMask, a
_harness_keep_music_stream:
    jmp !CommandRet
HarnessStreamMask:
    .DB 0
HarnessStreamGeneration:
    .DB 0
HarnessStreamFinalGeneration:
    .DB 0,0
HarnessHighEnd:
