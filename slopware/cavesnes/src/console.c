#include "native_fill.h"
#include "common.h"
#include "snes_regs_xc.h"
#include "vdp.h"
#include "snes_video.h"
#include "snes_limits.h"
#include "native_dialogue.h"
#ifdef CS_NATIVE65816
#include "native_inventory.h"
#include "native_fade.h"
#endif
#ifdef CS_NATIVE65816
#include "native_sprite_scene.h"
#include "native_present.h"
/* Before the text map changes: a waiting frame may still have to upload it. */
#define OWN_TEXT_MAP() do{if(cs_present_text==CS_PRESENT_MAP)cs_present_finish();}while(0)
#else
#define OWN_TEXT_MAP()
#endif
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// -------------------------------------------------------------------------
// Constants & Defines
// -------------------------------------------------------------------------

#define BANK_SRAM           0x70 // LoROM mapping
#define OFFSET_SRAM         0x0000

#define PPU_50HZ            (1 << 4)
#define REG_STAT78_ADDR     0x213F
#define REG_DEBUG_ADDR      0x21FC

// SNES PPU Register Addresses for BG3
#define REG_BG3SC_ADDR      0x2109
#define REG_BG34NBA_ADDR    0x210C

// VRAM Allocation for Console (Adjusted for BG3 usage)
// Native 2bpp font and text map use the shared VRAM layout.
#define TXT_VRAMADR         CS_VRAM_FONT_WORD
// Addresses passed to the VRAM API are words.
#define TXT_VRAMBGADR       CS_VRAM_TEXT_MAP_WORD
// Font starts 256 2bpp tiles after its aligned BG3 character base.
#define TXT_VRAMOFFSET      CS_FONT_TILE_OFFSET

// -------------------------------------------------------------------------
// Global Variables
// -------------------------------------------------------------------------

uint8_t snes_50hz = 0;
uint8_t snes_fps = 60;

volatile uint8_t scr_txt_dirty = 0;
uint8_t txt_pal_adr = 0;
uint16_t txt_vram_bg = TXT_VRAMBGADR;
uint16_t txt_vram_adr = TXT_VRAMADR;
uint16_t txt_vram_offset = TXT_VRAMOFFSET;

char text_buffer[128];
uint16_t cons_val1 = 0;

uint16_t scr_txt_font_map[32 * 32];
uint8_t cs_text_map_blank;
static uint16_t console_palette[4];
uint8_t cs_console_font2[CS_VRAM_FONT_BYTES];
void cs_console_restore_font(void){dmaCopyVram(cs_console_font2,CS_VRAM_FONT_WORD,CS_VRAM_FONT_BYTES);}
static uint8_t dialogue_was_visible;

static uint16_t snes_rand_seed1 = 0;
static uint16_t snes_rand_seed2 = 0;

extern volatile uint16_t vblank_count;

// -------------------------------------------------------------------------
// Helper Functions
// -------------------------------------------------------------------------

uint16_t rand(void) {
    uint16_t r0 = (snes_rand_seed2 >> 1) + snes_rand_seed1;
    snes_rand_seed1 = r0;
    r0 ^= 0x00FF;
    snes_rand_seed2 = snes_rand_seed2 - r0;
    return snes_rand_seed2;
}

void consoleMesenBreakpoint(void) {
   // __asm__("wdm 0x00");
}



// -------------------------------------------------------------------------
// SRAM Functions
// -------------------------------------------------------------------------

void consoleCopySram(uint8_t *source, uint16_t size) {
    uint8_t *sram = (uint8_t *)(0x700000 + OFFSET_SRAM);
    uint16_t i;
    for (i = 0; i < size; i++) sram[i] = source[i];
}

void consoleLoadSram(uint8_t *dest, uint16_t size) {
    uint8_t *sram = (uint8_t *)(0x700000 + OFFSET_SRAM);
    uint16_t i;
    for (i = 0; i < size; i++) dest[i] = sram[i];
}

