; One native music voice retains an immutable attack and streams exact BRR
; tail/loop blocks through four 270-byte slots. No SFX voice is stolen.
.DEFINE MUSIC_MODE 16
.DEFINE MUSIC_BLOCKS 17
.DEFINE MUSIC_BURSTS 18
.DEFINE MUSIC_COUNT 19
.DEFINE MUSIC_SIZE 23
.DEFINE MUSIC_ENTRIES_OFFSET 25
.DEFINE MUSIC_RESIDENT_COUNT 28
MusicInit:
  rep #$20
  .ACCU 16
  lda loaded_song
  and #255
  asl a
  tax
  lda.w MusicTable,x
  sta music_desc
  sep #$20
  .ACCU 8
  stz music_generation
  stz music_started
  lda #2
  sta music_deadline
  lda #3
  sta music_backlog_limit
  lda #4
  sta music_slots
  sta music_chunk
  stz music_chunk+1
  sta music_prefill
  lda #1
  sta music_next_half
  lda music_desc
  ora music_desc+1
  beq _music_init_done
  ldy #MUSIC_MODE
  lda (music_desc),y
  cmp #128
  bne _music_init_native
  inc music_started
  inc music_started
  stz music_next_half
  lda #8
  sta music_slots
  sta music_prefill
  sta music_chunk
  sta music_backlog_limit
  lda #7
  sta music_deadline
_music_init_native:
  ldy #MUSIC_ENTRIES_OFFSET
  lda (music_desc),y
  sta music_entries
  iny
  lda (music_desc),y
  sta music_entries+1
  iny
  lda (music_desc),y
  sta music_entries+2
  ldx #0
  ldy #0
_music_init_cache:
  lda [music_entries],y
  sta music_cache,x
  iny
  inx
  cpx #24
  bcc _music_init_cache
  ldy #MUSIC_BLOCKS
  lda (music_desc),y
  rep #$20
  .ACCU 16
  and #255
  sta music_burst_size
  asl a
  asl a
  asl a
  clc
  adc music_burst_size
  sta music_burst_size
  sep #$20
  .ACCU 8
  lda $2140
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  sta music_trigger
_music_init_done:
  rts

MusicService:
  lda music_desc
  ora music_desc+1
  bne _music_enabled
  rts
_music_enabled:
  lda mode
  bne _music_playing
  rts
_music_playing:
  lda $2140
  sta music_snapshot
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  cmp music_trigger
  beq _music_same_note
  sta music_trigger
  stz music_generation
  stz music_started
  lda #1
  sta music_chunk
  stz music_chunk+1
  sta music_prefill
  lda #1
  sta music_next_half
  ldy #MUSIC_MODE
  lda (music_desc),y
  cmp #128
  bne _music_same_note
  inc music_started
  inc music_started
  stz music_next_half
_music_same_note:
  lda music_prefill
  cmp music_slots
  bcs _music_prefilled
  sta music_half
  jsr MusicFill
  bcc _music_prefill_ok
  jmp MusicFailure
_music_prefill_ok:
  inc music_prefill
  rts
_music_prefilled:
  lda music_snapshot
  and #31
  cmp music_generation
  bne _music_boundary
  rts
_music_boundary:
  sec
  sbc music_generation
  and #31
  cmp music_backlog_limit
  bcc _music_single_boundary
  lda #1
  sta $1F19
  jmp MusicFailure
_music_single_boundary:
  inc music_generation
  lda music_generation
  and #31
  sta music_generation
  lda music_started
  cmp #2
  bcs _music_refill
  inc music_started
  jmp MusicService
_music_refill:
  lda music_next_half
  sta music_half
  jsr MusicFill
  bcc _music_refill_ok
  jmp MusicFailure
_music_refill_ok:
  inc music_next_half
  lda music_next_half
  cmp music_slots
  bcc _music_half_wrapped
  ldy #MUSIC_MODE
  lda (music_desc),y
  cmp #128
  beq _music_bus_wrap
  lda #1
  bra _music_half_wrapped
_music_bus_wrap:
  lda #0
_music_half_wrapped:
  sta music_next_half
  lda $2140
  sta music_snapshot
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  cmp music_trigger
  bne _music_restart
  lda music_snapshot
  and #31
  sec
  sbc music_generation
  and #31
  cmp music_deadline
  bcc _music_restart
  lda #4
  sta $1F19
  jmp MusicFailure
