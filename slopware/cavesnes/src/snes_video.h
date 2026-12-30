#ifndef CS_SNES_VIDEO_H
#define CS_SNES_VIDEO_H
#include "common.h"

/* VRAM API addresses are words. Sizes and this ownership map use bytes. */
#define CS_VRAM_OBJ_WORD       0x0000u
#define CS_VRAM_OBJ_BYTES      0x4000u
#define CS_VRAM_STAGE_WORD     0x2000u
#define CS_VRAM_STAGE_BYTES    0x4000u
#define CS_VRAM_BACK_WORD      0x4000u
#define CS_VRAM_BACK_BYTES     0x3000u
/* Exclusive Black Space Core profile: BACK + console font/fade + unused gap.
 * BG3 console pixels are hidden while borrowed and restored before reuse. */
#define CS_VRAM_CORE_WORD      0x4000u
#define CS_VRAM_CORE_BYTES     0x4000u
#define CS_VRAM_CORE_TILE_BYTES 0x4000u
/* Ring3 uploads4480 stage bytes at0x4000. Its unused0x6000..0x67ff
 * holds the alternate map only in this exclusive profile. */
#define CS_VRAM_CORE_MAP_B_WORD 0x3000u
#define CS_VRAM_FONT_BASE_WORD 0x5000u
#define CS_VRAM_FONT_WORD      0x5800u
#define CS_VRAM_FONT_BYTES     1536u
#define CS_VRAM_STAGE_MAP_WORD 0x6000u
#define CS_VRAM_STAGE_MAP_BYTES 4096u
#define CS_VRAM_TEXT_MAP_WORD  0x6800u
#define CS_VRAM_TEXT_MAP_BYTES 2048u
/* Native BG3 commits use zero scroll in the224-line viewport. Keep the
 * complete32-row allocation, but transfer only its28 displayed rows. */
#ifdef CS_NATIVE65816
#define CS_VRAM_TEXT_UPLOAD_BYTES 1792u
#else
#define CS_VRAM_TEXT_UPLOAD_BYTES CS_VRAM_TEXT_MAP_BYTES
#endif
#define CS_VRAM_BACK_MAP_WORD  0x7000u
#define CS_VRAM_BACK_MAP_BYTES 2048u
/* Water has only1056 bytes of tiles. Its alternate map reuses an otherwise
   unused portion of BACK tiles, never simultaneously with normal scenery. */
#define CS_VRAM_WATER_MAP_B_WORD 0x4400u
#define CS_FONT_TILE_OFFSET   256u
#define CS_FONT_PALETTE       4u /* 2bpp palette: CGRAM colors 16..19 */
#define CS_BREAK_PALETTE      3u /* 4bpp BG1: CGRAM colors 48..63 */
#define CS_BACK_PALETTE       2u /* 4bpp palette: CGRAM colors 32..47 */

/* Two complete 26x8 2bpp canvases. Bank B is split around the background map.
 * BG3 switches character base while dialogue owns the text plane; the normal
 * console font remains at its original address. All addresses are VRAM words. */
#define CS_VRAM_DIALOG_BASE_WORD 0x6000u
#define CS_VRAM_DIALOG_A_WORD    0x7400u
#define CS_VRAM_DIALOG_A_BYTES   3328u
#define CS_VRAM_DIALOG_B0_WORD   0x6c00u
#define CS_VRAM_DIALOG_B0_BYTES  2048u
#define CS_VRAM_DIALOG_B1_WORD   0x7a80u
#define CS_VRAM_DIALOG_B1_BYTES  1280u
#define CS_VRAM_DIALOG_FRAME_WORD 0x7d00u
#define CS_VRAM_DIALOG_FRAME_BYTES 160u
#define CS_VRAM_MENU_WORD     0x7d50u
#define CS_VRAM_MENU_BYTES    288u
#define CS_VRAM_FADE_CONSOLE_WORD  0x5b00u
#define CS_VRAM_FADE_CONSOLE_BYTES 1024u
#define CS_VRAM_FADE_DIALOG_WORD   0x7de0u
#define CS_VRAM_FADE_DIALOG_BYTES  1024u
#define CS_DIALOG_VBLANK_BYTES 2048u

extern uint8_t snes_display_enabled;
extern uint8_t snes_stage_dirty[64];
extern uint8_t snes_stage_pending;
extern uint8_t snes_stage_rows[64];
extern uint8_t snes_stage_head,snes_stage_tail;
extern uint16_t cs_stage_upload_bytes;
extern uint8_t cs_stage_upload_calls;

static inline void snes_stage_mark_tile(uint16_t offset) {
    uint16_t row=offset>>5;
    if(!snes_stage_dirty[row]) {
        snes_stage_dirty[row]=1;
        snes_stage_rows[snes_stage_tail]=row;
        snes_stage_tail=(snes_stage_tail+1)&63;
        ++snes_stage_pending;
    }
}
void snes_stage_mark_all(void);
/* A whole new map column (0..63) is queued by itself: it is written downwards,
 * 64 bytes instead of its 32 rows. */
#define CS_STAGE_COLUMNS 4u
extern uint8_t snes_stage_columns[CS_STAGE_COLUMNS],snes_stage_column_count;
void snes_stage_mark_column(uint8_t column);
/* The queued columns, and the queued rows as one run in each half of the map
 * (from row 31 it goes on at row 0): a new row of scenery is a row in both. */
typedef struct {uint8_t first[2],count[2],columns,column[CS_STAGE_COLUMNS];} StageMapRuns;
/* Empties the queue into runs, which are now the caller's to upload. Returns
 * the bytes to transfer, with the time to set up each run. */
uint16_t stage_map_take(StageMapRuns *runs);
void stage_upload_map_runs(const StageMapRuns *runs);
/* Before waiting for the VBlank, and in it. */
void stage_map_prepare(void);
void stage_upload_map(void);
/* VBlank time that uploads leave for the scroll registers, in bytes of DMA. */
#define SCROLL_BYTES 1024u
uint8_t snes_video_can_upload(uint16_t bytes);
uint16_t snes_video_line(void);
uint8_t snes_video_fits_blank(uint16_t bytes);
void bgSetMainScreen(uint8_t layers);
#endif
