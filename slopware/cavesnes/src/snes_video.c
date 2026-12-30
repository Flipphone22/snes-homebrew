#include "snes_video.h"
#include "stage.h"
#include "vdp.h"
#include "snes_regs_xc.h"
#include "snes_limits.h"
#include <string.h>

uint8_t snes_stage_dirty[64];
uint8_t snes_stage_pending;
uint8_t snes_stage_rows[64];
uint8_t snes_stage_head,snes_stage_tail;
uint8_t snes_stage_columns[CS_STAGE_COLUMNS],snes_stage_column_count;
uint16_t cs_stage_upload_bytes;
uint8_t cs_stage_upload_calls;

void snes_stage_mark_all(void) {
    uint8_t row;
    for(row=0;row<64;++row) {
        snes_stage_rows[row]=row;
        snes_stage_dirty[row]=1;
    }
    snes_stage_head=snes_stage_tail=0;
    snes_stage_pending=64;
    snes_stage_column_count=0;
}
void snes_stage_mark_column(uint8_t column) {
    uint8_t i;
    for(i=0;i<snes_stage_column_count;i++) if(snes_stage_columns[i]==column) return;
    if(i==CS_STAGE_COLUMNS) {
        for(i=0;i<32;i++) snes_stage_mark_tile((uint16_t)((column&32)+i)*32);
        return;
    }
    snes_stage_columns[i]=column;snes_stage_column_count=i+1;
}
/* VBlank time of one column, in bytes of DMA. */
#define COLUMN_BYTES 320u
#ifdef CS_NATIVE_ASM_HOTSPOTS
void cs_stage_upload_column_asm(uint16_t offset); /* port/native/collide_hotspots.S */
#endif
static void upload_column(uint8_t column) {
    uint16_t offset=(uint16_t)(column&32)*32+(column&31);
#ifdef CS_NATIVE_ASM_HOTSPOTS
    _Static_assert(CS_VRAM_STAGE_MAP_WORD==0x6000u,"column upload assembly");
    cs_stage_upload_column_asm(offset);
#else
    REG_VMAIN=0x81; /* a word, then one row down */
    REG_VMADD=CS_VRAM_STAGE_MAP_WORD+offset;
    for(uint8_t row=0;row<32;row++,offset+=32) REG_VMDATA=map_buffer_bg1[offset];
#endif
}

/* The scanline being drawn; region receives STAT78 (bit 4: PAL). */
static uint16_t beam_line(uint8_t *region) {
    uint16_t line;
#ifdef CS_NATIVE65816
    uint8_t saved_lock;
    volatile uint8_t *const audio_lock=(volatile uint8_t *)(uint32_t)0x0308;
#endif
    /* STAT78 resets the counter read flip-flops. WRIO bit 7 is enabled by
       initSNES, so SLHV latches the current beam position. */
#ifdef CS_NATIVE65816
    saved_lock=*audio_lock;*audio_lock=1;
#endif
    *region=REG_STAT78;
    (void)REG_SLHV;
    line=REG_OPVCT;
    if(REG_OPVCT&1) line+=256;
#ifdef CS_NATIVE65816
    *audio_lock=saved_lock;
#endif
    return line;
}
uint16_t snes_video_line(void) {uint8_t region;return beam_line(&region);}
/* Whether a transfer fits in a VBlank that has just begun: from line 225,
 * and a few lines for an audio interrupt. */
uint8_t snes_video_fits_blank(uint16_t bytes) {
    uint8_t region;
    (void)beam_line(&region);
    return snes_vblank_fits(229,bytes,(region&0x10)?312:262);
}

uint8_t snes_video_can_upload(uint16_t bytes) {
    uint8_t region;
    uint16_t line;
    if(!snes_display_enabled) return 1;
    if(!(REG_HVBJOY&0x80)) return 0;
    line=beam_line(&region);
    return snes_vblank_fits(line,bytes,(region&0x10)?312:262);
}

