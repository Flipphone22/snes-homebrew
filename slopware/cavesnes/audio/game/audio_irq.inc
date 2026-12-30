; Timer IRQ is hardware glue only. Never enter C, its software frames, SDK
; math, DMA, VRAM, CGRAM, OAM, or HDMA from here. D/DBR and all registers are
; private to this handler. Polling callers serialize with irq_lock.
.ENUM $007E
audio_completion DSB 1
irq_scanline DSB 1
.ENDE
.ENUM $0308
irq_lock DSB 1
.ENDE
; Timer slots are every 32 lines (32..192). Sixteen-line slots doubled the
; interrupt cost of ordinary play (17k -> 42k master clocks per update) to
; feed acknowledged triples; bus music now travels in foreground bursts.
; Previously unused byte in the owned $02A0..$02BF diagnostics block.
; Zero outside IRQ; otherwise the last scanline on which new work may start.
.ENUM $00BB
irq_deadline DSB 1
.ENDE
; Unused byte of the same block. Number of coming timer slots in which the
; pump may take only IRQ_BUSY_STEPS steps: a gameplay update that has to fit
; its field sets it, and it runs out by itself if that update never ends.
.ENUM $00AE
irq_busy_slots DSB 1
.ENDE
.DEFINE IRQ_BUSY_STEPS 2
.ACCU 16
.INDEX 16
AudioIRQEnable:
  php
  sei
  sep #$20
  .ACCU 8
  lda #32
  sta.l $00027F
  sta.l $004209
  lda #0
  sta.l $00420A
  lda.l $004211
  lda #$21                 ; VIRQ + automatic joypad sampling; NMI remains off
  sta.l $004200
  rep #$30
  .ACCU 16
  plp
  cli
  rtl
AudioIRQHandler:
  rep #$30
  pha
  phx
  phy
  phb
  phd
  cld
  lda #$0200
  tcd
  sep #$20
  .ACCU 8
  lda #1
  pha
  plb
  lda irq_deadline
  pha                     ; a locked IRQ must preserve the foreground deadline
  lda $4211               ; acknowledge even when foreground owns the driver
  ldx #0
  lda.w irq_lock
  beq _irq_read_beam
  ; Foreground audio owns the port or counter latch, but does not mask IRQs
  ; or run PPU DMA. Keep the next timer slot without touching either latch.
  lda irq_scanline
  clc
  adc #32
  bcs +
  cmp #193
  bcs +
  jmp _irq_set_scanline
+:
  jsr AsyncWrapSlot
  jmp _irq_wrapped
_irq_read_beam:
  ; These reads are serialized with both foreground beam readers. A delayed
  ; interrupt must not calculate its next deadline from the old timer alone.
  lda $213F
  lda $2137
  lda $213D
  sta irq_scanline
  lda $213D
  and #1
  bne _irq_late
  lda irq_scanline
  cmp #193
  bcs _irq_late
  ldx #48
  lda.w song_phase
  beq _irq_budget_ready
  ldx #12
  cmp #13
  bne _irq_budget_ready
  ldx #20
_irq_budget_ready:
  lda irq_busy_slots
  beq +
  dec irq_busy_slots
  ; A streamed effect, pattern pages and streamed (bus) music keep the
  ; whole budget: they underrun when held back.
  lda stream_active
  ora.w page_work
  bne +
  lda mode
  bmi +
  cpx #IRQ_BUSY_STEPS+1
  bcc +
  ldx #IRQ_BUSY_STEPS
+:
  ; The measured beam deadline bounds every path, including delayed IRQs.
  ; Use spare time for ready data instead of imposing a smaller byte cap.
_irq_next_grid:
  ; A masked burst can deliver this interrupt late. Within four lines of
  ; the next grid slot, take the one after it.
  lda irq_scanline
  clc
  adc #4
  and #$E0
  clc
  adc #32
  cmp #193
  bcc +
  jsr AsyncWrapSlot
  bra _irq_wrapped
_irq_late:
  jsr AsyncWrapSlot
  ldx #0
_irq_wrapped:
  pha
  rep #$20
  .ACCU 16
  inc.w audio_epoch
  sep #$20
  .ACCU 8
  pla
+:
_irq_set_scanline:
  sta irq_scanline
  sta $4209
  stz $420A
  cpx #0
  beq _irq_done
  rep #$20
  .ACCU 16
  tsc
  cmp #$18A0
  sep #$20
  .ACCU 8
  bcc _irq_done
  jsr StreamSlot
  bcs _irq_done           ; nothing to do before the run ends
  jsr IRQWorkReady
  bcs +
  stz $02C3               ; idle service would also publish error=0
  ; Nothing to carry while a gameplay update is fitting its field: look again
  ; two grid slots on (4 ms) instead of one. Everywhere else every slot is
  ; kept: streamed songs depend on new work being seen within one slot.
  ; The last slots of the field keep their place so the wrap is unchanged.
  lda irq_busy_slots
  beq _irq_done
  lda irq_scanline
  cmp #33
  bcc _irq_done
  clc
  adc #32
  cmp #193
  bcs _irq_done
  sta irq_scanline
  sta $4209
  bra _irq_done
+:
  txa
_irq_pump:
  ; Reserve six scanlines for one pending-ACK probe and interrupt return.
  ; The last visible IRQ must instead leave the VBlank DMA window intact.
  pha
  lda irq_scanline
  cmp #33                 ; wrapped targets 32 or 24; an ordinary next slot is 64 or later
  bcs +
  lda #225
+:
  sec
  sbc #6
  sta irq_deadline
  pla
  jsr AsyncPollBudget
  lda error
  sta $02C3
  jsr StreamNextSlot
_irq_done:
  pla
  sta irq_deadline
  rep #$30
  .ACCU 16
  pld
  plb
  ply
  plx
  pla
_irq_rti:
  rti
.ACCU 8

; The scheduler's idle branches only inspect these states and generations.
; Do not enter it when every source is unchanged. Never consume an edge:
; a boundary arriving after a read remains pending at the next timer slot.
; Active packets retain their original byte budget and ACK pump.
IRQWorkReady:
  lda aio_state
  beq +
  sec
  rts
+:
  lda.w song_phase
  ora.w song_notice
  ora.w page_work
  ora.w page_fault
  ora music_work
  ora fx_work
  ora error
  beq +
  sec
  rts
+:
  lda stream_active
  beq _irq_check_music
  cmp #1
  bne _irq_work_ready
  lda $2142
  cmp stream_generation
  bne _irq_work_ready
_irq_check_music:
  lda music_desc
  ora music_desc+1
  beq _irq_check_pages
  lda mode
  beq _irq_check_pages
  lda music_prefill
  cmp music_slots
  bcc _irq_work_ready
  lda $2140
  and #31
  cmp music_generation
  bne _irq_work_ready
  lda $2140
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  cmp music_trigger
  bne _irq_work_ready
_irq_check_pages:
  lda page_desc
  ora page_desc+1
  beq _irq_work_idle
  lda mode
  beq _irq_work_idle
  lda $2143
  cmp page_order
  bne _irq_work_ready
_irq_work_idle:
  clc
  rts
_irq_work_ready:
  sec
  rts