void consoleCopySramWithOffset(uint8_t *source, uint16_t size, uint16_t offset) {
    uint8_t *sram = (uint8_t *)(0x700000 + OFFSET_SRAM + offset);
    uint16_t i;
    for (i = 0; i < size; i++) sram[i] = source[i];
}

void consoleLoadSramWithOffset(uint8_t *dest, uint16_t size, uint16_t offset) {
    uint8_t *sram = (uint8_t *)(0x700000 + OFFSET_SRAM + offset);
    uint16_t i;
    for (i = 0; i < size; i++) dest[i] = sram[i];
}

// -------------------------------------------------------------------------
// VBlank Handler
// -------------------------------------------------------------------------

/* closes_window: the layer still shows the dialogue canvas. */
static void upload_text_map(uint8_t closes_window) {
    dmaCopyVram(scr_txt_font_map,txt_vram_bg,CS_VRAM_TEXT_UPLOAD_BYTES);
    if(closes_window) {
        bgSetGfxPtr(2,txt_vram_adr&0x7000u);bgSetScroll(2,0,0);
        LoadCGRam((const unsigned char*)console_palette,((txt_pal_adr>>2)&7)*8,8);
    }
}
static void text_map_done(void) {
    if(dialogue_was_visible)dialogue_was_visible=cs_dialog_visible=0;
    scr_txt_dirty=0;cs_dialog_layout_done();
#ifdef CS_NATIVE65816
    cs_fade_committed();
#endif
}
/* Internal transaction endpoint. The scene uploader has checked the sum of
 * these bytes and OAM/palette bytes before calling; do not re-check halfway. */
void cs_console_commit_reserved(void) {
#ifdef CS_NATIVE65816
    cs_inventory_commit();
#endif
    if(cs_dialog_active) {
        cs_dialog_commit_reserved();dialogue_was_visible=cs_dialog_visible;return;
    }
    upload_text_map(dialogue_was_visible);
    text_map_done();
}
#ifdef CS_NATIVE65816
/* For a frame that is to wait for its VBlank: the time its text map needs
 * there, in bytes, or CS_DIALOG_NOT_LATE when it must take the ordinary path. */
uint16_t cs_console_late_bytes(void) {
    if(cs_dialog_active||cs_inventory_active||!cs_native_sprite_dialog_bytes)return CS_DIALOG_NOT_LATE;
    /* A held step of the wipe leaves the scroll registers alone, too. */
    if(cs_fade_mode==2&&!cs_fade_advanced)return CS_DIALOG_NOT_LATE;
    return CS_VRAM_TEXT_UPLOAD_BYTES+8+1024; /* with the setup of both */
}
/* From here on the game goes on as if the map were on the screen. */
static uint8_t late_window_closes;
void cs_console_release(void) {late_window_closes=dialogue_was_visible;text_map_done();}
void cs_console_late_commit(void) {
    if(cs_dialog_active){cs_dialog_late_commit();dialogue_was_visible=cs_dialog_visible;}
    else upload_text_map(late_window_closes);
}
#endif
/* Nothing on the text layer waits for a VBlank. */
uint8_t cs_console_idle(void) {return !cs_dialog_active&&!scr_txt_dirty&&!dialogue_was_visible;}
void consoleVblank(void) {
#ifdef CS_NATIVE65816
    uint8_t ready=cs_dialog_scene_presented(cs_native_sprite_frames);
#else
    uint8_t ready=1;
#endif
    if(cs_dialog_active){cs_dialog_vblank();dialogue_was_visible=cs_dialog_visible;return;}
    if(ready&&(scr_txt_dirty||dialogue_was_visible)&&snes_video_can_upload(CS_VRAM_TEXT_UPLOAD_BYTES+8))
        cs_console_commit_reserved();
}

// -------------------------------------------------------------------------
// Initialization
// -------------------------------------------------------------------------

