; Song supervisor. All waits return to gameplay/IRQ, never spin until ACK.
; $0298..$029F was unused inside the existing audio reservation.
.ENUM $0298
song_phase DSB 1
song_target DSB 1
audio_epoch DSB 2
song_epoch DSB 2
song_requested DSB 1
song_notice DSB 1       ; bit7 SFX stop,6 module stopped,2 music stop,1 volume,0 ready
.ENDE
.ACCU 8
QueueSong:
  lda $02C0
  cmp #255
  beq _song_request_valid
  cmp #SONG_COUNT+1
  bcc _song_request_valid
  lda #2
  sta error
  rts
_song_request_valid:
  sta.w song_requested
  lda.w song_phase
  cmp #255
  bne +
  jmp SongReturn
+:
  lda.w song_notice
  and #$40
  sta.w song_notice
  lda.w song_phase
  beq +
  jmp SongReturn
+:
  stz error
  jsr SongProgress
  lda #1
  sta.w song_phase
  rts
QueueStopSfx:
  lda.w song_phase
  beq +
  jmp SongReturn
+:
  lda.w song_notice
  and #6
  ora #$80
  sta.w song_notice
  lda #1
  sta.w song_phase
  jmp SongProgress
SongProgress:
  rep #$20
  .ACCU 16
  lda.w audio_epoch
  sta.w song_epoch
  sep #$20
  .ACCU 8
  rts
SongPoll:
  ; Standalone polling clients have no timer IRQ. Count VBlank edges there
  ; too; slot_bank is only needed by the separate synchronous IPL loader.
  lda irq_scanline
  bne _song_clock_ready
  lda $4212
  and #$80
  cmp slot_bank
  beq _song_clock_ready
  sta slot_bank
  bpl _song_clock_ready
  rep #$20
  .ACCU 16
  inc.w audio_epoch
  sep #$20
  .ACCU 8
_song_clock_ready:
  lda error
  beq +
  jmp SongReturn
+:
  rep #$20
  .ACCU 16
  lda.w audio_epoch
  sec
  sbc.w song_epoch
  cmp #600
  sep #$20
  .ACCU 8
  bcc +
  lda #31
  jmp SongFailure
+:
  lda.w song_phase
  cmp #19
  bcc +
  jmp SongReturn
+:
  rep #$20
  .ACCU 16
  and #255
  asl a
  tax
  sep #$20
  .ACCU 8
  jmp (SongHandlers,x)
SongAgain:
  dec aio_budget
  bne +
  jmp SongReturn
+:
  jmp SongPoll
SongReturn:
  rts
SongFailure:
  sta error
  lda #255
  sta.w song_phase
  rts
SongHandlers:
 .DW SongReturn,SongDrain,SongStopMusicAck,SongStopSfxAck
 .DW SongBusyAck,SongBusyReleaseAck,SongIplReady,SongBootstrapHeaderAck
 .DW SongBootstrapByteAck,SongBootstrapExecuteAck,SongReceiverReady
 .DW SongPointerAck,SongModeAck,SongLiteralAck,SongFillAck
 .DW SongExecuteAck,SongDriverStarted,SongRuntimeReady,SongVolumeAck

; A normal control response must be released, and ASM-owned packet commits
; must retire, before cancelling the remaining old jobs at a packet gap.
SongDrain:
  lda aio_state
  beq _song_drained
  cmp #6
  bne +
  lda #1
  jmp SongFailure
+:
  cmp #5
  bne _song_drain_inflight
  lda aio_owner
  cmp #3
  beq _song_drain_pump
  cmp #5
  beq _song_drain_pump
  cmp #6
  beq _song_drain_pump
  bra _song_drained
_song_drain_inflight:
  cmp #7
  bne _song_drain_not_burst
  jsr AsyncBurstTruncate
  bra _song_drain_pump
_song_drain_not_burst:
  cmp #1
  bne _song_drain_pump
  lda aio_owner
  cmp #7
  bcc _song_drained
_song_drain_pump:
  jmp _aio_step