_music_restart:
  jmp MusicService

MusicDestination:
  lda music_half
  rep #$20
  .ACCU 16
  and #255
  asl a
  tay
  lda (music_desc),y
  sta param
  sep #$20
  .ACCU 8
  rts

MusicFill:
  rep #$20
  .ACCU 16
  lda music_chunk
  sta temporary
  asl a
  clc
  adc temporary
  tay
  sep #$20
  .ACCU 8
  lda [music_entries],y
  sta ptr
  iny
  lda [music_entries],y
  sta ptr+1
  iny
  lda [music_entries],y
  sta ptr+2
  rep #$20
  .ACCU 16
  lda music_half
  and #255
  sta music_cache_index
  asl a
  clc
  adc music_cache_index
  sta music_cache_index
  tax
  sep #$20
  .ACCU 8
  lda music_cache,x
  cmp ptr
  bne _music_upload_needed
  lda music_cache+1,x
  cmp ptr+1
  bne _music_upload_needed
  lda music_cache+2,x
  cmp ptr+2
  bne _music_upload_needed
  jmp _music_fill_advance
_music_upload_needed:
  jsr MusicFindResident
  bcs _music_no_resident
  rep #$20
  .ACCU 16
  lda param
  pha
  ldy #MUSIC_SIZE
  lda (music_desc),y
  sta effect_size
  sep #$20
  .ACCU 8
  jsr MusicDestination
  jsr Pointer
  rep #$20
  .ACCU 16
  pla
  sta param
  sep #$20
  .ACCU 8
  bcc _music_copy_ready
  rts
_music_copy_ready:
  ldy #MUSIC_BURSTS
  lda (music_desc),y
  sta music_resident_left
  lda #1
  sta $1F1A
_music_copy_burst:
  lda #22
  jsr Send
  bcc _music_copy_next
  rts
_music_copy_next:
  rep #$20
  .ACCU 16
  lda param
  clc
  adc music_burst_size
  sta param
  sep #$20
  .ACCU 8
  dec music_resident_left
  bne _music_copy_burst
  stz $1F1A
  jmp _music_cache_commit
_music_no_resident:
  ldx music_cache_index
  lda music_cache,x
  sta music_previous
  lda music_cache+1,x
  sta music_previous+1
  lda music_cache+2,x
  sta music_previous+2
  rep #$20
  .ACCU 16
  ldy #MUSIC_SIZE
  lda (music_desc),y
  sta effect_size
  ldy #MUSIC_BLOCKS
  lda (music_desc),y
  pha
  and #255
  sta music_run_blocks
  pla
  xba
  and #255
  cmp #2
  bne _music_blocks_ready
  asl music_run_blocks
_music_blocks_ready:
  sep #$20
  .ACCU 8
  jsr MusicChangedRange
  bcc _music_has_changes
  jmp _music_cache_commit
_music_has_changes:
  lda #1
  sta $1F1A
  ldy music_run_start
_music_begin_burst:
  phy
  jsr MusicDestination
  ply
  rep #$20
  .ACCU 16
  tya
  clc
  adc param
  sta param
  sep #$20
  .ACCU 8
  jsr Pointer
  bcc _music_pointer_ready
  rts
_music_pointer_ready:
  rep #$20
  .ACCU 16
  lda music_run_blocks
  cmp #256
  bcc _music_burst_count_ready
  lda #255
_music_burst_count_ready:
  sta param
  asl a
  asl a
  asl a
  clc
  adc param
  sta temporary
  tya
  clc
  adc temporary
  sta temporary
  lda music_run_blocks
  sec
  sbc param
  sta music_run_blocks
  sep #$20
  .ACCU 8
  lda #18
  jsr Send
  bcs _music_fill_return
_music_upload_triple:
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
_music_wait_data:
  cmp $2141
  beq _music_data_ready
  dex
  bne _music_wait_data
  lda #1
  sta error
  sec
  rts
_music_data_ready:
  cpy temporary
  bcc _music_upload_triple
  rep #$20
  .ACCU 16
  lda music_run_blocks
  sep #$20
  .ACCU 8
  beq _music_upload_done
  jmp _music_begin_burst
_music_upload_done:
  stz $1F1A
