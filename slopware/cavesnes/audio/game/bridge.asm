; Native C ABI entry points. D=$0200 owns the existing audio WRAM reservation.
; Fast code runs at $C0:8000. DBR=$01 sees its near-data mirror at $41:8000.
.MACRO GAME_ENTRY ARGS exported,inner
\1:
  tsc
  cmp #$1880
  bcs +
  sei
  stp
+:
  php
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
  lda.w irq_lock
  pha
  lda #1
  sta.w irq_lock
  jsr \2
  lda error
  sta $02C3
  pla
  sta.w irq_lock
  rep #$30
  .ACCU 16
  .INDEX 16
  pld
  plb
  plp
  rtl
.ENDM

.ACCU 16
.INDEX 16
; Low WRAM is uninitialized at reset. Do not restore a random lock byte from
; the normal entry wrapper after GameBoot initializes the reservation.
cs_audio_boot:
  sep #$20
  .ACCU 8
  lda #0
  sta.l $000308
  rep #$20
  .ACCU 16
  jmp _game_boot_entry
GAME_ENTRY _game_boot_entry,GameBoot
GAME_ENTRY cs_audio_song,GameSong
GAME_ENTRY cs_audio_sfx,GameSfx
GAME_ENTRY cs_audio_service,GameService
GAME_ENTRY cs_audio_stop_music,GameStopMusic
GAME_ENTRY cs_audio_stop_sfx,GameStopSfx
GAME_ENTRY cs_audio_volume,GameVolume
GAME_ENTRY cs_audio_busy,GameBusy
GAME_ENTRY cs_audio_upload,GameUpload
GAME_ENTRY cs_audio_play,GamePlay
GAME_ENTRY cs_audio_stop_voice,GameStopVoice
GAME_ENTRY cs_audio_stream,GameStream
GAME_ENTRY cs_audio_poll,AsyncPoll
GAME_ENTRY cs_audio_poll_idle,AsyncPollIdle
GAME_ENTRY cs_audio_cancel_upload,AsyncCancel
GAME_ENTRY cs_audio_queue_play,ControlPlay
GAME_ENTRY cs_audio_queue_busy,ControlBusy
GAME_ENTRY cs_audio_queue_stream,GameQueueStream
; Keep the two interrupt ABI addresses in the entry table too. Internal
; scheduler changes must not move compiler calls or the reset-bank vector.
cs_audio_irq_enable:
  jmp AudioIRQEnable
cs_audio_irq_handler:
  jmp AudioIRQHandler
.ACCU 16
GAME_ENTRY cs_audio_queue_song,QueueSong
GAME_ENTRY cs_audio_queue_stop_sfx,QueueStopSfx
GAME_ENTRY cs_audio_queue_stop_voice,ControlStopVoice
GAME_ENTRY cs_audio_queue_volume,ControlVolume
GAME_ENTRY cs_audio_queue_stop_music,ControlStopMusic
GAME_ENTRY cs_audio_queue_word,ControlDataWord
GAME_ENTRY cs_audio_queue_data,ControlDataBlock
GAME_ENTRY cs_audio_queue_command,ControlLoaderCommand
GAME_ENTRY cs_audio_select_resident_song,SelectResidentSong
GAME_ENTRY cs_audio_finish_resident_song,FinishResidentSong

.ACCU 8
SelectResidentSong:
  lda $02C0
  sta loaded_song
  stz page_desc
  stz page_desc+1
  stz page_desc+2
  stz music_desc
  stz music_desc+1
  jmp SongPublishBudget
FinishResidentSong:
  jsr _runtime_ready
  jsr SongPublishBudget
  lda loaded_song
  cmp #31
  bne +
  ; After a jingle only changed memory is sent again, and the buffer still
  ; holds later piano chunks: do not claim that the first ones are present.
  jsr InvalidatePianoCache
+:
  lda #1
  sta mode
  rts
GameBoot:
  ldx #7
-:
  stz $0298,x
  dex
  bpl -
  ldx #8
-:
  stz $0300,x
  dex
  bpl -
  ldx #47
-:
  stz $02D0,x
  dex
  bpl -
  ldx #0
-:
  stz $00,x
  inx
  cpx #128
  bcc -
  ldx #31
-:
  stz $02A0,x
  dex
  bpl -
  jsr StreamInit
  lda #255
  sta loaded_song
  sta loaded_fx
  lda #JUMP_INDEX
  sta effect
  lda #SOLO_INDEX
  jsr LoadSong
  jmp GameBudget
GameSong:
  stz fx_work
  jsr AsyncCancel
  bcc +
  rts