_song_drained:
  stz aio_state
  stz aio_owner
  stz aio_command
  stz aio_yield
  stz audio_completion
  stz aio_preloaded
  stz aio_reserved
  stz stream_queue
  stz stream_active
  stz fx_work
  lda.w song_notice
  bmi _song_stop_sfx_only
  stz mode
  stz music_work
  stz music_partial
  stz.w page_work
  lda.w song_notice
  and #6
  ora #$40
  sta.w song_notice
  lda #4
  jsr SongSendSimple
  lda #2
  sta.w song_phase
  jmp SongAgain
_song_stop_sfx_only:
  jmp SongSendStopSfx
SongStopMusicAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
SongSendStopSfx:
  lda #17
  jsr SongSendSimple
  lda #3
  sta.w song_phase
  jmp SongAgain
SongStopSfxAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
SongSendBusy:
  rep #$20
  .ACCU 16
  lda #APU_SFX_MASK
  sta $2142
  sep #$20
  .ACCU 8
  lda #15
  sta $2140
  jsr AsyncCommandToken
  lda #4
  sta.w song_phase
  jmp SongAgain
SongBusyAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
  lda $2140
  sta busy
  lda #21
  jsr SongSendSimple
  lda #5
  sta.w song_phase
  jmp SongAgain
SongBusyReleaseAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
  lda busy
  bne SongSendBusy
  lda.w song_notice
  bpl _song_full_stop
  stz.w song_phase
  lda.w song_notice
  and #6
  sta.w song_notice
  rts
_song_full_stop:
  and #$40
  bne +
  ; A song request superseded an SFX-only stop: stop the module as well.
  stz mode
  stz music_work
  stz music_partial
  stz.w page_work
  lda.w song_notice
  and #6
  ora #$40
  sta.w song_notice
  lda #4
  jsr SongSendSimple
  lda #2
  sta.w song_phase
  jmp SongAgain
+:
  lda.w song_requested
  cmp #255
  bne _song_reboot
  lda loaded_song
  sta $02C0
  jsr SongPublishBudget
  jmp SongComplete
_song_reboot:
  sta.w song_target
  lda #12
  sta $2140
  jsr AsyncCommandToken
  lda #6
  sta.w song_phase
  jsr SongProgress
  jmp SongAgain
SongSendSimple:
  sta $2140
  stz $2142
  stz $2143
  jmp AsyncCommandToken
SongRuntimeAck:
  lda sequence
SongPort1Ack:
  ldx #64
-:
  cmp $2141
  beq _song_ack_yes
  dex
  bne -
  sec
  rts
_song_ack_yes:
  clc
  rts
SongPort0Ack:
  ldx #64
-:
  cmp $2140
  beq _song_ack_yes
  dex
  bne -
  sec
  rts

SongIplReady:
  lda $2140
  cmp #$AA
  beq +
  jmp SongReturn
+:
  lda $2141
  cmp #$BB
  beq +
  jmp SongReturn
+:
  jsr SongSelectDescriptor
  rep #$20
  .ACCU 16
  lda #SongReceiverCode
  sta ptr
  lda #SongReceiverCodeEnd-SongReceiverCode
  sta ipl_length
  lda #$0100
  sta $2142
  stz draw_cursor
  sep #$20
  .ACCU 8
  lda #$C0
  sta ptr+2
  lda #1
  sta $2141
  lda #$CC
  sta ipl_token
  sta $2140
  lda #7
  sta.w song_phase
  jsr SongProgress
  jmp SongAgain
SongBootstrapHeaderAck:
  lda ipl_token
  jsr SongPort0Ack
  bcc +
  jmp SongReturn
+:
  jmp SongSendBootstrapByte
SongBootstrapByteAck:
  lda draw_cursor
  jsr SongPort0Ack
  bcc +
  jmp SongReturn
+:
  rep #$20
  .ACCU 16
  inc draw_cursor
  lda draw_cursor
  cmp ipl_length
  sep #$20
  .ACCU 8
  beq _song_bootstrap_execute
SongSendBootstrapByte:
  ldy draw_cursor
  lda [ptr],y
  sta $2141
  tya
  sta $2140
  lda #8
  sta.w song_phase
  jsr SongProgress
  jmp SongAgain