void consoleInit(void) {
    REG_NMITIMEN = 0;

    scr_txt_dirty = 0;
    snes_rand_seed1 = 1;
    snes_rand_seed2 = 5;

    if (*(volatile uint8_t*)REG_STAT78_ADDR & PPU_50HZ) {
        snes_50hz = 1;
        snes_fps = 50;
    } else {
        snes_50hz = 0;
        snes_fps = 60;
    }

    txt_vram_bg = TXT_VRAMBGADR;
    txt_vram_adr = TXT_VRAMADR;
    txt_vram_offset = TXT_VRAMOFFSET;

    // --- BG3 CONFIGURATION START ---

    // 1. Configure BG3 Map Address (REG_BG3SC - $2109)
    // Bits 7-2: Base Address >> 8. (0x6800 >> 8 = 0x68)
    // Bits 1-0: SC Size (00 = 32x32)
    *(volatile uint8_t*)REG_BG3SC_ADDR = (TXT_VRAMBGADR >> 8) & 0xFC;

    // 2. Configure BG3 Tile Data Address (REG_BG34NBA - $210C)
    // Bits 0-3: BG3 Base Address >> 12. (font base >> 12)
    // Bits 4-7: BG4 Base Address (Preserve 0 or assumed 0)
    *(volatile uint8_t*)REG_BG34NBA_ADDR = (TXT_VRAMADR >> 12) & 0x0F;

    // 3. Enable BG3 on Main Screen (REG_TM - $212C)
    // Bit 0: BG1, Bit 1: BG2, Bit 2: BG3, Bit 3: BG4, Bit 4: OBJ
    // Enable bit 2 through the shared layer shadow.
    bgSetEnable(2);

    // --- BG3 CONFIGURATION END ---
}

void consoleInitText(uint8_t palnum, uint8_t palsize, uint8_t *tilfont, uint8_t *palfont) {
    int i;
    for (i = 0; i < 0x400; i++) {
        scr_txt_font_map[i] = 0;
    }
    cs_text_map_blank = 0;
#ifdef CS_NATIVE65816
    cs_fade_map_stale = 1;
#endif

    /* The source font is 4bpp with only colors 0/1. BG3 in Mode 1 is
       2bpp: retain the two low planes, once, rather than doubling tile IDs. */
    /* Retained for restoration after exclusive Core VRAM ownership. */
    if(palnum>7 || palsize>8 || !palsize) { cs_video_faults |= CS_VIDEO_LAYOUT; return; }
    for(i=0;i<96;i++) {
        uint8_t n;
        for(n=16;n<32;n++) if(tilfont[i*32+n]) { cs_video_faults |= CS_VIDEO_LAYOUT; return; }
        memcpy(cs_console_font2+i*16,tilfont+i*32,16);
    }
    dmaCopyVram(cs_console_font2,txt_vram_adr,sizeof(cs_console_font2));
    LoadCGRam(palfont,palnum*8,palsize);
    memset(console_palette,0,sizeof(console_palette));memcpy(console_palette,palfont,palsize);
    txt_pal_adr=(palnum<<2)|(1<<5);

}

void consoleSetTextGfxPtr(uint16_t vramfont) {
    txt_vram_adr = vramfont;
    bgSetGfxPtr(2,vramfont&0x7000u);
    txt_vram_offset=(vramfont&0x0fffu)>>3;

}

void consoleSetTextMapPtr(uint16_t vrambgfont) {
    txt_vram_bg = vrambgfont;
    // Update hardware register to reflect new map location
    *(volatile uint8_t*)REG_BG3SC_ADDR = (txt_vram_bg >> 8) & 0xFC;
}

void consoleSetTextOffset(uint16_t offsetfont) {
    txt_vram_offset = offsetfont;
}

void consoleSetTextPal(uint8_t palnum, uint8_t *palfont, uint8_t palsize) {
    extern void LoadCGRam(const unsigned char * source, uint16_t address, uint16_t size);
    LoadCGRam(palfont, palnum * 8, palsize);
}

// -------------------------------------------------------------------------
// Drawing Functions
// -------------------------------------------------------------------------