/* Most frames have nothing queued: the work is apart, for a short way out. */
#define SELDOM __attribute__((noinline))
static SELDOM uint16_t take_queue(StageMapRuns *runs) {
    /* The rows of each half, relative to its first queued row: the map repeats
     * after 32 rows, and a view moving down goes on from row 31 to row 0. */
    int8_t low[2]={0,0},high[2]={0,0};
    uint16_t bytes=0;
    for(;snes_stage_pending;--snes_stage_pending) {
        uint8_t row=snes_stage_rows[snes_stage_head],half=row>>5;
        int8_t away;
        snes_stage_head=(snes_stage_head+1)&63;
        snes_stage_dirty[row]=0;
        row&=31;
        if(!runs->count[half]) {runs->first[half]=row;runs->count[half]=1;}
        away=(int8_t)((row-runs->first[half]+16)&31)-16;
        if(away<low[half]) low[half]=away;
        if(away>high[half]) high[half]=away;
    }
    for(uint8_t half=0;half<2;half++) {
        if(!runs->count[half]) continue;
        runs->first[half]=(runs->first[half]+low[half])&31;
        runs->count[half]=high[half]-low[half]+1;
        bytes+=((uint16_t)runs->count[half]<<6)+256;
    }
    runs->columns=snes_stage_column_count;
    for(uint8_t i=0;i<runs->columns;i++) {
        runs->column[i]=snes_stage_columns[i];
        bytes+=COLUMN_BYTES;
    }
    snes_stage_column_count=0;
    return bytes;
}
uint16_t stage_map_take(StageMapRuns *runs) {
    runs->count[0]=runs->count[1]=runs->columns=0;
    return snes_stage_pending|snes_stage_column_count?take_queue(runs):0;
}
/* Scanlines left of this VBlank. */
static uint8_t blank_lines_left(void) {
    uint8_t region;uint16_t line,end;
    if(!(REG_HVBJOY&0x80)) return 0;
    line=beam_line(&region);
    end=(region&0x10)?312:262;
    return line<225||line>=end?0:end-line;
}
/* The map comes after everything else in the VBlank, in pieces as far as the
 * time goes. A piece the VBlank ended on (an audio interrupt may come
 * between) did not arrive. What is missing goes back into the queue: the map
 * is drawn ahead of the view, so it may come a frame later. */
static SELDOM void upload_runs(const StageMapRuns *runs) {
    uint8_t time;
#ifdef CS_NATIVE65816
    uint8_t ready=0; /* the DMA channel is set up for rows */
#endif
    for(uint8_t i=0;i<runs->columns;i++) {
        /* Three lines, and two for an interrupt. */
        if(blank_lines_left()>5) {
            upload_column(runs->column[i]);
            if(REG_HVBJOY&0x80) {++cs_stage_upload_calls;continue;}
        }
        snes_stage_mark_column(runs->column[i]);
    }
    for(uint8_t half=0;half<2;half++) {
        uint8_t row=runs->first[half],left=runs->count[half];
        while(left) {
            uint8_t rows=left,fit;
            uint16_t first=(uint16_t)(half*32+row)<<5,bytes;
            if(rows>32-row) rows=32-row;
            /* A row's 64 bytes take 3/8 of a line, the rest of the piece less
             * than one, and an interrupt may take two. */
            time=blank_lines_left();
            if(time<4) break;
            fit=((uint16_t)(time-3)*5)>>1;
            if(rows>fit) rows=fit;
            bytes=(uint16_t)rows<<6;
#ifdef CS_NATIVE65816
            /* dmaCopyVram takes five lines, as much as thirteen rows. */
            if(!ready) {
                REG_VMAIN=0x80;REG_DMAP0=1;REG_BBAD0=0x18;
                REG_A1B0=(uint8_t)((uint32_t)(uintptr_t)map_buffer_bg1>>16);
                ready=1;
            }
            REG_VMADD=CS_VRAM_STAGE_MAP_WORD+first;
            REG_A1T0=(uint16_t)(uintptr_t)(map_buffer_bg1+first);
            REG_DAS0=bytes;
            REG_MDMAEN=1;
#else
            dmaCopyVram(map_buffer_bg1+first,CS_VRAM_STAGE_MAP_WORD+first,bytes);
#endif
            if(!(REG_HVBJOY&0x80)) break;
            row=(row+rows)&31;left-=rows;
            cs_stage_upload_bytes+=bytes;++cs_stage_upload_calls;
        }
        for(;left;left--,row=(row+1)&31) snes_stage_mark_tile((uint16_t)(half*32+row)<<5);
    }
}
void stage_upload_map_runs(const StageMapRuns *runs) {
    if(runs->columns|runs->count[0]|runs->count[1]) upload_runs(runs);
}
/* What the next stage_upload_map sends: collected before the VBlank, which is
 * too short to do it there. */
static StageMapRuns next_runs;
void stage_map_prepare(void) {(void)stage_map_take(&next_runs);}
void stage_upload_map(void) {
    cs_stage_upload_bytes=0;
    cs_stage_upload_calls=0;
    if(snes_display_enabled) stage_upload_map_runs(&next_runs);
    else {
        /* All of it goes up, whatever is queued. */
        for(uint8_t row=0;row<64;row++) snes_stage_dirty[row]=0;
        snes_stage_tail=snes_stage_head;
        snes_stage_pending=snes_stage_column_count=0;
        dmaCopyVram(map_buffer_bg1,CS_VRAM_STAGE_MAP_WORD,CS_VRAM_STAGE_MAP_BYTES);
        cs_stage_upload_bytes=CS_VRAM_STAGE_MAP_BYTES;
        cs_stage_upload_calls=1;
    }
    next_runs.columns=next_runs.count[0]=next_runs.count[1]=0;
}