+:
  lda $02C0
  cmp #SONG_COUNT+1
  bcc +
  lda #2
  sta error
  rts
+:
  jsr LoadSong
GameBudget:
  lda error
  bne GameBudgetReturn
  lda loaded_song
  jsr SongRecord
  ldy #28
  lda (text),y
  sta $02CF
  lda #<GAME_ALLOWED_MASK
  sta param
  lda #>GAME_ALLOWED_MASK
  sta param+1
  jsr Peek
  sta $02C5
GameBudgetLocal:
  rep #$20
  .ACCU 16
  lda cache_start
  sta $02C6
  lda cache_end
  sta $02C8
  lda cache_start
  sta fx_ring_base
  lda loaded_song
  and #255
  asl a
  tax
  lda.w GameSfxHalfTable,x
  sta fx_half_bytes
  sep #$20
  .ACCU 8
+:
GameBudgetReturn:
  rts
GameSfx:
  jsr GameFindEffect
  bcs +
  jsr PrepareEffect
  bcs +
  jsr PlayEffect
+:
  rts
GameFindEffect:
  ldx #0
  lda $02C1
-:
  cmp.w GameEffectIds,x
  beq +
  inx
  cpx #EFFECT_COUNT
  bcc -
  lda #$11
  sta error
  rts
+:
  txa
  sta effect
  clc
  rts
GameService:
  lda.w song_phase
  beq +
  rts
+:
  lda error
  beq +
  rts
+:
  lda.w page_fault
  beq +
  sta error
  rts
+:
  jsr AsyncBusBusy
  bcc +
  rts
+:
  lda aio_state
  beq +
  rts
+:
  stz error
  lda #1
  sta fx_service_budget
  ; A ring slot can span two packets. Finish its remaining bytes before
  ; another music/control job takes the port, even if generation is current.
  lda stream_active
  cmp #1
  bne _game_partial_fx_done
  lda fx_work
  beq _game_partial_fx_done
  jmp StreamService
_game_partial_fx_done:
  ; A due SFX refill has a DSP deadline. A coalesced gain/stop request can
  ; wait for that packet; it must not take the lease ahead of the refill.
  lda.w song_notice
  and #6
  beq _game_controls_safe
  lda stream_active
  cmp #1
  bne _game_controls_safe
  lda $2142
  sec
  sbc stream_generation
  beq _game_controls_safe
  jmp StreamService
_game_controls_safe:
  ; Coalesced C requests must get the next idle lease even if the next
  ; foreground cache checkpoint is delayed by gameplay work.
  lda.w song_notice
  and #4
  beq _game_volume_pending
  lda.w song_notice
  and #$F9
  sta.w song_notice
  jmp ControlStopMusic
_game_volume_pending:
  lda.w song_notice
  and #2
  beq _game_music_controls_done
  lda.w song_notice
  and #$FD
  sta.w song_notice
  jmp ControlVolume
_game_music_controls_done:
  lda #1
  sta fx_service_budget
  jsr PageService
  lda error
  bne GameServiceDone
  lda aio_state
  bne GameServiceDone
  ; Large percussion rings have longer deadlines than SFX, but cannot be
  ; starved by a steady sequence of SFX packets. Give music catch-up priority
  ; while the SFX producer still has at least one full spare slot.
  lda music_desc
  ora music_desc+1
  beq GameFXFirst
  lda stream_active
  cmp #1
  bne GameMusicFirst
  lda $2142
  sec
  sbc stream_generation
  cmp #2
  bcs GameFXFirst
  lda music_prefill
  cmp music_slots
  bcc GameMusicFirst
  lda $2140
  and #31
  sec
  sbc music_generation
  and #31
  cmp #3
  bcs GameMusicFirst
GameFXFirst:
  jsr StreamService
  lda error
  bne GameServiceDone
  jmp MusicService
GameMusicFirst:
  jsr MusicService
  lda error
  bne GameServiceDone
  jmp StreamService
GameServiceDone:
  rts
; Music uploads yield only between complete bursts. Preserve their source
; state while the shorter-deadline SFX ring is serviced; SFX uploads never
; recursively enter MusicService.
GameFXUrgent:
  lda aio_state
  beq _game_legacy_urgent
  cmp #5
  bcs _game_legacy_urgent
  bra _game_urgent_save
_game_legacy_urgent:
  lda stream_active
  bne +
  clc
  rts