void print_screen_map(uint16_t x, uint16_t y, uint16_t *map, uint8_t attributes, char *buffer) {
    uint16_t offset;
    if(x>=32 || y>=32) return;
    offset = y * 32 + x;

    while (*buffer) {
        if (*buffer == 13 || *buffer == '\n') {
            offset = (offset / 32 + 1) * 32;
        } else {
            uint16_t tile_index = ((uint8_t)*buffer>=32 && (uint8_t)*buffer<128) ? (uint8_t)*buffer-32 : 0;
            uint8_t tile_low = tile_index + (uint8_t)txt_vram_offset;
            uint8_t tile_high = attributes + (uint8_t)(txt_vram_offset >> 8) + (tile_index >> 8);
            map[offset] = tile_low | (tile_high << 8);
            offset++;
        }
        buffer++;
        if (offset >= 0x400) break;
    }
}
void consoleClear(void) {
    if(cs_dialog_active)return;
    OWN_TEXT_MAP();

    // Calculate the entry for an empty space (character 0 is space after subtracting 32)
    // Low byte: tile index (0 + txt_vram_offset low byte)
    // High byte: attributes (txt_pal_adr + txt_vram_offset high byte)
    uint8_t tile_low = (uint8_t)txt_vram_offset;
    uint8_t tile_high = txt_pal_adr + (uint8_t)(txt_vram_offset >> 8);
    uint16_t empty_entry = tile_low | (tile_high << 8);

    // Fill the shadow buffer (32x32 tiles), unless it is still blank
    if (!cs_text_map_blank || scr_txt_font_map[0] != empty_entry) {
        fill_words(scr_txt_font_map, empty_entry, 32 * 32);
        cs_text_map_blank = 1;
    }
#ifdef CS_NATIVE65816
    cs_fade_map_stale = 1;
#endif

    // Mark the buffer as "Dirty" so consoleVblank uploads it to VRAM
    scr_txt_dirty = 1;
}
void consoleDrawText(uint16_t x, uint16_t y, const char *fmt, ...) {
    if(cs_dialog_active)return;
    OWN_TEXT_MAP();
    scr_txt_dirty = 2;

    va_list ap;
    va_start(ap, fmt);
    minimal_vsprintf(text_buffer, fmt, ap);
    va_end(ap);

    print_screen_map(x, y, scr_txt_font_map, txt_pal_adr, text_buffer);
    cs_text_map_blank = 0;
#ifdef CS_NATIVE65816
    cs_fade_map_stale = 1;
#endif

    scr_txt_dirty = 1;
}

void consoleDrawTextMap(uint16_t x, uint16_t y, uint8_t *map, uint8_t attributes, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsprintf(text_buffer, fmt, ap);
    va_end(ap);

    print_screen_map(x, y, (uint16_t*)map, attributes, text_buffer);
}

void consoleDrawTextMapCenter(uint16_t y, uint16_t *map, uint8_t attributes, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsprintf(text_buffer, fmt, ap);
    va_end(ap);

    uint16_t len = strlen(text_buffer);
    uint16_t x = len<32 ? 16 - (len >> 1) : 0;

    print_screen_map(x, y, map, attributes, text_buffer);
}

void consoleUpdate(void) {
    if (scr_txt_dirty) {
        uint8_t was_on=snes_display_enabled;
        setScreenOff();
        dmaCopyVram(scr_txt_font_map, txt_vram_bg, 0x800);
        scr_txt_dirty = 0;
        if(was_on) setScreenOn();
    }
}

uint8_t consoleRegionIsOK(void) {
    uint8_t country = *(volatile uint8_t*)0xFFD9;
    uint8_t is_pal_cart = 0;

    if (country != 0x00 && country != 0x01 && country != 0x0D && country != 0x0F && country != 0x10) {
        is_pal_cart = 1;
    }

    if (snes_50hz == is_pal_cart) {
        return 1;
    }
    return 0;
}