_song_bootstrap_execute:
  stz $2141
  stz $2142
  lda #1
  sta $2143
  lda draw_cursor
  inc a
  bne +
  inc a
+:
  sta ipl_token
  sta $2140
  lda #9
  sta.w song_phase
  jmp SongAgain
SongBootstrapExecuteAck:
  lda ipl_token
  jsr SongPort0Ack
  bcc +
  jmp SongReturn
+:
  stz $2140
  stz sequence
  lda #10
  sta.w song_phase
  jmp SongAgain
SongReceiverReady:
  lda $2141
  beq +
  jmp SongReturn
+:
  jsr SongSelectDescriptor
  jmp SongSendSegment

; Superseding requests switch images only at segment boundaries, while the
; receiver is idle. An interrupted image is never executed.
SongSelectDescriptor:
  lda.w song_requested
  cmp #255
  bne +
  lda #SOLO_INDEX
+:
  sta.w song_target
  rep #$20
  .ACCU 16
  and #255
  sta temporary
  asl a
  clc
  adc temporary
  tax
  sep #$20
  .ACCU 8
  lda.w PackedSongTable,x
  sta ipl_desc
  lda.w PackedSongTable+1,x
  sta ipl_desc+1
  lda.w PackedSongTable+2,x
  sta ipl_desc+2
  ldy #0
  lda [ipl_desc],y
  sta ipl_left
  rep #$20
  .ACCU 16
  lda #1
  sta aio_cursor
  sep #$20
  .ACCU 8
  rts
SongSendSegment:
  ldy aio_cursor
  lda [ipl_desc],y
  cmp #2
  bcc +
  lda #32
  jmp SongFailure
+:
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
  beq _song_bad_extent
  iny
  iny
  lda [ipl_desc],y
  cmp #$0200
  bcc _song_bad_extent
  sta param
  clc
  adc ipl_length
  bcs _song_bad_extent
  cmp #$FFFE              ; include fixed guard throughFFFC; reset vector stays unowned
  bcs _song_bad_extent
  lda param
  sta $2142
  iny
  iny
  sty aio_cursor
  stz draw_cursor
  sep #$20
  .ACCU 8
  lda #2
  sta $2140
  jsr AsyncCommandToken
  lda #11
  sta.w song_phase
  jmp SongAgain
_song_bad_extent:
  sep #$20
  .ACCU 8
  lda #32
  jmp SongFailure
SongPointerAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
  rep #$20
  .ACCU 16
  lda ipl_length
  sta $2142
  sep #$20
  .ACCU 8
  lda ipl_kind
  sta $2140
  jsr AsyncCommandToken
  lda #12
  sta.w song_phase
  jmp SongAgain
SongModeAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
  lda ipl_kind
  beq SongSendLiteral
  lda ipl_fill
  sta $2140
  stz $2142
  stz $2143
  jsr AsyncCommandToken
  lda #14
  sta.w song_phase
  jmp SongAgain
SongSendLiteral:
  ldy draw_cursor
  lda [ptr],y
  sta $2140
  lda #1
  sta aio_triples
  iny
  cpy ipl_length
  bcs _song_literal_pad
  lda [ptr],y
  sta $2142
  inc aio_triples
  iny
  cpy ipl_length
  bcs _song_literal_pad_last
  lda [ptr],y
  sta $2143
  inc aio_triples
  bra _song_literal_ready
_song_literal_pad:
  stz $2142
_song_literal_pad_last:
  stz $2143
_song_literal_ready:
  jsr AsyncCommandToken
  lda #13
  sta.w song_phase
  jmp SongAgain
SongLiteralAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
SongLiteralRetire:
  ; A ready literal ACK need not reenter the entire phase dispatcher. Leave
  ; the ACK unretired at the budget boundary, exactly like the BRR pump.
  dec aio_budget
  bne +
  jmp SongReturn