+:
_game_urgent_save:
  phx
  phy
  rep #$20
  .ACCU 16
  lda ptr
  pha
  lda effect_size
  pha
  lda temporary
  pha
  lda param
  pha
  lda upload_destination
  pha
  sep #$20
  .ACCU 8
  lda ptr+2
  pha
  lda check_sum
  pha
  lda burst_left
  pha
  ; A long music/page transfer must still meet SFX deadlines. This urgent
  ; path may refill beyond the ordinary one-slot service-call budget.
  lda #1
  sta fx_service_budget
  lda aio_state
  beq _game_urgent_stream
  cmp #5
  bcs _game_urgent_stream
  lda #1
  sta aio_inside
  jsr AsyncDrainPacket
  stz aio_inside
  bra _game_urgent_restore
_game_urgent_stream:
  jsr StreamService
_game_urgent_restore:
  pla
  sta burst_left
  pla
  sta check_sum
  pla
  sta ptr+2
  rep #$20
  .ACCU 16
  pla
  sta upload_destination
  pla
  sta param
  pla
  sta temporary
  pla
  sta effect_size
  pla
  sta ptr
  sep #$20
  .ACCU 8
  ply
  plx
  lda error
  bne +
  clc
  rts
+:
  sec
  rts
GameFXTransferUrgent:
  lda stream_active
  bne +
  clc
  rts
+:
  jsr GameFXUrgent
  bcc +
  rts
+:
  rep #$20
  .ACCU 16
  tya
  clc
  adc upload_destination
  sta param
  sep #$20
  .ACCU 8
  jmp Pointer
GameStopMusic:
  stz fx_work
  jsr AsyncCancel
  bcc +
  rts
+:
  stz mode
  stz.w page_work
  stz stream_active
  lda #4
  jmp Send
GameStopSfx:
  stz fx_work
  jsr AsyncCancel
  bcc +
  rts
+:
  stz stream_active
  stz param
  stz param+1
  lda #17
  jmp Send
GameStopVoice:
  jsr AsyncBusBusy
  bcc +
  jsr AsyncDrainPacket
  bcc +
  rts
+:
  lda $02CE
  sta param
  stz param+1
  and stream_mask
  beq +
  stz fx_work
  stz stream_active
+:
  lda #24
  jmp Send
GameBusy:
  jsr AsyncBusBusy
  bcc +
  rts
+:
  jsr GetBusy
  sta $02C4
  rts
GameUpload:
  jsr GameFindEffect
  bcs GameUploadReturn
  jsr EffectRecord
  ldy #0
  lda (text),y
  sta ptr
  iny
  lda (text),y
  sta ptr+1
  iny
  lda (text),y
  sta ptr+2
  iny
  lda (text),y
  sta effect_size
  iny
  lda (text),y
  sta effect_size+1
  rep #$20
  .ACCU 16
  lda effect_size
  sta $02CA
  lda $02CC
  cmp cache_start
  bcc GameUploadBadRange
  clc
  adc effect_size
  bcs GameUploadBadRange
  cmp cache_end
  beq +
  bcs GameUploadBadRange
+:
  lda $02CC
  sta param
  sep #$20
  .ACCU 8
  jsr Pointer
  bcs GameUploadReturn
  jmp TransferBytes
GameUploadBadRange:
  sep #$20
  .ACCU 8
  lda #6
  sta error
  sec
GameUploadReturn:
  rts
GamePlay:
  lda #$40
  sta param
  lda #3
  sta param+1
  jsr Pointer
  bcs +
  rep #$20
  .ACCU 16
  lda $02CC
  sta param
  sep #$20
  .ACCU 8
  jsr WriteWord
  bcs +
  jsr WriteWord
  bcs +
GameKeyOn:
  lda $02CE
  sta param
  lda #7
  sta param+1
  lda #23
  jsr Send
  bcs +
  jsr ReadResponse
  beq +
  sta error
+:
  rts
GameStream:
  jsr GameFindEffect
  bcs +
  jmp StreamStart
+:
  rts
GameQueueStream:
  lda aio_preloaded
  bne +
  lda #5
  sta error
  rts
+:
  lda #1
  sta stream_queue
  jsr GameStream
  stz stream_queue
  rts
GameStreamPlay:
  lda stream_mask
  sta $02CE
  jmp GameKeyOn
GameVolume:
  jsr AsyncBusBusy
  bcc +
  jsr AsyncDrainPacket
  bcc +
  rts
+:
  lda $02C2
  sta param+1
  stz param
  lda #5
  jmp Send
; Only loading waits for frames. The audio library never enables interrupts.
VBlank:
  lda $4212
  bmi VBlank
-:
  lda $4212
  bpl -
  rts