_music_cache_commit:
  ldx music_cache_index
  lda ptr
  sta music_cache,x
  lda ptr+1
  sta music_cache+1,x
  lda ptr+2
  sta music_cache+2,x
_music_fill_advance:
  rep #$20
  .ACCU 16
  inc music_chunk
  ldy #MUSIC_COUNT
  lda (music_desc),y
  cmp music_chunk
  bne _music_fill_ok
  iny
  iny
  lda (music_desc),y
  sta music_chunk
_music_fill_ok:
  sep #$20
  .ACCU 8
  clc
_music_fill_return:
  rts

; Compare the ROM body last uploaded to this slot with the requested body.
; Only unchanged complete BRR blocks at the two ends are omitted. The DSP
; receives exactly the full requested byte sequence, including filter flags.
MusicChangedRange:
  rep #$20
  .ACCU 16
  stz music_run_start
  lda effect_size
  sta music_run_end
  sep #$20
  .ACCU 8
  ldy #0
_music_scan_front:
  ldx #9
_music_compare_front:
  lda [ptr],y
  cmp [music_previous],y
  bne _music_scan_back
  iny
  dex
  bne _music_compare_front
  rep #$20
  .ACCU 16
  lda music_run_start
  clc
  adc #9
  sta music_run_start
  dec music_run_blocks
  sep #$20
  .ACCU 8
  bne _music_scan_front
  sec
  rts
_music_scan_back:
  rep #$20
  .ACCU 16
  lda music_run_end
  sec
  sbc #9
  tay
  sep #$20
  .ACCU 8
  ldx #9
_music_compare_back:
  lda [ptr],y
  cmp [music_previous],y
  bne _music_range_ready
  iny
  dex
  bne _music_compare_back
  rep #$20
  .ACCU 16
  lda music_run_end
  sec
  sbc #9
  sta music_run_end
  dec music_run_blocks
  sep #$20
  .ACCU 8
  bra _music_scan_back
_music_range_ready:
  clc
  rts

MusicFindResident:
  ldy #MUSIC_RESIDENT_COUNT
  lda (music_desc),y
  sta music_resident_left
  beq _music_resident_absent
  iny
  rep #$20
  .ACCU 16
  lda (music_desc),y
  sta music_resident_table
  sep #$20
  .ACCU 8
  ldy #0
_music_resident_search:
  tyx
  lda (music_resident_table),y
  cmp ptr
  bne _music_resident_skip
  iny
  lda (music_resident_table),y
  cmp ptr+1
  bne _music_resident_skip
  iny
  lda (music_resident_table),y
  cmp ptr+2
  bne _music_resident_skip
  iny
  rep #$20
  .ACCU 16
  lda (music_resident_table),y
  sta param
  sep #$20
  .ACCU 8
  clc
  rts
_music_resident_skip:
  rep #$20
  .ACCU 16
  txa
  clc
  adc #5
  tay
  sep #$20
  .ACCU 8
  dec music_resident_left
  bne _music_resident_search
_music_resident_absent:
  sec
  rts

; Pattern uploads may yield between bounded bursts. Keep their source and
; destination state separate from the higher-priority BRR ring refill.
MusicUrgent:
  lda music_prefill
  cmp music_slots
  bcc _music_urgent
  lda $2140
  and #31
  cmp music_generation
  bne _music_urgent
  lda $2140
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  cmp music_trigger
  bne _music_urgent
  clc
  rts
_music_urgent:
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
  sep #$20
  .ACCU 8
  lda ptr+2
  pha
  lda check_sum
  pha
  jsr MusicService
  pla
  sta check_sum
  pla
  sta ptr+2
  rep #$20
  .ACCU 16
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
  bne _music_urgent_failed
  rep #$20
  .ACCU 16
  tya
  clc
  adc upload_destination
  sta param
  sep #$20
  .ACCU 8
  jmp Pointer
_music_urgent_failed:
  sec
  rts

MusicFailure:
  ; A tracker retrigger resets the generation while a bounded upload may
  ; still be completing. Its immutable attack gives us time to restart.
  lda $2140
  lsr a
  lsr a
  lsr a
  lsr a
  lsr a
  cmp music_trigger
  beq _music_real_failure
  jmp MusicService
_music_real_failure:
  lda #15
  sta error
  stz mode
  lda #4
  jsr Send
  rts
