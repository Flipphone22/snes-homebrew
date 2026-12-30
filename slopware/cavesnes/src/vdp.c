#ifdef CS_NATIVE65816
#include "native_sprite_scene.h"
#include "native_sprite_bullets.h"
#include "native_core.h"
#include "audio_game.h"
#include "sfx_cache.h"
#endif
#include "common.h"
#include "snes_regs_xc.h"
#include "vdp.h"
#include "snes_video.h"
#include "snes_limits.h"
#include "initsnes.h"
#include <stdarg.h>

// PVSneslib compatibility functions
uint8_t snes_display_enabled;
static volatile uint8_t vblank_flag = 0;
static volatile uint16_t vblank_count = 0;

// VRAM logging counter
static uint8_t vram_log_count = 0;

// Random number generator (simple LFSR implementation)
static uint16_t random_seed = 1;

uint16_t random(void) {
    // Simple linear feedback shift register (LFSR) for pseudo-random numbers
    random_seed ^= random_seed << 7;
    random_seed ^= random_seed >> 9;
    random_seed ^= random_seed << 8;
    return random_seed;
}

// Function to set vblank flag (called from NMI interrupt)
void vdp_set_vblank_flag(void) {
    vblank_flag = 1;
    vblank_count++;
}

#ifdef CS_NATIVE65816
/* A separate entry lets the read-only gameplay observer measure the complete
   bounded pump, including interruptions, without consuming game WRAM. */
__attribute__((noinline)) void cs_audio_idle_poll(void) {
    cs_sfx_idle_step();
    cs_audio_poll_idle();
}
#endif

/* Keep the hardware-idle boundary observable across optimization levels. */
__attribute__((noinline)) void WaitForVBlank(uint8_t pass_current) {
#ifdef CS_POLLING
    /* Normally return at the start of a NEW VBlank so PPU DMA gets the full window.
       padsCurrent() separately waits for automatic joypad sampling before
       reading input; waiting here needlessly consumes its first scanlines. */
    while (pass_current && (REG_HVBJOY & 0x80)) {
#ifdef CS_NATIVE65816
        /* This wait has finished its caller's graphics work and will return
           only at the NEXT VBlank. Service audio during the remaining blank
           too; each pump is bounded and may safely cross the field boundary. */
        if (*(volatile uint8_t *)(uint32_t)0x0298 || cs_sfx_idle_pending())
            cs_audio_idle_poll();
#endif
    }
    while (!(REG_HVBJOY & 0x80)) {
#ifdef CS_NATIVE65816
        /* Spend existing idle time on pending audio, never wait for an ACK.
           The idle pump yields on an unready response, a64-step budget or
           its scanline208 deadline, whichever comes first.
           Stop starting pumps at scanline176, leaving48 visible scanlines
           before the new VBlank and its tightly budgeted graphics DMA. */
        if (*(volatile uint8_t *)(uint32_t)0x0298 || cs_sfx_idle_pending()) {
            uint8_t line,high,saved_lock;
            volatile uint8_t *const audio_lock=(volatile uint8_t *)(uint32_t)0x0308;
            /* A timer IRQ can consume many scanlines. Serialize the cutoff
               check with the pump, not just the port writes inside its ABI. */
            saved_lock=*audio_lock;*audio_lock=1;
            (void)REG_STAT78;
            (void)REG_SLHV;
            line=REG_OPVCT;high=REG_OPVCT;
            if (!(high&1) && line<176)
                cs_audio_idle_poll();
            *audio_lock=saved_lock;
        }
#endif
    }
    vdp_set_vblank_flag();
#else
    // Wait for vblank flag to be set
    vblank_flag = 0;
    while(!vblank_flag) {
        __asm(" wai");
    }
#endif

}

void setScreenOn(void) {
    // Turn on screen (clear force blank bit)
    snes_display_enabled = 1;
    REG_INIDISP = 0x0F; // Full brightness, screen on
}

void setScreenOff(void) {
    // Turn off screen (set force blank bit)
    snes_display_enabled = 0;
    REG_INIDISP = 0x80; // Force blank
}


// --- Initialization & Control ---

void vdp_init() {
    // Initialize SNES
    // Screen will be turned on elsewhere
}

void vdp_vsync() {
    WaitForVBlank(1);
}

void vdp_set_display(uint8_t enabled) {
    if(enabled) setScreenOn();
    else setScreenOff();
}

