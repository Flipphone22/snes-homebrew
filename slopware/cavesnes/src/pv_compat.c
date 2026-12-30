#include "common.h"
#include "pv_compat.h"
#include "snes_regs_xc.h"
#include "vdp.h"
#include "snes_video.h"
#include "snes_limits.h"
#ifdef CS_NATIVE65816
#include "native_flash.h"
#include "native_core.h"
#endif
uint16_t bg_gfx_addr[4];
uint8_t bg_enabled_state;
void bgSetMainScreen(uint8_t layers) {
    bg_enabled_state=layers&0x1f;
#ifdef CS_NATIVE65816
    if(cs_core_mode)layers=cs_core_screen_layers(layers);
    if(cs_flash_visible==1)layers&=~3u;
#endif
    if(cs_world_swapped)layers=(layers&~3u)|((layers&1)<<1)|((layers&2)>>1);
    REG_TM=layers&0x1f;
}
/**
 * Sets the VRAM address for the character data (tiles) of a specific background.
 * 
 * @param bgNumber Background number (0-3)
 * @param address VRAM Word Address (e.g., 0x2000 for 8KB offset)
 */
void bgSetGfxPtr(uint8_t bgNumber, uint16_t address) {
    if(bgNumber>=4 || address>=0x8000u || (address&0xfff)) { cs_video_faults |= CS_VIDEO_LAYOUT; return; }
    // Store in shadow array so we can combine neighbors later
    bg_gfx_addr[bgNumber & 3] = address;

    // SNES registers combine BG1/BG2 and BG3/BG4 into single bytes.
    // The register expects the address in steps of 4KB Words (0x1000).
    // So we shift right by 12 (divide by 4096).
    
    if (bgNumber < 2) {
        // Update BG1 and BG2 (REG_BG12NBA)
        // High nibble: BG2, Low nibble: BG1
        uint8_t first=cs_world_swapped?1:0;
        uint8_t val = ((bg_gfx_addr[first^1] >> 12) << 4) | (bg_gfx_addr[first] >> 12);
        REG_BG12NBA = val;
    } else {
        // Update BG3 and BG4 (REG_BG34NBA)
        // High nibble: BG4, Low nibble: BG3
        uint8_t val = ((bg_gfx_addr[3] >> 12) << 4) | (bg_gfx_addr[2] >> 12);
        REG_BG34NBA = val;
    }
}

/**
 * Sets the VRAM address and size for the tile map of a specific background.
 * 
 * @param bgNumber Background number (0-3)
 * @param address VRAM Word Address (e.g., 0x6000)
 * @param mapSize Map dimensions (SC_32x32, SC_64x32, etc.)
 */
void bgSetMapPtr(uint8_t bgNumber, uint16_t address, uint8_t mapSize) {
    uint16_t bytes=(mapSize==0 ? 2048u : mapSize==3 ? 8192u : 4096u);
    if(bgNumber>=4 || mapSize>3 || (address&0x3ff) || !snes_vram_word_fits(address,bytes)) { cs_video_faults |= CS_VIDEO_LAYOUT; return; }
    // Determine which register to write to based on bgNumber (REG_BG1SC, REG_BG2SC, etc.)
    // Registers are sequential in memory: 2107, 2108, 2109, 210A
    if(cs_world_swapped&&bgNumber<2)bgNumber^=1;
    volatile uint8_t* reg = &REG_BG1SC + (bgNumber & 3);
    
    // Format: aaaaaass
    // aaaaaa = Base Address >> 8 (which corresponds to 1KB Word steps)
    // ss = Map Size mode
    *reg = ((address >> 8) & 0xFC) | (mapSize & 0x03);
}

/**
 * Disables a specific background layer on the Main Screen (TM).
 * 
 * @param bgNumber Background number (0-3)
 */
void bgSetDisable(uint8_t bgNumber) {
    // Mask out the bit corresponding to the background
    bg_enabled_state &= ~(1 << bgNumber);
    bgSetMainScreen(bg_enabled_state);
}

/**
 * Enables a specific background layer on the Main Screen (TM).
 * (Added for completeness as bgSetDisable relies on the shared state)
 * 
 * @param bgNumber Background number (0-3)
 */
/*void bgSetEnable(uint8_t bgNumber) {
    bg_enabled_state |= (1 << bgNumber);
    bgSetMainScreen(bg_enabled_state);
}

/**
 * Initializes a tileset by copying graphics to VRAM and Palette to CGRAM,
 * then setting the Gfx pointer.
 * 
 * @param bgNumber Background number (0-3)
 * @param tileSource Pointer to tile data
 * @param tilePalette Pointer to palette data
 * @param paletteEntry Palette slot start index
 * @param tileSize Size of tile data in bytes
 * @param paletteSize Size of palette data in bytes
 * @param colorMode Color mode (e.g. BG_16COLORS)
 * @param address VRAM Word Address destination
 */
void bgInitTileSet(uint8_t bgNumber, const uint8_t *tileSource, const uint8_t *tilePalette, 
                   uint8_t paletteEntry, uint16_t tileSize, uint16_t paletteSize, 
                   uint16_t colorMode, uint16_t address) {
    
    if(!tileSize) return;
    if(!tileSource || !tilePalette || bgNumber>1 ||
       (bgNumber==0 && (address!=CS_VRAM_STAGE_WORD || tileSize>CS_VRAM_STAGE_BYTES)) ||
       (bgNumber==1 && (address!=CS_VRAM_BACK_WORD || tileSize>CS_VRAM_BACK_BYTES))) {
        cs_video_faults |= CS_VIDEO_LAYOUT; return;
    }
    // 1. Copy Tiles to VRAM
    // dmaCopyVram takes byte size, LoadVram uses word address internally in your compat layer
    dmaCopyVram(tileSource, address, tileSize);

    // 2. Copy Palette to CGRAM
    // Calculate the actual CGRAM word offset. 
    // Usually: BgNumber * 16 colors (for 4bpp) + Offset
    // Your dmaCopyCGram wrapper usually expects byte offset.
    
    uint16_t cgramOffset = 0;
    if (colorMode == BG_16COLORS) {
        // Standard 16 color mode logic from ASM
        // If paletteEntry is used, it maps to specific rows
        cgramOffset = (paletteEntry * 32); 
    } else {
        // 256 Color mode logic
        cgramOffset = paletteEntry * 2; 
    }

    LoadCGRam(tilePalette, cgramOffset, paletteSize);

    // 3. Set the Graphics Pointer register
    bgSetGfxPtr(bgNumber, address);
}
