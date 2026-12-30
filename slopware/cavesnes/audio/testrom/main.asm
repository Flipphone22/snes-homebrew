; Cave Story audio harness. Controls follow Flipphone22's Celeste test ROM.
; Standalone polling HiROM: no game state, native ABI or NMI dependency.
.MEMORYMAP
  DEFAULTSLOT 0
  SLOTSIZE $10000
  SLOT 0 $0000
.ENDME
.ROMBANKMAP
  BANKSTOTAL 64
  BANKSIZE $10000
  BANKS 64
.ENDRO
.HIROM
.FASTROM
.EMPTYFILL $FF
.INCLUDE "config.inc"
.ENUM $0000
ptr DSB 3
text DSB 2
song DSB 1
effect DSB 1
loaded_song DSB 1
loaded_fx DSB 1
sequence DSB 1
command DSB 1
param DSB 2
error DSB 1
cache_start DSB 2
cache_end DSB 2
cache_size DSB 2
effect_size DSB 2
effect_sum DSB 1
check_sum DSB 1
joy_old DSB 2
joy_edge DSB 2
temporary DSB 2
slot_bank DSB 1
uploads DSB 2
evictions DSB 2
busy DSB 1
mode DSB 1
frame_count DSB 2
saved_uploads DSB 2
test_stage DSB 1
burst_left DSB 1
stream_active DSB 1
stream_mask DSB 1
stream_generation DSB 1
stream_half DSB 1
stream_remaining DSB 2
stream_final DSB 1
stream_patch DSB 1
stream_patch_at DSB 2
stream_destination DSB 2
stream_underruns DSB 2
stream_boundaries DSB 2
resident_bytes DSB 2
draw_cursor DSB 2
page_desc DSB 3
page_order DSB 1
page_zero DSB 1
page_one DSB 1
page_current DSB 1
page_next DSB 1
page_target DSB 1
page_destination DSB 2
music_desc DSB 2
music_entries DSB 3
music_resident_table DSB 2
music_resident_left DSB 1
music_trigger DSB 1
music_generation DSB 1
music_chunk DSB 2
music_burst_size DSB 2
music_cache_index DSB 2
music_slots DSB 1
music_deadline DSB 1
music_backlog_limit DSB 1
music_previous DSB 3
music_run_start DSB 2
music_run_end DSB 2
music_run_blocks DSB 2
upload_destination DSB 2
music_half DSB 1
music_started DSB 1
music_snapshot DSB 1
music_prefill DSB 1
music_next_half DSB 1
ipl_desc DSB 3
ipl_left DSB 1
ipl_length DSB 2
ipl_kind DSB 1
ipl_fill DSB 1
ipl_token DSB 1
.ENDE
.DEFINE music_cache $7E3000
.DEFINE HALF_BYTES 1008
.DEFINE RESULT $1F00
.DEFINE STAGE $1F01
.DEFINE FAILCODE $1F02
.DEFINE DEBUG_UPLOADS $1F04
.DEFINE DEBUG_EVICTIONS $1F06
.DEFINE DEBUG_LOADED $1F08
.DEFINE DEBUG_EFFECT $1F09
.DEFINE DEBUG_ERROR $1F0A
.BANK 0 SLOT 0
.ORG $8000
.SECTION "HARNESS_CPU" FORCE
.ACCU 8
.INDEX 16
Reset:
  sei
  clc
  xce
  rep #$38
  .ACCU 16
  ldx #$1FFF
  txs
  lda #0
  tcd
  sep #$20
  .ACCU 8
  pha
  plb
  stz $4200
  stz $420B
  stz $420C
  lda #1
  sta $420D
  jml ((FastEntry&$FFFF)|$C00000)
FastEntry:
  lda #$80
  sta $2100
  ldx #0
ClearDP:
  stz $00,x
  inx
  cpx #$80
  bne ClearDP
  stz RESULT
  stz STAGE
  stz FAILCODE
  lda #255
  sta loaded_song
  sta loaded_fx
  lda #JUMP_INDEX
  sta effect
  lda #$80
  sta $2115
  stz $2116
  stz $2117
  ldx #0
ClearVRAM:
  stz $2118
  stz $2119
  inx
  cpx #$8000
  bne ClearVRAM
  stz $2116
  stz $2117
  ldx #0
CopyFont:
  lda.w Font,x
  sta $2118
  stz $2119
  inx
  cpx #FontEnd-Font
  bne CopyFont
  stz $2121
  stz $2122
  stz $2122
  lda #255
  sta $2122
  lda #$7F
  sta $2122
  stz $2105
  lda #$78
  sta $2107
  stz $210B
  stz $210D
  stz $210D
  stz $210E
  stz $210E
  lda #1
  sta $212C
  sta $4200
  lda #SOLO_INDEX
  jsr LoadSong
  lda #$0F
  sta $2100
  jsr Draw
  jsr VBlank
  jsr Present
MainLoop:
  jsr MusicService
  jsr PageService
  jsr StreamService
  jsr Draw
  jsr VBlank
  inc frame_count
  bne _frame_counted
  inc frame_count+1
