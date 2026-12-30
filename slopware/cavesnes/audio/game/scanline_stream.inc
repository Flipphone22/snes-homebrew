; Scanline stream: three HDMA channels hand a BRR packet to the SPC while the
; game goes on, and the CPU copies nothing. Each scanline writes one unit:
;   channel 1   two bytes to ports 2 and 3 } straight from the sound data
;   channel 2   one byte to port 0         }
;   channel 6   then the unit's number to port1, from a constant table
; The SPC's side is GameReceivePiece in tools/audio/resumable_game_receiver.py.
; Its port1 shows the last token taken, with bit 7 while it waits for a run.
;
; A packet travels in runs of up to 128 bytes, each from one piece of the
; source. For a run of n units channel 1 sends bytes 0 to 2n-1 and channel 2
; the last n bytes; where the two overlap they agree. Port1 goes through
;   $80+k    k: where channel 2's bytes begin (written by the CPU)
;   0...n-1  the units
;   $80+n    closing, one line; $40 more when the packet ends here
;   1...$7F  the next token, which the SPC then shows on its port1
; A run the SPC missed changed nothing there and is sent again.
.DEFINE STREAM_UNITS 43
.DEFINE STREAM_NUMBERS $0E00              ; 0..42
.DEFINE STREAM_OFFER $0E2D                ; $80+k
.DEFINE STREAM_CLOSING $0E2E              ; the closing number
.DEFINE STREAM_TOKEN $0E2F                ; the next token
.DEFINE STREAM_PAIRS $0E30                ; HDMA table: the run, then idle
.DEFINE STREAM_THIRDS $0E40               ; the same for channel 2
.DEFINE STREAM_COUNT $0E50                ; the run, closing, token
.DEFINE STREAM_CHANNELS $46
; Shadow of $420C, shared with the game's own channels (src/native_background.h).
.DEFINE HDMA_CHANNELS $0FF0
; Packet fields that are free while a stream (state 4) is open.
.DEFINE stream_run aio_yield              ; bytes under way, 0: none
.DEFINE stream_units aio_blocks
.DEFINE stream_field aio_watchdog         ; field in which the run started
.DEFINE stream_polls aio_watchdog+1
.DEFINE stream_missed aio_watchdog+1     ; between runs: bytes of the run given up
.DEFINE stream_bytes vm_address           ; 16 bits: size of the run being set up
.ACCU 8
.INDEX 16
StreamInit:
  stz.w HDMA_CHANNELS
  ldx #STREAM_UNITS-1
-:
  txa
  sta.w STREAM_NUMBERS,x
  dex
  bpl -
  ldx #9
-:
  lda #$7F
  sta.w STREAM_PAIRS+3,x
  sta.w STREAM_THIRDS+3,x
  sta.w STREAM_COUNT+3,x
  stz.w STREAM_PAIRS+4,x
  stz.w STREAM_PAIRS+5,x
  stz.w STREAM_THIRDS+4,x
  stz.w STREAM_THIRDS+5,x
  lda #<STREAM_TOKEN
  sta.w STREAM_COUNT+4,x
  lda #>STREAM_TOKEN
  sta.w STREAM_COUNT+5,x
  dex
  dex
  dex
  bpl -
  lda #1
  sta.w STREAM_COUNT+3
  lda #<STREAM_CLOSING
  sta.w STREAM_COUNT+4
  rts

; The next token of a stream, below $80. It also differs in its low bits from
; whatever port1 shows now.
StreamToken:
  lda sequence
  inc a
  and #$7F
  bne +
  inc a
+:
  rts

; The packet's command has been written.
StreamOpen:
  stz stream_run
  stz stream_missed
  lda #4
  sta aio_state
  rts

StreamStep:
  lda stream_run
  bne +
  ldx #3                  ; not after a run: it waits already or is busy
  jmp _run_start