void vdp_set_autoinc(uint8_t val) {}
void vdp_set_scrollmode(uint8_t hoz, uint8_t vert) {}
void vdp_set_highlight(uint8_t enabled) {}
void vdp_set_backcolor(uint8_t index) {}
void vdp_set_window(uint8_t x, uint8_t y) {}

// --- DMA / Memory Transfer ---

void vdp_dma_vram(uint32_t from, uint16_t to, uint16_t len) {}
void vdp_dma_cram(uint32_t from, uint16_t to, uint16_t len) {}
void vdp_dma_vsram(uint32_t from, uint16_t to, uint16_t len) {}

// --- Debug / Console Helpers ---

// Minimal number to string conversion helpers
static void uint_to_str(char *buf, uint32_t val, uint8_t base) {
    char *p = buf;
    if (val == 0) {
        *p++ = '0';
        *p = '\0';
        return;
    }
    char temp[16];
    uint8_t i = 0;
    while (val > 0) {
        uint8_t digit = val % base;
        temp[i++] = (digit < 10) ? ('0' + digit) : ('a' + digit - 10);
        val /= base;
    }
    // Reverse
    while (i > 0) {
        *p++ = temp[--i];
    }
    *p = '\0';
}

static void int_to_str(char *buf, int32_t val) {
    if (val < 0) {
        *buf++ = '-';
        val = -val;
    }
    uint_to_str(buf, (uint32_t)val, 10);
}

// Helper to pad hex string with leading zeros
static void pad_hex_str(char *out, const char *in, uint8_t width) {
    uint8_t len = 0;
    while (in[len]) len++;
    uint8_t pad = (width > len) ? (width - len) : 0;
    uint8_t i = 0;
    for (; i < pad; i++) out[i] = '0';
    for (uint8_t j = 0; in[j]; j++) out[i++] = in[j];
    out[i] = '\0';
}

// DMA copy to VRAM - SNES native implementation
void dmaCopyVram(const void *src, uint16_t dest, uint16_t size) {
    // Log only the first 20 VRAM writes
    /*if (vram_log_count < 20) {
        // Log the LoadVram call (24-bit pointer: bank + offset)
        uint32_t ptr = (uint32_t)(uintptr_t)src;
        uint8_t bank = (ptr >> 16) & 0xFF;
        uint16_t offset = ptr & 0xFFFF;
        // Format with leading zeros manually since minimal printf doesn't support width specifiers
        char bank_str[3], offset_str[5], dest_str[5];
        uint_to_str(bank_str, bank, 16);
        uint_to_str(offset_str, offset, 16);
        uint_to_str(dest_str, dest, 16);
        char bank_padded[3], offset_padded[5], dest_padded[5];
        pad_hex_str(bank_padded, bank_str, 2);
        pad_hex_str(offset_padded, offset_str, 4);
        pad_hex_str(dest_padded, dest_str, 4);
        consoleNocashMessage("LoadVram[%u]: src=0x%s:%s dest=0x%s size=%u\n", 
                            vram_log_count, bank_padded, offset_padded, dest_padded, size);
        vram_log_count++;
    }*/
    // Use snesXC LoadVram function for direct DMA transfer

    if(!snes_vram_word_fits(dest,size)) { cs_video_faults |= CS_VIDEO_VRAM; return; }
    uint16_t byteAddr = dest << 1;
    LoadVram((const unsigned char *)src, byteAddr, size);
}



// --- Tile Management ---

void vdp_tiles_load(volatile const uint32_t *data, uint16_t index, uint16_t num) {}
void vdp_tiles_load_from_rom(volatile const uint32_t *data, uint16_t index, uint16_t num) {}

// --- Map / Plane Management ---

void vdp_map_xy(uint16_t plan, uint16_t tile, uint16_t x, uint16_t y) {}
void vdp_map_hline(uint16_t plan, const uint16_t *tiles, uint16_t x, uint16_t y, uint16_t len) {}
void vdp_map_vline(uint16_t plan, const uint16_t *tiles, uint16_t x, uint16_t y, uint16_t len) {}
void vdp_map_fill_rect(uint16_t plan, uint16_t index, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t inc) {}
void vdp_map_clear(uint16_t plan) {
    // Optional: clear SNES console?
    // consoleClear();
}

// --- Palette ---

void vdp_colors(uint16_t index, const uint16_t *values, uint16_t count) {}
void vdp_color(uint16_t index, uint16_t color) {
    // Set a single palette color in CGRAM
    // index is the color index (0-255), color is 15-bit BGR format
    // DMA reads this through its integer address; volatile keeps the store from being optimised away.
    volatile uint16_t value = color;
    LoadCGRam((const unsigned char *)&value, index * 2, 2);
}
void vdp_colors_next(uint16_t index, const uint16_t *values, uint16_t count) {}
void vdp_color_next(uint16_t index, uint16_t color) {}