_frame_counted:
  lda music_desc
  ora music_desc+1
  beq _joy_wait_begin
  lda mode
  bne _joy_poll_complete
_joy_wait_begin:
_frame_ok:
  ; VBlank begins before automatic joypad reading starts. Waiting only for
  ; busy=0 can read the previous/cleared register and invent another edge
  ; for a held button. Observe the start, then completion of this poll.
  lda $4212
  and #1
  beq _frame_ok
_wait_joy_complete:
  lda $4212
  and #1
  bne _wait_joy_complete
_joy_poll_complete:
  ; Stream service can return on scanline 228 while automatic joypad reads
  ; are still shifting. Those intermediate bits can invent A/Select presses
  ; and reload the SPC. Wait for this poll to finish, without waiting for
  ; another poll to start (it may already have completed during an upload).
  lda $4212
  and #1
  bne _joy_poll_complete
  rep #$20
  .ACCU 16
  lda $4218
  eor joy_old
  and $4218
  sta joy_edge
  lda $4218
  sta joy_old
  sep #$20
  .ACCU 8
  jsr Present
  lda joy_edge+1
  bit #$08
  beq _not_up
  lda song
  bne _decrement_song
  lda #SONG_COUNT
_decrement_song:
  dec a
  sta song
_not_up:
  lda joy_edge+1
  bit #$04
  beq _not_down
  inc song
  lda song
  cmp #SONG_COUNT
  bcc _not_down
  stz song
_not_down:
  lda joy_edge+1
  bit #$02
  beq _not_left
  lda effect
  bne _decrement_effect
  lda #EFFECT_COUNT
_decrement_effect:
  dec a
  sta effect
_not_left:
  lda joy_edge+1
  bit #$01
  beq _not_right
  inc effect
  lda effect
  cmp #EFFECT_COUNT
  bcc _not_right
  stz effect
_not_right:
  lda joy_edge
  bit #$80
  beq _not_a
  lda song
  jsr LoadSong
_not_a:
  lda joy_edge+1
  bit #$80
  beq _not_b
  jsr PrepareEffect
  bcs _not_b
  jsr PlayEffect
_not_b:
  lda joy_edge
  bit #$20
  beq _not_stream_key
  jsr StreamStart
_not_stream_key:
  lda joy_edge
  bit #$10
  beq _not_lightning_key
  lda #LARGE_INDEX
  sta effect
  jsr StreamStart
_not_lightning_key:
  lda joy_edge
  bit #$40
  beq _not_stop_music
  stz stream_active
  stz mode
  lda #17
  jsr Send
  lda #4
  jsr Send
_not_stop_music:
  lda joy_edge+1
  bit #$40
  beq _not_stop
  stz stream_active
  lda #17
  jsr Send
_not_stop:
  lda joy_edge+1
  bit #$20
  beq _not_select
  lda #SOLO_INDEX
  jsr LoadSong
_not_select:
  lda joy_edge+1
  bit #$10
  beq _not_start
  jsr SelfTest
_not_start:
  jmp MainLoop

VBlank:
  lda music_desc
  ora music_desc+1
  beq VBlankNormal
  lda mode
  beq VBlankNormal
_music_wait_vblank:
  ; Service audio while waiting. Only return early in VBlank, after the
  ; automatic pad poll, leaving ample time for the 2048-byte tilemap DMA.
  lda $213F
  lda $2137
  lda $213D
  pha
  lda $213D
  and #1
  bne _music_vblank_high
  pla
  cmp #228
  bcc _music_vblank_service
  cmp #236
  bcs _music_vblank_service
  rts
_music_vblank_high:
  pla
_music_vblank_service:
  jsr MusicService
  jsr PageService
  bra _music_wait_vblank
VBlankNormal:
  lda $4212
  bmi VBlank
_wait_vblank:
  lda $4212
  bpl _wait_vblank
  rts

; Commands use a changing PORT1 token, never a repeated command/data tuple.
Send:
  sta command
  sta $2140
  lda param
  sta $2142
  lda param+1
  sta $2143
  inc sequence
  bne _command_token_ready
  inc sequence               ; zero terminates generic word transfers
_command_token_ready:
  lda sequence
  sta $2141
  ldx #$FFFF
_ack:
  cmp $2141
  beq _ack_ok
  dex
  bne _ack
  lda #1
  sta error
  sec
  rts
_ack_ok:
  clc
  rts

; Reads use PORT0, which the normal driver does not overwrite with status.
Peek:
  lda #15
  jsr Send
  bcc ReadResponse
  rts
ReadResponse:
  lda $2140
  pha
  lda #21
  jsr Send
  pla
  rts
Pointer:
  lda #13
  jmp Send
WriteWord:
  lda #14
  jsr Send
  bcs _word_fail
  lda param
  sta $2142
  lda param+1
  sta $2143
  stz $2141
  stz sequence
  lda #0
  jmp WaitData
_word_fail:
  rts
WaitData:
  ldx #$FFFF
_data_ack:
  cmp $2141
  beq _data_ok
  dex
  bne _data_ack
  lda #1
  sta error
  sec
  rts
_data_ok:
  clc
  rts