+:
  ; The table pointer passes the closing entry one line before it is sent.
  lda.w $4368
  cmp #<(STREAM_COUNT+6)
  bcs _run_ended
  ; A run that never ends (the channels were switched off) is given up after
  ; two fields or 256 polls, which take longer than 43 lines.
  inc stream_polls
  beq _run_ended
  lda.w audio_epoch
  sec
  sbc stream_field
  cmp #2
  bcs _run_ended
  rts
_run_ended:
  ; The SPC needs about a line to store the last unit and answer.
  jsr StreamToken
  sta stream_field
  ldx #96
-:
  lda $2141
  and #$7F
  cmp stream_field
  beq _run_taken
  dex
  bne -
  jsr _run_off
  lda stream_run
  sta stream_missed
  stz stream_run
  rts
_run_taken:
  sta sequence
  jsr _run_off
  rep #$20
  .ACCU 16
  lda stream_run
  and #255
  clc
  adc aio_cursor
  sta aio_cursor
  jsr _run_bytes_left
  sep #$20
  .ACCU 8
  stz stream_run
  stz stream_missed
  beq +
  ldx #14                 ; it takes about a line to come back
  bra _run_start
+:
  stz aio_watchdog
  stz aio_watchdog+1
  ldy aio_cursor
  jmp _aio_packet_acknowledged

_run_off:
  lda #STREAM_CHANNELS
  trb.w HDMA_CHANNELS
  lda.w HDMA_CHANNELS
  sta.w $420C
_run_later:
  rts

; X: how often to look whether the SPC waits.
_run_start:
  ; Only when the SPC waits, and with lines enough left for a useful run.
  lda sequence
  ora #$80
-:
  cmp $2141
  beq +
  dex
  bne -
  ; The SPC may have taken the last run just after it was given up. Then it
  ; shows the next token, and waiting for this one would never end.
  lda stream_missed
  beq _run_later
  jsr StreamToken
  sta stream_field
  lda $2141
  and #$7F
  cmp stream_field
  bne _run_later
  lda stream_missed
  sta stream_run
  lda stream_field
  jmp _run_taken
+:
  cmp $2141
  bne _run_later
  lda.w $213F
  lda.w $2137
  lda.w $213D
  xba
  lda.w $213D
  and #1
  bne _run_later
  xba
  eor #$FF                ; 212 - line: nine lines to prepare it, 221 the last
  sec
  adc #212
  bcc _run_later
  cmp #8
  bcc _run_later
  cmp #STREAM_UNITS
  bcc +
  lda #STREAM_UNITS
+:
  sta stream_run
  asl a
  adc stream_run
  sta stream_run          ; bytes the lines allow
  ldy aio_cursor
  jsr VMMapAIO
  rep #$20
  .ACCU 16
  lda stream_run
  and #255
  sta stream_bytes
  lda vm_end              ; one piece of the source
  sec
  sbc aio_cursor
  jsr _run_limit
  lda vm_pointer
  clc
  adc aio_cursor
  sta.w STREAM_PAIRS+1
  sep #$20
  .ACCU 8
  lda vm_pointer+2
  adc #0
  sta.w $4317
  sta.w $4327
  rep #$20
  .ACCU 16
  lda #0                  ; one bank: the channel does not leave it
  sec
  sbc.w STREAM_PAIRS+1
  beq +
  jsr _run_limit
+:
  jsr _run_bytes_left
  jsr _run_limit
  ldx #$80
  cmp stream_bytes
  bne +
  ldx #$C0