// Set palette color - SNES native implementation
void setPaletteColor(uint8_t index, uint16_t color) {
    // Use vdp_color which uses LoadCGRam for SNES hardware
    vdp_color(index, color);
}

uint16_t vdp_fade_step() {
    return 0; // Return 0 to indicate fade is "done" immediately
}

void vdp_fade(const uint16_t *src, const uint16_t *dst, uint16_t speed, uint8_t async) {}

// --- Scroll ---
static int16_t prev_h[4],prev_v[4];
uint8_t cs_scroll_defer;
uint8_t cs_world_swapped;
static uint8_t scroll_dirty;

// Background scroll registers mapping
// BG1 = plan 0, BG2 = plan 1, etc.
void bgSetScroll(uint8_t bg, int16_t h, int16_t v) {
    if(bg>=4){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    prev_h[bg]=h;prev_v[bg]=v;
    if(cs_scroll_defer&&snes_display_enabled&&
#ifdef CS_NATIVE65816
       (cs_core_mode||!(REG_HVBJOY&0x80))
#else
       !(REG_HVBJOY&0x80)
#endif
    ){scroll_dirty|=1u<<bg;return;}
    /* The first visible SNES scanline is 1. Keep API coordinates zero-based
       (like source sprites/maps), and apply that bias only at the register. */
    v=(int16_t)((uint16_t)v-1u);
    // SNES BG scroll registers are write-twice registers
    // Write low byte first, then high byte
    if(cs_world_swapped&&bg<2)bg^=1;
    switch(bg) {
        case 0: // BG1
            REG_BG1HOFS = (uint8_t)h;
            REG_BG1HOFS = (uint8_t)(h >> 8);
            REG_BG1VOFS = (uint8_t)v;
            REG_BG1VOFS = (uint8_t)(v >> 8);
            break;
        case 1: // BG2
            REG_BG2HOFS = (uint8_t)h;
            REG_BG2HOFS = (uint8_t)(h >> 8);
            REG_BG2VOFS = (uint8_t)v;
            REG_BG2VOFS = (uint8_t)(v >> 8);
            break;
        case 2: // BG3
            REG_BG3HOFS = (uint8_t)h;
            REG_BG3HOFS = (uint8_t)(h >> 8);
            REG_BG3VOFS = (uint8_t)v;
            REG_BG3VOFS = (uint8_t)(v >> 8);
            break;
        case 3: // BG4
            REG_BG4HOFS = (uint8_t)h;
            REG_BG4HOFS = (uint8_t)(h >> 8);
            REG_BG4VOFS = (uint8_t)v;
            REG_BG4VOFS = (uint8_t)(v >> 8);
            break;
    }
}

void cs_scroll_commit(void) {
    uint8_t bg,deferred=cs_scroll_defer;
    cs_scroll_defer=0;
    for(bg=0;bg<4;bg++)if(scroll_dirty&(1u<<bg))bgSetScroll(bg,prev_h[bg],prev_v[bg]);
    scroll_dirty=0;cs_scroll_defer=deferred;
}
void cs_vdp_world_layout(uint8_t water){
    extern uint8_t bg_enabled_state;
    if(snes_display_enabled||water>1){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    cs_world_swapped=water;
    bgSetGfxPtr(0,CS_VRAM_STAGE_WORD);bgSetGfxPtr(1,CS_VRAM_BACK_WORD);
    bgSetMapPtr(0,CS_VRAM_STAGE_MAP_WORD,1);bgSetMapPtr(1,CS_VRAM_BACK_MAP_WORD,0);
    bgSetMainScreen(bg_enabled_state);
    bgSetScroll(0,prev_h[0],prev_v[0]);bgSetScroll(1,prev_h[1],prev_v[1]);
#ifdef CS_NATIVE65816
    cs_native_sprite_water(water);
#endif
}

void vdp_hscroll(uint16_t plan,int16_t hscroll) {
    if(plan>=4){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    bgSetScroll(plan,(int16_t)(0u-(uint16_t)hscroll),prev_v[plan]);
}
void vdp_hscroll_tile(uint16_t plan,int16_t *hscroll) {
    if(plan>=4||!hscroll){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    bgSetScroll(plan,hscroll[0],prev_v[plan]);
}
void vdp_vscroll(uint16_t plan,int16_t vscroll) {
    if(plan>=4){cs_video_faults|=CS_VIDEO_LAYOUT;return;}
    bgSetScroll(plan,prev_h[plan],vscroll);
}

// --- Sprites / OAM ---

void vdp_sprite_add(const VDPSprite *spr) {
#ifdef CS_NATIVE65816
    cs_native_bullet_sprite(spr);
#endif
}
void vdp_sprites_add(const VDPSprite *spr, uint16_t num) {
    uint16_t i;
    for(i=0;i<num;i++) vdp_sprite_add(&spr[i]);
}
void vdp_sprites_clear() {}
void vdp_sprites_update() {
#ifdef CS_NATIVE65816
    if(cs_native_sprite_active) {
        cs_native_sprite_prepare();
        if(!snes_display_enabled) {cs_native_sprite_upload();cs_native_sprite_begin();}
    }
#endif
}

// OAM Update - SNES native implementation (stub for now)
// OAM updates should be done via DMA using LoadOAMCopy during vblank

void oamUpdate(void) {
    // OAM updates are typically done via DMA during vblank
    // This is a stub - actual OAM updates should use LoadOAMCopy
    manual_oam_upload();
}

// OAM Set sprite - SNES native implementation (stub for now)
// oamSet(id, x, y, priority, hFlip, vFlip, gfxOffset, paletteOffset)
// In snesXC, OAM should be updated via LoadOAMCopy during vblank
void oamSet(uint8_t id, int16_t x, int16_t y, uint8_t priority, uint8_t hFlip, uint8_t vFlip, uint16_t gfxOffset, uint8_t paletteOffset) {
    // Stub for PVSneslib oamSet function
    // In snesXC, OAM should be updated via LoadOAMCopy during vblank
    (void)id;
    (void)x;
    (void)y;
    (void)priority;
    (void)hFlip;
    (void)vFlip;
    (void)gfxOffset;
    (void)paletteOffset;
}

// --- Text / Fonts ---

void vdp_font_load(const uint32_t *tiles) {}
void vdp_font_pal(uint16_t pal) {}

void vdp_puts(uint16_t plan, const char *str, uint16_t x, uint16_t y) {
    // Stub - text rendering not implemented yet
    (void)plan; (void)str; (void)x; (void)y;
}

void vdp_text_clear(uint16_t plan, uint16_t x, uint16_t y, uint16_t len) {
    // Stub - text clearing not implemented yet
    (void)plan; (void)x; (void)y; (void)len;
}

uint16_t vdp_get_vblank(void) {
    // Return the vblank count
    return vblank_count;
}

// --- Debug / Console ---

// Minimal printf implementation - only supports %d, %u, %x, %X, %s, %c, %%
// This avoids pulling in the entire standard library
void minimal_vsprintf(char *buf, const char *format, va_list ap) {
    char *p = buf;
    const char *f = format;
    char num_buf[32];
    
    while (*f != '\0') {
        if (*f == '%') {
            f++;
            switch (*f) {
                case 'd':
                case 'i': {
                    // On 65816, int is 16-bit, so use int not int32_t
                    int val = va_arg(ap, int);
                    int_to_str(num_buf, (int32_t)val);
                    const char *n = num_buf;
                    while (*n) *p++ = *n++;
                    break;
                }
                case 'u': {
                    // On 65816, unsigned int is 16-bit, so use unsigned int not uint32_t
                    unsigned int val = va_arg(ap, unsigned int);
                    uint_to_str(num_buf, (uint32_t)val, 10);
                    const char *n = num_buf;
                    while (*n) *p++ = *n++;
                    break;
                }
                case 'x':
                case 'X': {
                    // On 65816, unsigned int is 16-bit, so use unsigned int not uint32_t
                    unsigned int val = va_arg(ap, unsigned int);
                    uint8_t uppercase = (*f == 'X');
                    uint_to_str(num_buf, (uint32_t)val, 16);
                    const char *n = num_buf;
                    while (*n) {
                        if (uppercase && *n >= 'a' && *n <= 'z') {
                            *p++ = *n - 32;  // Convert to uppercase
                        } else {
                            *p++ = *n;
                        }
                        n++;
                    }
                    break;
                }
                case 's': {
                    const char *str = va_arg(ap, const char*);
                    if (str) {
                        while (*str) *p++ = *str++;
                    }
                    break;
                }
                case 'c': {
                    char c = (char)va_arg(ap, int);
                    *p++ = c;
                    break;
                }
                case '%':
                    *p++ = '%';
                    break;
                default:
                    // Unknown format, output as-is
                    *p++ = '%';
                    if (*f) *p++ = *f;
                    break;
            }
            f++;
        } else {
            *p++ = *f++;
        }
    }
    *p = '\0';
}

// Console message function - writes formatted message to no$sns debug register
void consoleNocashMessage(const char *format, ...) {
    char text_buffer[64];
    va_list ap;
    
    // Format the string using minimal printf implementation
    va_start(ap, format);
    minimal_vsprintf(text_buffer, format, ap);
    va_end(ap);
    
    // Write each character to REG_DEBUG until null terminator
    const char *p = text_buffer;
    while (*p != '\0') {
        REG_DEBUG = *p;
        p++;
    }
}

// --- Background Mode & Layer Control ---

// Set background mode - SNES native implementation
// mode: 0-7 (BG mode)
// bgSize: tile size flags (bit 0-3 for BG1-4, 0=8x8, 1=16x16)
void setMode(uint8_t mode, uint8_t bgSize) {
    // REG_BGMODE format: DCBA emmm
    // D/C/B/A = tile size for BG4/BG3/BG2/BG1 (1=16x16, 0=8x8)
    // e = mode 1 BG3 priority bit
    // mmm = BG mode (0-7)
    uint8_t bgmode_value = (mode & 0x07) | ((bgSize & 0x0F) << 4);
    REG_BGMODE = bgmode_value | 0x08;
    

}

// Enable/disable background layer - SNES native implementation
// bg: layer number (0=BG1, 1=BG2, 2=BG3, 3=BG4)
// Note: The original implementation had inconsistent behavior.
// This version enables the specified layer by setting its bit in REG_TM.
void bgSetEnable(uint8_t bg) {
    extern uint8_t bg_enabled_state;
    bgSetMainScreen(bg < 4 ? bg_enabled_state | (1u<<bg) : 0x17);
}

// Initialize background tile set - SNES native implementation
// bg: background layer (0-3)
// tiles: pointer to tile graphics data
// palette: pointer to palette data
// tileoffset: offset for tile numbering
// tilesize: size of tile data in bytes
// palsize: size of palette data in bytes
// colors: number of colors (typically 16 for 4bpp)
// vramAddr: VRAM address for tile data (word address)
/*void bgInitTileSet(uint8_t bg, const void *tiles, const void *palette, 
                   uint16_t tileoffset, uint16_t tilesize, uint16_t palsize, 
                   uint16_t colors, uint16_t vramAddr) {
    // Load tiles to VRAM
    // LoadVram expects a byte address and divides by 2 internally to convert to word address
    // vramAddr is a word address, so we multiply by 2 to convert to byte address
    if(tiles && tilesize > 0) {
        //uint16_t byteAddr = vramAddr << 1;
        // Log only the first 20 VRAM writes
        if (vram_log_count < 20) {
            // Log the LoadVram call (24-bit pointer: bank + offset)
            uint32_t ptr = (uint32_t)(uintptr_t)tiles;
            uint8_t bank = (ptr >> 16) & 0xFF;
            uint16_t offset = ptr & 0xFFFF;
            // Format with leading zeros manually since minimal printf doesn't support width specifiers
            char bank_str[3], offset_str[5], dest_str[5];
            uint_to_str(bank_str, bank, 16);
            uint_to_str(offset_str, offset, 16);
            uint_to_str(dest_str, vramAddr, 16);
            char bank_padded[3], offset_padded[5], dest_padded[5];
            pad_hex_str(bank_padded, bank_str, 2);
            pad_hex_str(offset_padded, offset_str, 4);
            pad_hex_str(dest_padded, dest_str, 4);
            consoleNocashMessage("LoadVram[%u]: bgInitTileSet bg=%u src=0x%s:%s dest=0x%s size=%u\n", 
                                vram_log_count, bg, bank_padded, offset_padded, dest_padded, tilesize);
            vram_log_count++;
        }
        LoadVram((const unsigned char *)tiles, vramAddr, tilesize);
    }
    
    // Load palette to CGRAM
    // Calculate CGRAM offset: typically palette slot is bg * 16 colors
    // Each color is 2 bytes, so offset = bg * colors * 2
    if(palette && palsize > 0) {
        uint16_t cgram_offset = bg * colors * 2;
        LoadCGRam((const unsigned char *)palette, cgram_offset, palsize);
    }
    
    // Note: tileoffset and other parameters may need additional handling
    // depending on how the game uses them. This is a basic implementation.
}*/