PlayEffect:
  stz param
  lda #7                    ; DSP pitch $0700 = native 14,000 Hz
  sta param+1
  lda #16
  jsr Send
  bcs _play_effect_return
  jsr ReadResponse
  beq _play_effect_ok
  sta error
  sec
  rts
_play_effect_ok:
  clc
_play_effect_return:
  rts
GetBusy:
  lda #APU_SFX_MASK&255
  sta param
  lda #APU_SFX_MASK>>8
  sta param+1
  jsr Peek
  and #$C0
  sta busy
  rts

; Song records: title[23], bank, cache start/end, free voice mask, padding.
SongRecord:
  rep #$20
  .ACCU 16
  and #255
  asl a
  asl a
  asl a
  asl a
.IFDEF GAME_SONG_RECORD_16
  ; The game's records have no title: 16 bytes, fields still at 23..31.
  clc
  adc #SongTable-23
.ELSE
  asl a
  clc
  adc #SongTable
.ENDIF
  sta text
  sep #$20
  .ACCU 8
  rts
LoadSong:
  sta temporary
  jsr SongRecord
  ldy #23
  lda (text),y
  cmp #255
  bne _song_available
  lda #2
  sta error
  sec
  rts
_song_available:
  sta slot_bank
  stz music_desc
  stz music_desc+1
  stz stream_active
  stz stream_patch
  lda #1
  sta mode
  stz resident_bytes
  stz resident_bytes+1
  lda loaded_song
  cmp #255
  beq _initial_ipl
  lda #12
  sta $2140                  ; reboot replies with IPL AA/BB, not runtime ACK
  inc sequence
  lda sequence
  sta $2141
_initial_ipl:
  ldx #$FFFF
_ipl_ready:
  lda $2140
  cmp #$AA
  bne _ipl_next
  lda $2141
  cmp #$BB
  beq _ipl_start
_ipl_next:
  dex
  bne _ipl_ready
  lda #3
  sta error
  sec
  rts
_ipl_start:
.IFDEF PACKED_IMAGES
  jsr UploadPacked
  lda temporary
  jsr SongRecord
  bra _new_driver_started
.ELSE
  stz ptr
  lda #2
  sta ptr+1
  lda slot_bank
  sta ptr+2
  stz $2142
  lda #2
  sta $2143
  lda #1
  sta $2141
  lda #$CC
  sta $2140
_ipl_handshake:
  cmp $2140
  bne _ipl_handshake
  ldy #0
_ipl_byte:
  lda [ptr],y
  sta $2141
  tya
  sta $2140
_ipl_echo:
  cmp $2140
  bne _ipl_echo
  iny
  cpy #$FDDE                ; $0200..$FFDD; IPL stays mapped while uploading
  bne _ipl_byte
  stz $2141
  stz $2142
  lda #4
  sta $2143
  tya
  inc a
  sta $2140
_ipl_execute_ack:
  cmp $2140
  bne _ipl_execute_ack
  stz $2140
.ENDIF
_new_driver_started:
  lda $2141
  bne _new_driver_started
  stz sequence
  lda temporary
  sta loaded_song
  sta DEBUG_LOADED
  lda #255
  sta loaded_fx
  ldy #24
  lda (text),y
  sta cache_start
  iny
  lda (text),y
  sta cache_start+1
  iny
  lda (text),y
  sta cache_end
  iny
  lda (text),y
  sta cache_end+1
  rep #$20
  .ACCU 16
  lda cache_end
  sec
  sbc cache_start
  sta cache_size
  sep #$20
  .ACCU 8
  ; Allow the initial echo clear and startup timer to finish.
  ldx #180
_runtime_wait:
  lda $2142
  and #$20
  bne _runtime_ready
  phx
  jsr VBlank
  plx
  dex
  bne _runtime_wait
  lda #4
  sta error
  sec
  rts
_runtime_ready:
  stz error
  jsr PageInit
  jsr MusicInit
  clc
  rts

; Pattern pages contain exactly the original decoded tracker events. Each
; page is self-contained; only the inactive slot is uploaded. Source samples
; and the hardware echo ring remain resident at their relocated addresses.
PageInit:
  lda loaded_song
  jsr SongRecord
  ldy #29
  lda (text),y
  sta page_desc
  iny
  lda (text),y
  sta page_desc+1
  iny
  lda (text),y
  sta page_desc+2
  stz page_order
  lda #255
  sta page_one
  lda page_desc
  ora page_desc+1
  beq _page_init_done
  ldy #8
  lda [page_desc],y
  sta page_zero
  ldy #208
  lda [page_desc],y
  rep #$20
  .ACCU 16
  and #255
  clc
  adc #8
  tay
  sep #$20
  .ACCU 8
  lda [page_desc],y
  cmp page_zero
  beq _page_init_done
  sta page_one
_page_init_done:
  rts
PageService:
  lda page_desc
  ora page_desc+1
  bne _page_enabled
  rts
_page_enabled:
  lda mode
  bne _page_playing
  rts
_page_playing:
  lda $2143
  cmp page_order
  bne _page_changed
  rts
_page_changed:
  cmp #200
  bcc _page_order_valid
  jmp PageFailure