+:
  lda stream_bytes        ; units: bytes / 3, rounded up, as (85 x bytes + 255) / 256
  asl a
  asl a
  adc stream_bytes
  sta temporary
  asl a
  asl a
  asl a
  asl a
  adc temporary
  adc #255
  xba
  and #255
  sta temporary
  lda stream_bytes
  sec
  sbc temporary
  pha                     ; where channel 2 begins
  adc.w STREAM_PAIRS+1    ; carry set: one too many
  dec a
  sta.w STREAM_THIRDS+1
  lda #$4241              ; ports 2 and 3, table of addresses
  sta.w $4310
  lda #$4040              ; port 0
  sta.w $4320
  lda #$4140              ; port 1
  sta.w $4360
  lda #STREAM_PAIRS
  sta.w $4318
  lda #STREAM_PAIRS+3
  sta.w $4312
  lda #STREAM_THIRDS
  sta.w $4328
  lda #STREAM_THIRDS+3
  sta.w $4322
  lda #STREAM_COUNT
  sta.w $4368
  lda #STREAM_COUNT+6     ; A new field goes on with the token. The closing
  sta.w $4362             ; number would be a command to an SPC that is done.
  lda #STREAM_NUMBERS
  sta.w STREAM_COUNT+1
  ; Channels switched on for the first time in a field transfer once before
  ; they read their table. Port1 must keep the offer then.
  lda #STREAM_OFFER
  sta.w $4365
  lda stream_bytes
  sep #$20
  .ACCU 8
  sta stream_run
  stz.w $4314
  stz.w $4324
  stz.w $4364
  stz.w $4367
  lda #2                  ; read the first entry one line on
  sta.w $431A
  sta.w $432A
  sta.w $436A
  lda temporary
  sta stream_units
  ora #$80
  sta.w STREAM_PAIRS
  sta.w STREAM_THIRDS
  sta.w STREAM_COUNT
  txa
  ora stream_units
  sta.w STREAM_CLOSING
  pla
  ora #$80
  sta.w STREAM_OFFER
  sta $2141
  pla
  lda.w audio_epoch
  sta stream_field
  stz stream_polls
  jsr StreamToken
  sta.w STREAM_TOKEN
  lda #STREAM_CHANNELS
  tsb.w HDMA_CHANNELS
  lda.w HDMA_CHANNELS
  sta.w $420C
  rts

  .ACCU 16
; The run gets no longer than A bytes. A is kept.
_run_limit:
  cmp stream_bytes
  bcs +
  sta stream_bytes
+:
  rts
; A = bytes of the packet behind aio_cursor.
_run_bytes_left:
  lda aio_triples
  and #255
  sta temporary
  asl a
  adc temporary
  sec
  sbc aio_cursor
  rts
  .ACCU 8

; For the timer interrupt, which has set its next slot. While a run is under
; way that slot moves to the end of the run; carry set then.
StreamSlot:
  lda aio_state
  cmp #4
  bne _slot_kept
  lda stream_run
  beq _slot_kept
  lda.w HDMA_CHANNELS
  and #STREAM_CHANNELS
  beq _slot_kept
  lda irq_scanline
  cmp #33
  bcc _slot_kept          ; already in the next field
  lda.w $4368
  cmp #<STREAM_COUNT
  bne +
  lda stream_units        ; begins in two lines
  inc a
  inc a
  bra _slot_lines
+:
  cmp #<(STREAM_COUNT+6)
  bcs _slot_kept
  lda.w $436A             ; lines left
  and #$7F
_slot_lines:
  clc
  adc #4                  ; the closing number, the token and the SPC's answer
_slot_after:
  pha
  lda.w $213F
  lda.w $2137
  lda.w $213D
  xba
  lda.w $213D
  and #1
  bne _slot_hidden
  xba
  clc
  adc 1,s
  bcs _slot_wraps
  cmp #193
  bcc _slot_ready
_slot_wraps:
  rep #$20
  .ACCU 16
  inc.w audio_epoch
  sep #$20
  .ACCU 8
  jsr AsyncWrapSlot
_slot_ready:
  sta irq_scanline
  sta.w $4209
  pla
  sec
  rts
_slot_hidden:
  pla
_slot_kept:
  clc
  rts

; The slot after the pump's work: when the SPC was not ready for the next run,
; ask again soon. It waits 37 lines for a run, so a look every 16 finds it.
StreamNextSlot:
  jsr StreamSlot
  bcs +
  lda aio_state
  cmp #4
  bne +
  lda stream_run
  bne +
  lda irq_scanline
  cmp #33
  bcc +
  lda #16
  bra _slot_after
+:
  rts