+:
  rep #$20
  .ACCU 16
  lda aio_triples
  and #255
  clc
  adc draw_cursor
  sta draw_cursor
  cmp ipl_length
  sep #$20
  .ACCU 8
  bne +
  ; Only the literal loop gets the larger IRQ allowance. Segment transitions
  ; enqueue their pointer, then yield before executing scatter/fill work.
  lda #1
  sta aio_budget
  jmp SongSegmentDone
+:
  rep #$20
  .ACCU 16
  lda ipl_length
  sec
  sbc draw_cursor
  cmp #3
  sep #$20
  .ACCU 8
  bcs +
  jmp SongSendLiteral       ; exact one/two-byte tails keep the checked path
+:
  ldy draw_cursor
  lda [ptr],y
  sta $2140
  iny
  lda [ptr],y
  sta $2142
  iny
  lda [ptr],y
  sta $2143
  lda #3
  sta aio_triples
  inc sequence
  bne +
  inc sequence
+:
  lda sequence
  sta $2141
  ldx #64
-:
  cmp $2141
  beq SongLiteralRetire
  dex
  bne -
  jmp SongReturn
SongFillAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
SongSegmentDone:
  jsr SongProgress
  lda.w song_requested
  cmp #255
  bne +
  lda #SOLO_INDEX
+:
  cmp.w song_target
  beq +
  jsr SongSelectDescriptor
  jmp SongSendSegment
+:
  dec ipl_left
  beq _song_execute
  jmp SongSendSegment
_song_execute:
  lda #3
  sta $2140
  stz $2142
  lda #4
  sta $2143
  jsr AsyncCommandToken
  lda #15
  sta.w song_phase
  jmp SongAgain
SongExecuteAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
  ; The new kernel initializes comms_v to0. Clear its input token before
  ; release; otherwise it treats release value4 as a fresh STOP command.
  stz $2141
  lda #4
  sta $2140             ; explicit execute release; ACK cannot be missed
  lda #16
  sta.w song_phase
  jmp SongAgain
SongDriverStarted:
  lda $2141
  beq +
  jmp SongReturn
+:
  stz sequence
  lda #17
  sta.w song_phase
  jmp SongAgain
SongRuntimeReady:
  ; Port0 publishes boot readiness before music's echo delay has elapsed.
  ; ReceiverExecute clears its old output before acknowledging execution.
  lda $2140
  cmp #$C7
  beq +
  jmp SongReturn
+:
  lda.w song_target
  sta loaded_song
  sta DEBUG_LOADED
  sta $02C0
  lda #255
  sta loaded_fx
  jsr _runtime_ready     ; CPU-only page/music descriptor initialization
  jsr SongPublishBudget
  lda #1
  sta mode
  lda.w song_requested
  cmp #255
  bne +
  stz mode
  jmp SongComplete
+:
  cmp.w song_target
  beq +
  lda #1
  sta.w song_phase
  jmp SongAgain
+:
  lda $02C2
  sta $2143
  stz $2142
  lda #5
  sta $2140
  jsr AsyncCommandToken
  lda #18
  sta.w song_phase
  jmp SongAgain
SongVolumeAck:
  jsr SongRuntimeAck
  bcc +
  jmp SongReturn
+:
  ; A request can also arrive after image execution, during the last ACK.
  ; Retire that command before restarting the supervisor for the new target.
  lda.w song_requested
  cmp.w song_target
  beq +
  lda #1
  sta.w song_phase
  jmp SongAgain
+:
SongComplete:
  stz.w song_phase
  lda.w song_notice
  and #6
  ora #1
  sta.w song_notice
  rts
SongPublishBudget:
  lda loaded_song
  jsr SongRecord
  ldy #24
  rep #$20
  .ACCU 16
  lda (text),y
  sta cache_start
  iny
  iny
  lda (text),y
  sta cache_end
  sec
  sbc cache_start
  sta cache_size
  sep #$20
  .ACCU 8
  ldy #28
  lda (text),y
  sta $02CF
  lda loaded_song
  rep #$20
  .ACCU 16
  and #255
  tax
  sep #$20
  .ACCU 8
  lda.w SongAllowedMasks,x
  sta $02C5
  jmp GameBudgetLocal