_page_order_valid:
  sta page_order
  rep #$20
  .ACCU 16
  and #255
  clc
  adc #8
  tay
  sep #$20
  .ACCU 8
  lda [page_desc],y
  sta page_current
  cmp page_zero
  beq _page_current_zero
  cmp page_one
  beq _page_current_one
  jmp PageFailure
_page_current_zero:
  lda #1
  bra _page_target_ready
_page_current_one:
  lda #0
_page_target_ready:
  sta page_target
  lda page_order
  rep #$20
  .ACCU 16
  and #255
  clc
  adc #208
  tay
  sep #$20
  .ACCU 8
  lda [page_desc],y
  rep #$20
  .ACCU 16
  and #255
  clc
  adc #8
  tay
  sep #$20
  .ACCU 8
  lda [page_desc],y
  cmp page_zero
  beq _page_already_loaded
  cmp page_one
  bne _page_upload
_page_already_loaded:
  rts
_page_upload:
  sta page_next
  rep #$20
  .ACCU 16
  and #255
  sta temporary
  asl a
  asl a
  clc
  adc temporary
  clc
  adc #408
  tay
  sep #$20
  .ACCU 8
  lda [page_desc],y
  sta ptr
  iny
  lda [page_desc],y
  sta ptr+1
  iny
  lda [page_desc],y
  sta ptr+2
  iny
  lda [page_desc],y
  sta effect_size
  iny
  lda [page_desc],y
  sta effect_size+1
  lda page_target
  rep #$20
  .ACCU 16
  and #255
  asl a
  tay
  lda [page_desc],y
  sta param
  sta page_destination
  sep #$20
  .ACCU 8
  jsr Pointer
  jsr TransferBytes
  bcs PageFailure
  ; Publish both pointer-table bytes atomically in a single SPC handler.
  lda page_next
  rep #$20
  .ACCU 16
  and #255
  clc
  adc #$1EE8
  sta param
  sep #$20
  .ACCU 8
  jsr Pointer
  rep #$20
  .ACCU 16
  lda page_destination
  sta param
  sep #$20
  .ACCU 8
  lda #19
  jsr Send
  bcs PageFailure
  lda page_target
  beq _page_publish_zero
  lda page_next
  sta page_one
  bra _page_published
_page_publish_zero:
  lda page_next
  sta page_zero
_page_published:
  lda $2143
  cmp page_order
  bne PageFailure
  rts
PageFailure:
  lda #14
  sta error
  stz mode
  lda #4
  jmp Send

EffectRecord:
  rep #$20
  .ACCU 16
  lda effect
  and #255
  asl a
  asl a
  asl a
  clc
  adc #EffectTable
  sta text
  sep #$20
  .ACCU 8
  rts
PrepareEffect:
  lda loaded_song
  jsr SongRecord
  ldy #28
  lda (text),y
  and #$C0
  bne _effect_music_allowed
  lda #9
  sta error
  sec
  rts
_effect_music_allowed:
  lda effect
  cmp loaded_fx
  bne _new_effect
  stz error
  clc
  rts
_new_effect:
  jsr GetBusy
  beq _idle_cache
  lda #5                     ; pinned: never overwrite a playing sample
  sta error
  sec
  rts
_idle_cache:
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
  ldy #6
  lda (text),y
  sta effect_sum
  rep #$20
  .ACCU 16
  lda cache_size
  cmp effect_size
  sep #$20
  .ACCU 8
  bcs _fits_cache
  lda #6
  sta error
  sec
  rts
_fits_cache:
  ; Validate ROM source independently of the high-throughput transfer loop.
  stz check_sum
  ldy #0
_source_checksum:
  lda [ptr],y
  clc
  adc check_sum
  sta check_sum
  iny
  cpy effect_size
  bcc _source_checksum
  lda check_sum
  cmp effect_sum
  beq _source_checksum_ok
  lda #7
  sta error
  sec
  rts
_source_checksum_ok:
  lda cache_start
  sta param
  lda cache_start+1
  sta param+1
  jsr Pointer
  bcc _upload_start
  rts
_upload_start:
  stz stream_patch
  jsr TransferBytes
  bcc _transfer_complete
  rts
_transfer_complete:
  jmp _upload_checksum_ok
TransferBytes:
  rep #$20
  .ACCU 16
  lda param
  sta upload_destination
  sep #$20
  .ACCU 8
  lda #1
  sta $1F10
  stz check_sum
  ldy #0
_upload_burst:
  rep #$20
  .ACCU 16
  sty param
  lda effect_size
  sec
  sbc param
  cmp #127
  bcc _burst_bytes_known
  lda #126                    ; 14 BRR blocks per bounded transfer
_burst_bytes_known:
  ldx #0
_burst_block_count:
  inx
  sec
  sbc #9
  bne _burst_block_count
  txa
  sta param
  asl a
  clc
  adc param
  sep #$20
  .ACCU 8
  sta burst_left               ; three port transfers per BRR block
  phy
  lda #18
  jsr Send
  ply
  bcc _begin_burst_ok
  rts
_begin_burst_ok:
_upload_triple:
  lda [ptr],y
  sta $2140
  iny
  lda [ptr],y
  sta $2142
  iny
  lda [ptr],y
  sta $2143
  iny
  inc sequence
  lda sequence
  sta $2141
  ldx #$FFFF
_upload_wait_data:
  cmp $2141
  beq _upload_continue
  dex
  bne _upload_wait_data
  lda #1
  sta error
  sec
  rts
_upload_continue:
  dec burst_left
  bne _upload_triple
  cpy effect_size
  bcs _upload_done
  lda music_desc
  ora music_desc+1
  beq _upload_burst
  jsr MusicUrgent
  bcc _upload_burst
  rts
_upload_done:
  stz $1F10
  clc
  rts
_upload_checksum_ok:
  ; Update the effect directory only after its whole sample is resident.
  stz param
  lda #3
  sta param+1
  jsr Pointer
  lda cache_start
  sta param
  lda cache_start+1
  sta param+1
  jsr WriteWord
  jsr WriteWord
  lda loaded_fx
  cmp #255
  beq _first_cache_load
  inc evictions
  bne _first_cache_load
  inc evictions+1
_first_cache_load:
  lda effect
  sta loaded_fx
  sta DEBUG_EFFECT
  inc uploads
  bne _upload_counted
  inc uploads+1
_upload_counted:
  stz $1F10
  rep #$20
  .ACCU 16
  lda effect_size
  sta resident_bytes
  sep #$20
  .ACCU 8
  stz error
  clc
  rts

VerifyCache:
  lda #1
  sta $1F11
  stz check_sum
  rep #$20
  .ACCU 16
  lda cache_start
  sta saved_uploads
  sep #$20
  .ACCU 8
  ldy #0
_verify_byte:
  lda saved_uploads
  sta param
  lda saved_uploads+1
  sta param+1
  phy
  jsr Peek
  ply
  clc
  adc check_sum
  sta check_sum
  inc saved_uploads
  bne _verify_incremented
  inc saved_uploads+1
_verify_incremented:
  iny
  cpy effect_size
  bcc _verify_byte
  lda check_sum
  cmp effect_sum
  beq _verify_good
  lda #8
  sta error
  sec
  rts
_verify_good:
  stz $1F11
  clc
  rts

; Two 1008-byte halves = 2016 bytes. Each lasts 128 ms at nominal 14 kHz,
; 125.49 ms at +2% SPC clock. Detect boundaries through SPC generations;
; never infer a safe write window from a fixed CPU frame count.
; ENDX advances a generation counter; the CPU refills only the completed half.
StreamStart:
  lda music_desc
  ora music_desc+1
  beq _stream_music_allowed
  lda #$10
  sta error
  sec
  rts
_stream_music_allowed:
  jsr GetBusy
  beq _stream_idle
  lda #5
  sta error
  sec
  rts
_stream_idle:
  rep #$20
  .ACCU 16
  lda cache_size
  cmp #HALF_BYTES*2
  sep #$20
  .ACCU 8
  bcs _stream_capacity
  lda #6
  sta error
  sec
  rts
_stream_capacity:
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
  sta stream_remaining
  iny
  lda (text),y
  sta stream_remaining+1
  rep #$20
  .ACCU 16
  lda stream_remaining
  cmp #HALF_BYTES*2+1
  sep #$20
  .ACCU 8
  bcs _stream_long_sample
  jsr PrepareEffect
  bcc _stream_short_ready
  rts
_stream_short_ready:
  jmp PlayEffect
_stream_long_sample:
  lda mode
  bne _stream_music_mask
  lda #$C0
  bra _stream_mask_ready
_stream_music_mask:
  lda loaded_song
  jsr SongRecord
  ldy #28
  lda (text),y
_stream_mask_ready:
  and #$C0
  bne _stream_voice_available
  lda #9
  sta error
  sec
  rts
_stream_voice_available:
  and #$80
  bne _stream_voice_selected
  lda #$40
_stream_voice_selected:
  sta stream_mask
  ; The old resident entry ceases to be valid before its bytes are replaced.
  lda loaded_fx
  cmp #255
  beq _stream_cache_invalid
  inc evictions
  bne _stream_cache_invalid
  inc evictions+1
_stream_cache_invalid:
  lda #255
  sta loaded_fx
  stz resident_bytes
  stz resident_bytes+1
  stz stream_generation
  stz stream_final
  stz stream_half
  jsr StreamFill
  bcs _stream_start_failed
  inc stream_half
  jsr StreamFill
  bcs _stream_start_failed
  stz stream_half
  ; Start=A, loop=B until the first completed-half notification.
  stz param
  lda #3
  sta param+1
  jsr Pointer
  lda cache_start
  sta param
  lda cache_start+1
  sta param+1
  jsr WriteWord
  rep #$20
  .ACCU 16
  lda cache_start
  clc
  adc #HALF_BYTES
  sta param
  sep #$20
  .ACCU 8
  jsr WriteWord
  lda #APU_STREAM_FINAL&255
  sta param
  lda #APU_STREAM_FINAL>>8
  sta param+1
  jsr Pointer
  stz param
  stz param+1
  jsr WriteWord
  jsr StreamSetMask
  jsr PlayEffect
  bcs _stream_start_failed
  lda #1
  sta stream_active
  lda #255
  sta loaded_fx
  stz error
  clc
_stream_start_failed:
  rts

StreamSetMask:
  lda #APU_STREAM_MASK&255
  sta param
  lda #APU_STREAM_MASK>>8
  sta param+1
  jsr Pointer
  lda stream_mask
  sta param
  lda stream_generation
  sta param+1
  jmp WriteWord

StreamDestination:
  rep #$20
  .ACCU 16
  lda cache_start
  ldx stream_half
  txa
  and #255
  beq _stream_first_half
  lda cache_start
  clc
  adc #HALF_BYTES
  bra _stream_destination_ready
_stream_first_half:
  lda cache_start
_stream_destination_ready:
  sta stream_destination
  sta param
  sep #$20
  .ACCU 8
  rts
StreamFill:
  jsr StreamDestination
  jsr Pointer
  rep #$20
  .ACCU 16
  lda stream_remaining
  cmp #HALF_BYTES+1
  bcc _stream_final_half
  lda #HALF_BYTES
  sta effect_size
  lda #HALF_BYTES-9
  sta stream_patch_at
  sep #$20
  .ACCU 8
  lda #1
  sta stream_patch
  bra _stream_fill_half
_stream_final_half:
  sta effect_size
  sep #$20
  .ACCU 8
  stz stream_patch
  lda #1
  sta stream_final
_stream_fill_half:
  jsr TransferBytes
  bcs _stream_fill_failed
  lda stream_patch
  beq _stream_header_patched
  rep #$20
  .ACCU 16
  lda stream_destination
  clc
  adc stream_patch_at
  sta param
  sep #$20
  .ACCU 8
  jsr Pointer
  ldy stream_patch_at
  lda [ptr],y
  ora #3
  sta param
  iny
  lda [ptr],y
  sta param+1
  jsr WriteWord
  bcs _stream_fill_failed
_stream_header_patched:
  rep #$20
  .ACCU 16
  lda ptr
  clc
  adc effect_size
  sta ptr
  sep #$20
  .ACCU 8
  bcc _stream_source_advanced
  inc ptr+2
_stream_source_advanced:
  rep #$20
  .ACCU 16
  lda stream_remaining
  sec
  sbc effect_size
  sta stream_remaining
  sep #$20
  .ACCU 8
  clc
_stream_fill_failed:
  rts

StreamReadGeneration:
  lda #APU_STREAM_GENERATION&255
  sta param
  lda #APU_STREAM_GENERATION>>8
  sta param+1
  jmp Peek
StreamService:
  lda stream_active
  bne _stream_service_active
  rts
_stream_service_active:
  cmp #2
  bne _stream_running
  jsr GetBusy
  bne _stream_service_return
  jsr StreamReadGeneration
  pha
  sec
  sbc stream_generation
  clc
  adc stream_boundaries
  sta stream_boundaries
  bcc _stream_final_counted
  inc stream_boundaries+1
_stream_final_counted:
  pla
  sta stream_generation
  stz stream_active
_stream_service_return:
  rts
_stream_running:
  jsr StreamReadGeneration
  cmp stream_generation
  beq _stream_service_return
  sec
  sbc stream_generation
  cmp #1
  beq _stream_single_boundary
  lda #1
  sta $1F16
  jmp StreamUnderrun
_stream_single_boundary:
  inc stream_generation
  inc stream_boundaries
  bne _stream_boundary_counted
  inc stream_boundaries+1
_stream_boundary_counted:
_stream_refill:
  jsr StreamDestination
  ; Loop to the completed half when the current half finishes.
  lda #2
  sta param
  lda #3
  sta param+1
  jsr Pointer
  lda stream_destination
  sta param
  lda stream_destination+1
  sta param+1
  jsr WriteWord
  jsr StreamFill
  bcc _stream_filled_ok
  lda #2
  sta $1F16
  jmp StreamUnderrun
_stream_filled_ok:
  lda stream_half
  eor #1
  sta stream_half
  jsr StreamReadGeneration
  cmp stream_generation
  beq _stream_refill_done
  sta $1F17
  lda stream_generation
  sta $1F18
  lda #3
  sta $1F16
  jmp StreamUnderrun
_stream_refill_done:
  lda stream_final
  beq _stream_not_final
  ; Arm completion on the SPC itself: the final short packet may finish
  ; between two CPU frame polls. Do not misreport that as an underrun.
  lda #APU_STREAM_FINAL&255
  sta param
  lda #APU_STREAM_FINAL>>8
  sta param+1
  jsr Pointer
  lda stream_generation
  clc
  adc #2
  sta param
  stz param+1
  jsr WriteWord
  lda #2
  sta stream_active
_stream_not_final:
  rts
StreamUnderrun:
  inc stream_underruns
  bne _stream_underrun_counted
  inc stream_underruns+1
_stream_underrun_counted:
  lda #12
  sta error
  stz stream_active
  lda #17
  jmp Send

; CPU protocol/cache self-test. Audible fidelity is qualified separately.
SelfTest:
  stz RESULT
  stz error
  stz uploads
  stz uploads+1
  stz evictions
  stz evictions+1
  stz stream_underruns
  stz stream_underruns+1
  stz stream_boundaries
  stz stream_boundaries+1
  lda #1
  sta STAGE
  lda #0                    ; Access: two free effect voices
  jsr LoadSong
  bcc _test_song_ok
  jmp TestFail
_test_song_ok:
  inc STAGE
  lda #JUMP_INDEX
  sta effect
  jsr PrepareEffect
  bcs _test_fail_near
  jsr VerifyCache
  bcs _test_fail_near
  inc STAGE
  jsr PlayEffect
  jsr PlayEffect
  jsr GetBusy
  cmp #$C0
  beq _test_shared
  lda #9
  sta error
_test_fail_near:
  jmp TestFail
_test_shared:
  inc STAGE
  lda #HURT_INDEX
  sta effect
  jsr PrepareEffect
  bcc _test_should_pin
  lda error
  cmp #5
  beq _test_pin_ok
_test_should_pin:
  lda #10
  sta error
  jmp TestFail
_test_pin_ok:
  inc STAGE
  ldx #64
_test_wait_fx:
  phx
  jsr VBlank
  plx
  dex
  bne _test_wait_fx
  jsr PrepareEffect
  bcs _test_fail_near
  jsr VerifyCache
  bcs _test_fail_near
  inc STAGE
  lda #LARGE_INDEX
  sta effect
  jsr PrepareEffect
  bcc _test_should_reject
  lda error
  cmp #6
  beq _test_large_ok
_test_should_reject:
  lda #11
  sta error
  jmp TestFail
_test_large_ok:
  inc STAGE
  lda #4
  jsr Send
  bcs _test_fail_near
  stz mode
  inc STAGE
  jsr TestStream
  bcc _test_stream_solo_ok
  jmp TestFail
_test_stream_solo_ok:
  inc STAGE
  lda #0
  jsr LoadSong
  bcc _test_stream_music_loaded
  jmp TestFail
_test_stream_music_loaded:
  jsr TestStream
  bcc _test_stream_music_ok
  jmp TestFail
_test_stream_music_ok:
  stz error
  lda #$55
  sta RESULT
  rts
TestStream:
  lda #LARGE_INDEX
  sta effect
  jsr StreamStart
  bcs _test_stream_return
  ldx #600
_test_stream_service:
  phx
  jsr StreamService
  jsr VBlank
  plx
  lda error
  bne _test_stream_failed
  lda stream_active
  beq _test_stream_complete
  dex
  bne _test_stream_service
  lda #13
  sta error
_test_stream_failed:
  sec
  rts
_test_stream_complete:
  lda stream_underruns
  ora stream_underruns+1
  bne _test_stream_failed
  clc
_test_stream_return:
  rts
TestFail:
  lda error
  sta FAILCODE
  lda #$EE
  sta RESULT
  rts

; Build the entire tilemap in WRAM while the previous frame remains visible.
; Present copies it during VBlank. Forced blank here used to hide the top
; portion of every frame while the CPU rebuilt the screen.
Draw:
  rep #$20
  .ACCU 16
  lda #32
  ldx #0
_clear_screen:
  sta.l $7E2000,x
  inx
  inx
  cpx #2048
  bne _clear_screen
  sep #$20
  .ACCU 8
  ldx #$7821
  ldy #Title
  jsr Print
  ldx #$7861
  ldy #Controls1
  jsr Print
  ldx #$7881
  ldy #Controls2
  jsr Print
  ldx #$78A1
  ldy #Controls3
  jsr Print
  ldx #$78C1
  ldy #StreamControls
  jsr Print
  lda song
  jsr SongRecord
  ldx #$78E1
  jsr SetDrawCursor
  ldy #0
_song_title:
  lda (text),y
  jsr Character
  iny
  cpy #23
  bne _song_title
  ldy #23
  lda (text),y
  cmp #255
  bne _draw_ready
  ldx #$7901
  ldy #Blocked
  jsr Print
  bra _draw_effect
_draw_ready:
  ldx #$7901
  ldy #29
  lda (text),y
  iny
  ora (text),y
  beq _draw_resident
  ldy #PagedReady
  jsr Print
  bra _draw_effect
_draw_resident:
  ldy #Ready
  jsr Print
_draw_effect:
  ldx #$7941
  ldy #EffectLabel
  jsr Print
  jsr EffectRecord
  ldy #5
  lda (text),y
  jsr Hex
  ldx #$7981
  ldy #CacheLabel
  jsr Print
  lda cache_size+1
  jsr Hex
  lda cache_size
  jsr Hex
  ldx #$79C1
  ldy #CountLabel
  jsr Print
  lda uploads+1
  jsr Hex
  lda uploads
  jsr Hex
  lda #32
  jsr Character
  lda evictions+1
  jsr Hex
  lda evictions
  jsr Hex
  ldx #$7A01
  ldy #ErrorLabel
  jsr Print
  lda error
  jsr Hex
  ldx #$7A41
  ldy #TestLabel
  jsr Print
  lda RESULT
  jsr Hex
  lda #32
  jsr Character
  lda STAGE
  jsr Hex
  ldx #$7A81
  ldy #Footnote
  jsr Print
  ldx #$7AC1
  ldy #ActiveLabel
  jsr Print
  lda loaded_song
  jsr SongRecord
  ldy #0
_active_title:
  lda (text),y
  jsr Character
  iny
  cpy #23
  bne _active_title
  ldx #$7B01
  ldy #StreamLabel
  jsr Print
  lda stream_active
  jsr Hex
  lda #32
  jsr Character
  lda stream_boundaries+1
  jsr Hex
  lda stream_boundaries
  jsr Hex
  lda #32
  jsr Character
  lda stream_underruns+1
  jsr Hex
  lda stream_underruns
  jsr Hex
  ldx #$7B21
  ldy #UsedLabel
  jsr Print
  lda stream_active
  beq _used_resident
  lda #(HALF_BYTES*2)>>8
  jsr Hex
  lda #(HALF_BYTES*2)&255
  jsr Hex
  bra _used_done
_used_resident:
  lda resident_bytes+1
  jsr Hex
  lda resident_bytes
  jsr Hex
_used_done:
  ldx #$7B41
  ldy #PageLabel
  jsr Print
  lda page_order
  jsr Hex
  lda #32
  jsr Character
  lda page_zero
  jsr Hex
  lda #32
  jsr Character
  lda page_one
  jsr Hex
  lda loaded_song
  sta DEBUG_LOADED
  lda loaded_fx
  sta DEBUG_EFFECT
  lda error
  sta DEBUG_ERROR
  rep #$20
  .ACCU 16
  lda uploads
  sta DEBUG_UPLOADS
  lda evictions
  sta DEBUG_EVICTIONS
  lda stream_underruns
  sta $1F12
  lda stream_boundaries
  sta $1F14
  sep #$20
  .ACCU 8
  rts
Present:
  ; DMA channel 0 is owned by this standalone harness. 2048 bytes take
  ; about 0.77 ms, inside NTSC VBlank after automatic joypad reading.
  rep #$20
  .ACCU 16
  lda #$7800
  sta $2116
  lda #$2000
  sta $4302
  lda #2048
  sta $4305
  sep #$20
  .ACCU 8
  lda #1
  sta $4300
  lda #$18
  sta $4301
  lda #$7E
  sta $4304
  lda #1
  sta $420B
  rts
SetDrawCursor:
  rep #$20
  .ACCU 16
  txa
  sec
  sbc #$7800
  asl a
  sta draw_cursor
  sep #$20
  .ACCU 8
  rts
Print:
  jsr SetDrawCursor
  sty text
  ldy #0
_print_loop:
  lda (text),y
  beq _print_end
  jsr Character
  iny
  bra _print_loop
_print_end:
  rts
Character:
  phx
  ldx draw_cursor
  sta.l $7E2000,x
  inx
  inx
  stx draw_cursor
  plx
  rts
Hex:
  pha
  xba
  lda #0
  xba
  lsr a
  lsr a
  lsr a
  lsr a
  tax
  lda.w HexDigits,x
  jsr Character
  pla
  and #15
  xba
  lda #0
  xba
  tax
  lda.w HexDigits,x
  jmp Character
HexDigits: .DB "0123456789ABCDEF"
Title: .DB "CAVE STORY SOUND ENGINE TEST",0
Controls1: .DB "UP/DOWN SONG A PLAY START TEST",0
Controls2: .DB "LEFT/RIGHT FX B PLAY SEL SOLO",0,0,0,0
Controls3: .DB "X STOP MUSIC Y STOP FX",0
StreamControls: .DB "L STREAM FX R STREAM LIGHTNING",0
Ready: .DB "SONG AVAILABLE",0
PagedReady: .DB "PAGED SONG AVAILABLE",0
Blocked: .DB "BLOCKED: ADAPTATION PENDING",0
EffectLabel: .DB "SFX ID: ",0
CacheLabel: .DB "CACHE CAPACITY HEX: ",0
CountLabel: .DB "UPLOADS/EVICTIONS: ",0
ErrorLabel: .DB "ERROR HEX: ",0
TestLabel: .DB "PROTOCOL TEST/STEP: ",0
Footnote: .DB "05 PINNED  06 DOES NOT FIT",0
ActiveLabel: .DB "LOADED: ",0
StreamLabel: .DB "STR/WRAPS/LOST: ",0
UsedLabel: .DB "VALID SAMPLE BYTES HEX: ",0
PageLabel: .DB "ORDER/PAGES: ",0
.INCLUDE "music_stream.inc"
.IFDEF PACKED_IMAGES
.INCLUDE "load_packed.inc"
.INCLUDE "packed_table.inc"
.ENDIF
.INCLUDE "tables.inc"
.ENDS
.INCLUDE "music_entries.inc"
.ORG $FFC0
.SECTION "HEADER" FORCE
  .DB "CAVE STORY AUDIO TEST"
  .DB $31,$00,$0C,$00,$01,$00,$00
  .DW $FFFF,$0000
.ENDS
.ORG $FFE0
.SECTION "VECTORS" FORCE
  .DW 0,0,Reset,Reset,Reset,Reset,0,Reset
  .DW 0,0,Reset,0,Reset,Reset,Reset,Reset
.ENDS
.INCLUDE "banks.inc"
