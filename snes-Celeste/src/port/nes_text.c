#ifndef __NES__
#define __NES__
#endif

#include "port.h"

#include <stdbool.h>
#include <stdint.h>

#define PICO8_FONT_STORAGE __attribute__((section(".prg_rom_0.rodata")))
#include "../../python/pico8_font_snes.h"
#undef PICO8_FONT_STORAGE

#define PPU_STATUS (*(volatile uint8_t *)0x2002)
#define PPU_ADDR   (*(volatile uint8_t *)0x2006)
#define PPU_DATA   (*(volatile uint8_t *)0x2007)

#define NES_TEXT_TILE_BASE 155u
#define NES_MONUMENT_TEXT_TILE_BASE 202u
#define NES_FLAG_TEXT_SPRITE_TILE_BASE 192u
#define NES_FLAG_SPRITE_TILE_BASE 232u
#define NES_TEXT_MAX_LINES 3u
#define NES_TEXT_MAX_CHARS 23u
#define NES_TEXT_LINE_TILES 15u
#define NES_TEXT_GLYPH_W 4u
#define NES_MONUMENT_TEXT_GLYPH_COUNT 18u
#define NES_FLAG_TEXT_GLYPH_COUNT 20u
#define NES_FLAG_SPRITE_TILE_COUNT 12u
#define NES_MONUMENT_RESTORE_FIRST_ROW 48u
#define NES_MONUMENT_RESTORE_ROW_COUNT 7u
#define NES_MONUMENT_ATTR_RUN_LEN 6u
#define NES_MONUMENT_ATTR_TOP_ADDR 0x2BE1u
#define NES_MONUMENT_ATTR_BOTTOM_ADDR 0x2BE9u
#define NES_MONUMENT_TEXT_RUN_BATCH 4u
#define NES_MONUMENT_ATTR_RUN_BATCH 3u
#define NES_MONUMENT_NO_HALF_PENDING 0xFFu
#define NES_TEXT_CODE __attribute__((noinline, section(".prg_rom_0")))

uint8_t g_nesTextPending = 0u;

static uint8_t s_nesTextX[NES_TEXT_MAX_LINES];
static uint8_t s_nesTextY[NES_TEXT_MAX_LINES];
static uint8_t s_nesTextLength[NES_TEXT_MAX_LINES];
static uint8_t s_nesTextAdvance[NES_TEXT_MAX_LINES];
static uint8_t s_nesTextRevealed[NES_TEXT_MAX_LINES];
static unsigned char s_nesTextChars[NES_TEXT_MAX_LINES][NES_TEXT_MAX_CHARS];
static uint8_t s_nesTextActiveMask = 0u;
static uint8_t s_nesTextSetupMask = 0u;
static uint8_t s_nesTextSetupBottomMask = 0u;
static uint8_t s_nesTextClearMask = 0u;
static uint8_t s_nesTextClearBottomMask = 0u;
static uint8_t s_nesTextAttrSetupPending = 0u;
static uint8_t s_nesTextAttrRestorePending = 0u;
static uint8_t s_nesTextAttrRunCol = 0u;
static uint8_t s_nesTextStaticMonument = 0u;
static uint8_t s_nesTextFastStatic = 0u;
static uint8_t s_nesTextStaticRunCol = 0u;
static uint8_t s_nesTextVariant = 0u;
static uint16_t s_nesTextDirtyTiles[NES_TEXT_MAX_LINES];
static uint8_t s_nesTextStaticDrawn[NES_TEXT_MAX_LINES];
static uint8_t s_nesTextStaticHalfPending[NES_TEXT_MAX_LINES];
static uint8_t s_nesTextChrBuf[16];

static const unsigned char s_nesMonumentGlyphs[NES_MONUMENT_TEXT_GLYPH_COUNT + 1u] =
    " -abcdehilmnoprstu";
static const unsigned char s_nesFlagGlyphs[NES_FLAG_TEXT_GLYPH_COUNT + 1u] =
    " -:0123456789adehstx";

PORT_DATA_BANK0
static const unsigned char s_nesFlagSpriteChr[NES_FLAG_SPRITE_TILE_COUNT][16u] = {
    {0x0du, 0x0eu, 0x0bu, 0x1bu, 0x18u, 0x10u, 0x30u, 0x30u, 0x03u, 0x03u, 0x03u, 0x03u, 0x00u, 0x00u, 0x00u, 0x00u},
    {0x40u, 0xa0u, 0xd5u, 0xfau, 0x3fu, 0x1fu, 0x00u, 0x00u, 0xc0u, 0xf0u, 0xffu, 0xffu, 0x3fu, 0x1fu, 0x00u, 0x00u},
    {0x20u, 0x60u, 0x60u, 0x60u, 0x40u, 0xc0u, 0xc0u, 0xc0u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u},
    {0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u},
    {0x0cu, 0x0eu, 0x09u, 0x1au, 0x1bu, 0x11u, 0x30u, 0x30u, 0x00u, 0x02u, 0x03u, 0x03u, 0x03u, 0x01u, 0x00u, 0x00u},
    {0x00u, 0x00u, 0x00u, 0x82u, 0x55u, 0xabu, 0xfeu, 0x3cu, 0x00u, 0x00u, 0x00u, 0x83u, 0xffu, 0xffu, 0xfeu, 0x3cu},
    {0x20u, 0x60u, 0x60u, 0x60u, 0x40u, 0xc0u, 0xc0u, 0xc0u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u},
    {0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u},
    {0x0cu, 0x0cu, 0x09u, 0x1au, 0x1bu, 0x13u, 0x30u, 0x30u, 0x00u, 0x00u, 0x03u, 0x03u, 0x03u, 0x03u, 0x00u, 0x00u},
    {0x15u, 0x2au, 0x57u, 0xbfu, 0xf0u, 0xc0u, 0x00u, 0x00u, 0x1fu, 0x3fu, 0xffu, 0xffu, 0xf0u, 0xc0u, 0x00u, 0x00u},
    {0x20u, 0x60u, 0x60u, 0x60u, 0x40u, 0xc0u, 0xc0u, 0xc0u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u},
    {0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u}
};

PORT_DATA_BANK0
static const uint8_t s_nesMonumentRestoreTileRows[2u][NES_MONUMENT_RESTORE_ROW_COUNT][NES_TEXT_MAX_CHARS] = {
    {
        {14u, 13u, 14u, 13u, 14u, 108u, 109u, 1u, 1u, 108u, 109u, 1u, 2u, 19u, 20u, 3u, 4u, 13u, 14u, 13u, 14u, 13u, 14u},
        {18u, 17u, 18u, 17u, 23u, 110u, 111u, 15u, 16u, 110u, 111u, 1u, 8u, 21u, 22u, 9u, 10u, 17u, 18u, 17u, 18u, 17u, 18u},
        {14u, 13u, 14u, 25u, 26u, 64u, 65u, 112u, 113u, 94u, 1u, 19u, 20u, 1u, 2u, 40u, 41u, 114u, 14u, 13u, 14u, 13u, 14u},
        {18u, 17u, 18u, 32u, 33u, 78u, 79u, 115u, 116u, 100u, 1u, 21u, 22u, 1u, 8u, 29u, 47u, 40u, 117u, 17u, 18u, 17u, 18u},
        {0u, 0u, 0u, 6u, 7u, 27u, 28u, 118u, 119u, 94u, 1u, 19u, 20u, 1u, 2u, 40u, 41u, 40u, 41u, 0u, 0u, 0u, 0u},
        {31u, 0u, 0u, 11u, 12u, 34u, 35u, 120u, 121u, 100u, 1u, 21u, 22u, 1u, 8u, 29u, 47u, 29u, 47u, 0u, 0u, 0u, 0u},
        {0u, 0u, 0u, 6u, 7u, 27u, 28u, 118u, 119u, 94u, 1u, 19u, 20u, 1u, 2u, 40u, 41u, 92u, 93u, 24u, 0u, 0u, 124u}
    },
    {
        {13u, 12u, 13u, 12u, 13u, 73u, 90u, 1u, 1u, 73u, 90u, 1u, 2u, 18u, 19u, 3u, 4u, 12u, 13u, 12u, 13u, 12u, 13u},
        {17u, 16u, 17u, 16u, 21u, 91u, 9u, 14u, 15u, 91u, 9u, 1u, 8u, 18u, 20u, 9u, 10u, 16u, 17u, 16u, 17u, 16u, 17u},
        {13u, 12u, 13u, 23u, 24u, 55u, 24u, 55u, 92u, 79u, 1u, 18u, 19u, 1u, 2u, 26u, 26u, 93u, 94u, 12u, 13u, 12u, 13u},
        {17u, 16u, 17u, 28u, 29u, 67u, 68u, 67u, 95u, 83u, 1u, 18u, 20u, 1u, 8u, 26u, 26u, 26u, 96u, 16u, 17u, 16u, 17u},
        {0u, 0u, 0u, 6u, 7u, 0u, 25u, 97u, 98u, 79u, 1u, 18u, 19u, 1u, 2u, 26u, 26u, 26u, 26u, 0u, 0u, 0u, 0u},
        {27u, 0u, 0u, 11u, 0u, 30u, 0u, 99u, 100u, 83u, 1u, 18u, 20u, 1u, 8u, 26u, 26u, 26u, 26u, 0u, 0u, 0u, 0u},
        {0u, 0u, 0u, 6u, 7u, 0u, 25u, 97u, 98u, 79u, 1u, 18u, 19u, 1u, 2u, 26u, 26u, 77u, 78u, 22u, 0u, 0u, 102u}
    }
};

PORT_DATA_BANK0
static const uint8_t s_nesMonumentRestoreAttrRows[2u][2u][NES_MONUMENT_ATTR_RUN_LEN] = {
    {
        {80u, 16u, 69u, 85u, 64u, 80u},
        {5u, 0u, 0u, 17u, 85u, 5u}
    },
    {
        {80u, 16u, 69u, 85u, 64u, 80u},
        {5u, 0u, 0u, 17u, 85u, 5u}
    }
};

NES_TEXT_CODE static void nes_text_clear_chars(uint8_t line) {
    for (uint8_t i = 0u; i < NES_TEXT_MAX_CHARS; i++) {
        s_nesTextChars[line][i] = ' ';
    }
}

NES_TEXT_CODE static uint8_t nes_text_char_index(uint8_t line, uint8_t x) {
    uint8_t px = (uint8_t)(x - s_nesTextX[line]);
    uint8_t advance = s_nesTextAdvance[line];
    uint8_t idx = 0u;
    while (px >= advance && idx < NES_TEXT_MAX_CHARS) {
        px = (uint8_t)(px - advance);
        idx++;
    }
    return idx;
}

NES_TEXT_CODE static void nes_text_update_pending(void) {
    g_nesTextPending = (s_nesTextSetupMask | s_nesTextSetupBottomMask |
                        s_nesTextClearMask | s_nesTextClearBottomMask |
                        s_nesTextAttrSetupPending | s_nesTextAttrRestorePending) != 0u;
    for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
        if (s_nesTextDirtyTiles[line] != 0u) {
            g_nesTextPending = 1u;
            return;
        }
        if (s_nesTextStaticMonument != 0u &&
            (s_nesTextStaticHalfPending[line] != NES_MONUMENT_NO_HALF_PENDING ||
             s_nesTextStaticDrawn[line] < s_nesTextRevealed[line])) {
            g_nesTextPending = 1u;
            return;
        }
    }
}

NES_TEXT_CODE static uint8_t nes_text_line_for_y(uint8_t y) {
    for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
        if ((s_nesTextActiveMask & (uint8_t)(1u << line)) != 0u &&
            s_nesTextY[line] == y) {
            return line;
        }
    }
    return 0xFFu;
}

NES_TEXT_CODE static uint8_t nes_text_alloc_line(uint8_t y) {
    uint8_t line = nes_text_line_for_y(y);
    if (line != 0xFFu) {
        return line;
    }
    for (line = 0u; line < NES_TEXT_MAX_LINES; line++) {
        if ((s_nesTextActiveMask & (uint8_t)(1u << line)) == 0u) {
            s_nesTextActiveMask |= (uint8_t)(1u << line);
            return line;
        }
    }
    return 0xFFu;
}

NES_TEXT_CODE static uint8_t nes_text_tile_count(uint8_t line) {
    uint8_t length = s_nesTextLength[line];
    uint8_t advance = s_nesTextAdvance[line];
    uint16_t width;
    if (length == 0u) {
        return 0u;
    }
    width = (uint16_t)((uint16_t)(length - 1u) * advance + NES_TEXT_GLYPH_W);
    width = (uint16_t)((width + 7u) >> 3);
    return (width > NES_TEXT_LINE_TILES) ? NES_TEXT_LINE_TILES : (uint8_t)width;
}

NES_TEXT_CODE static void nes_text_mark_all_dirty(uint8_t line) {
    s_nesTextDirtyTiles[line] = (uint16_t)((1u << NES_TEXT_LINE_TILES) - 1u);
    nes_text_update_pending();
}

NES_TEXT_CODE static uint16_t nes_text_nt_addr(uint8_t line, uint8_t scrollY) {
    uint16_t sy = (uint16_t)s_nesTextY[line] + scrollY;
    uint16_t base = 0x2000u;
    if (sy >= 240u) {
        sy = (uint16_t)(sy - 240u);
        base = 0x2800u;
    }
    return (uint16_t)(base + ((sy >> 3) * 32u) + (s_nesTextX[line] >> 3));
}

NES_TEXT_CODE static uint16_t nes_text_nt_addr_row(uint8_t line, uint8_t row, uint8_t scrollY) {
    uint16_t sy = (uint16_t)s_nesTextY[line] + (uint16_t)(row << 3) + scrollY;
    uint16_t base = 0x2000u;
    if (sy >= 240u) {
        sy = (uint16_t)(sy - 240u);
        base = 0x2800u;
    }
    return (uint16_t)(base + ((sy >> 3) * 32u) + (s_nesTextX[line] >> 3));
}

NES_TEXT_CODE static void nes_text_copy_to_ppu(uint16_t ppuAddr, const uint8_t *src, uint8_t count) {
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(ppuAddr >> 8);
    PPU_ADDR = (uint8_t)ppuAddr;
    while (count != 0u) {
        PPU_DATA = *src++;
        count--;
    }
}

NES_TEXT_CODE static void nes_text_write_run_to_nt(uint8_t line, uint8_t scrollY) {
    uint8_t tiles = nes_text_tile_count(line);
    uint8_t tileId = (uint8_t)(NES_TEXT_TILE_BASE + (line * NES_TEXT_LINE_TILES));
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(nes_text_nt_addr(line, scrollY) >> 8);
    PPU_ADDR = (uint8_t)nes_text_nt_addr(line, scrollY);
    for (uint8_t col = 0u; col < tiles; col++) {
        PPU_DATA = (uint8_t)(tileId + col);
    }
}

NES_TEXT_CODE static void nes_text_write_blank_run_to_nt(uint8_t line, uint8_t scrollY) {
    uint8_t tiles = nes_text_tile_count(line);
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(nes_text_nt_addr(line, scrollY) >> 8);
    PPU_ADDR = (uint8_t)nes_text_nt_addr(line, scrollY);
    for (uint8_t col = 0u; col < tiles; col++) {
        PPU_DATA = 0u;
    }
}

NES_TEXT_CODE static void nes_text_write_static_run_to_nt(uint8_t line, uint8_t row, uint8_t scrollY) {
    uint8_t remaining = (uint8_t)(NES_TEXT_MAX_CHARS - s_nesTextStaticRunCol);
    uint8_t count = (remaining > NES_MONUMENT_TEXT_RUN_BATCH) ? NES_MONUMENT_TEXT_RUN_BATCH : remaining;
    uint16_t addr = (uint16_t)(nes_text_nt_addr_row(line, row, scrollY) + s_nesTextStaticRunCol);
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    for (uint8_t col = 0u; col < count; col++) {
        PPU_DATA = (uint8_t)(NES_MONUMENT_TEXT_TILE_BASE + row);
    }
    s_nesTextStaticRunCol = (uint8_t)(s_nesTextStaticRunCol + count);
}

NES_TEXT_CODE static void nes_text_write_static_restore_run_to_nt(uint8_t line, uint8_t row, uint8_t scrollY) {
    uint16_t sy = (uint16_t)s_nesTextY[line] + (uint16_t)(row << 3) + scrollY;
    uint8_t tileY = (uint8_t)(sy >> 3);
    uint8_t restoreRow = 0u;
    const uint8_t *tiles;
    uint8_t remaining = (uint8_t)(NES_TEXT_MAX_CHARS - s_nesTextStaticRunCol);
    uint8_t count = (remaining > NES_MONUMENT_TEXT_RUN_BATCH) ? NES_MONUMENT_TEXT_RUN_BATCH : remaining;
    uint16_t addr = (uint16_t)(nes_text_nt_addr_row(line, row, scrollY) + s_nesTextStaticRunCol);
    if (tileY >= NES_MONUMENT_RESTORE_FIRST_ROW) {
        restoreRow = (uint8_t)(tileY - NES_MONUMENT_RESTORE_FIRST_ROW);
        if (restoreRow >= NES_MONUMENT_RESTORE_ROW_COUNT) {
            restoreRow = 0u;
        }
    }
    tiles = &s_nesMonumentRestoreTileRows[s_nesTextVariant & 1u][restoreRow][s_nesTextStaticRunCol];
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    for (uint8_t col = 0u; col < count; col++) {
        PPU_DATA = *tiles++;
    }
    s_nesTextStaticRunCol = (uint8_t)(s_nesTextStaticRunCol + count);
}

NES_TEXT_CODE static void nes_text_write_static_attrs_to_nt(uint8_t restore) {
    const uint8_t *top = s_nesMonumentRestoreAttrRows[s_nesTextVariant & 1u][0u];
    const uint8_t *bottom = s_nesMonumentRestoreAttrRows[s_nesTextVariant & 1u][1u];
    uint8_t runCol = s_nesTextAttrRunCol;
    uint8_t count;
    uint16_t addr;
    const uint8_t *src;
    if (runCol < NES_MONUMENT_ATTR_RUN_LEN) {
        count = (uint8_t)(NES_MONUMENT_ATTR_RUN_LEN - runCol);
        if (count > NES_MONUMENT_ATTR_RUN_BATCH) {
            count = NES_MONUMENT_ATTR_RUN_BATCH;
        }
        addr = (uint16_t)(NES_MONUMENT_ATTR_TOP_ADDR + runCol);
        src = &top[runCol];
    } else {
        runCol = (uint8_t)(runCol - NES_MONUMENT_ATTR_RUN_LEN);
        count = (uint8_t)(NES_MONUMENT_ATTR_RUN_LEN - runCol);
        if (count > NES_MONUMENT_ATTR_RUN_BATCH) {
            count = NES_MONUMENT_ATTR_RUN_BATCH;
        }
        addr = (uint16_t)(NES_MONUMENT_ATTR_BOTTOM_ADDR + runCol);
        src = &bottom[runCol];
    }
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    for (uint8_t col = 0u; col < count; col++) {
        PPU_DATA = restore ? *src++ : 0u;
    }
    s_nesTextAttrRunCol = (uint8_t)(s_nesTextAttrRunCol + count);
}

NES_TEXT_CODE static uint8_t nes_text_static_tile_for_char(unsigned char ch, uint8_t row) {
    for (uint8_t glyph = 0u; glyph < NES_MONUMENT_TEXT_GLYPH_COUNT; glyph++) {
        if (s_nesMonumentGlyphs[glyph] == ch) {
            return (uint8_t)(NES_MONUMENT_TEXT_TILE_BASE + (glyph << 1u) + row);
        }
    }
    return (uint8_t)(NES_MONUMENT_TEXT_TILE_BASE + row);
}

NES_TEXT_CODE static void nes_text_write_static_char_half_to_nt(uint8_t line, uint8_t charIndex, uint8_t row, uint8_t scrollY) {
    uint16_t addr = (uint16_t)(nes_text_nt_addr_row(line, row, scrollY) + charIndex);
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    PPU_DATA = nes_text_static_tile_for_char(s_nesTextChars[line][charIndex], row);
}

NES_TEXT_CODE static void nes_text_write_static_attr_for_char(uint8_t line, uint8_t charIndex, uint8_t row, uint8_t scrollY) {
    uint16_t sy = (uint16_t)s_nesTextY[line] + (uint16_t)(row << 3) + scrollY;
    uint16_t attrBase = 0x23C0u;
    uint8_t tileX = (uint8_t)((s_nesTextX[line] >> 3u) + charIndex);
    uint8_t tileY;
    uint16_t addr;
    if (sy >= 240u) {
        sy = (uint16_t)(sy - 240u);
        attrBase = 0x2BC0u;
    }
    tileY = (uint8_t)(sy >> 3);
    addr = (uint16_t)(attrBase + (((uint16_t)tileY >> 2u) * 8u) + (tileX >> 2u));
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(addr >> 8);
    PPU_ADDR = (uint8_t)addr;
    PPU_DATA = 0u;
}

NES_TEXT_CODE static void nes_text_build_chr_tile(uint8_t line, uint8_t tileCol) {
    uint8_t tilePx = (uint8_t)(tileCol << 3);
    for (uint8_t i = 0u; i < sizeof(s_nesTextChrBuf); i++) {
        s_nesTextChrBuf[i] = 0u;
    }
    for (uint8_t row = 0u; row < 8u; row++) {
        uint8_t plane = 0u;
        uint8_t chPx = 0u;
        for (uint8_t chIdx = 0u; chIdx < s_nesTextRevealed[line]; chIdx++) {
            uint8_t glyphRow;
            if ((uint8_t)(chPx + NES_TEXT_GLYPH_W) <= tilePx ||
                chPx >= (uint8_t)(tilePx + 8u)) {
                chPx = (uint8_t)(chPx + s_nesTextAdvance[line]);
                continue;
            }
            glyphRow = pico8_font_rows[s_nesTextChars[line][chIdx] & 0x7Fu][row];
            for (uint8_t gx = 0u; gx < NES_TEXT_GLYPH_W; gx++) {
                uint8_t px = (uint8_t)(chPx + gx);
                if (px >= tilePx && px < (uint8_t)(tilePx + 8u) &&
                    (glyphRow & (uint8_t)(0x80u >> gx)) != 0u) {
                    plane |= (uint8_t)(0x80u >> (px & 7u));
                }
            }
            chPx = (uint8_t)(chPx + s_nesTextAdvance[line]);
        }
        s_nesTextChrBuf[row] = plane;
    }
}

NES_TEXT_CODE static void nes_text_build_monument_glyph_tile(unsigned char ch, uint8_t rowHalf) {
    for (uint8_t i = 0u; i < sizeof(s_nesTextChrBuf); i++) {
        s_nesTextChrBuf[i] = 0u;
    }
    for (uint8_t row = 0u; row < 8u; row++) {
        uint8_t srcRow = (uint8_t)(((rowHalf << 3) + row) >> 1);
        uint8_t glyphRow = pico8_font_rows[ch & 0x7Fu][srcRow];
        uint8_t plane = 0u;
        for (uint8_t gx = 0u; gx < NES_TEXT_GLYPH_W; gx++) {
            if ((glyphRow & (uint8_t)(0x80u >> gx)) != 0u) {
                uint8_t bit = (uint8_t)(0xC0u >> (gx << 1));
                plane |= bit;
            }
        }
        s_nesTextChrBuf[row] = plane;
        s_nesTextChrBuf[(uint8_t)(row + 8u)] = plane;
    }
}

NES_TEXT_CODE
void nes_text_reset_banked(void) {
    s_nesTextActiveMask = 0u;
    s_nesTextSetupMask = 0u;
    s_nesTextSetupBottomMask = 0u;
    s_nesTextClearMask = 0u;
    s_nesTextClearBottomMask = 0u;
    s_nesTextAttrSetupPending = 0u;
    s_nesTextAttrRestorePending = 0u;
    s_nesTextAttrRunCol = 0u;
    s_nesTextStaticMonument = 0u;
    s_nesTextFastStatic = 0u;
    s_nesTextStaticRunCol = 0u;
    s_nesTextVariant = 0u;
    for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
        s_nesTextDirtyTiles[line] = 0u;
        s_nesTextStaticDrawn[line] = 0u;
        s_nesTextStaticHalfPending[line] = NES_MONUMENT_NO_HALF_PENDING;
    }
    g_nesTextPending = 0u;
}

NES_TEXT_CODE
void nes_text_preload_monument_banked(uint8_t variant) {
    s_nesTextStaticMonument = 1u;
    s_nesTextVariant = (uint8_t)(variant & 1u);
    for (uint8_t glyph = 0u; glyph < NES_MONUMENT_TEXT_GLYPH_COUNT; glyph++) {
        for (uint8_t row = 0u; row < 2u; row++) {
            nes_text_build_monument_glyph_tile(s_nesMonumentGlyphs[glyph], row);
            nes_text_copy_to_ppu((uint16_t)((NES_MONUMENT_TEXT_TILE_BASE + (glyph << 1) + row) << 4),
                                 s_nesTextChrBuf,
                                 sizeof(s_nesTextChrBuf));
        }
    }
}

NES_TEXT_CODE
void nes_text_preload_flag_sprite_banked(void) {
    for (uint8_t tile = 0u; tile < NES_FLAG_SPRITE_TILE_COUNT; tile++) {
        nes_text_copy_to_ppu((uint16_t)(0x1000u + ((uint16_t)(NES_FLAG_SPRITE_TILE_BASE + tile) << 4)),
                             s_nesFlagSpriteChr[tile],
                             16u);
    }
}

NES_TEXT_CODE
void nes_text_preload_monument_sprite_banked(void) {
    for (uint8_t glyph = 0u; glyph < NES_FLAG_TEXT_GLYPH_COUNT; glyph++) {
        for (uint8_t row = 0u; row < 2u; row++) {
            nes_text_build_monument_glyph_tile(s_nesFlagGlyphs[glyph], row);
            nes_text_copy_to_ppu((uint16_t)(0x1000u + ((uint16_t)(NES_FLAG_TEXT_SPRITE_TILE_BASE + (glyph << 1) + row) << 4)),
                                 s_nesTextChrBuf,
                                 sizeof(s_nesTextChrBuf));
        }
    }
}

NES_TEXT_CODE
void nes_text_set_fast_static_banked(uint8_t enabled) {
    s_nesTextFastStatic = enabled;
}

NES_TEXT_CODE
bool nes_text_reserve_banked(uint8_t x, uint8_t y, uint8_t length, uint8_t advancePx) {
    uint8_t line = nes_text_alloc_line(y);
    uint8_t lineMask;
    if (line == 0xFFu || length == 0u || advancePx == 0u) {
        return false;
    }
    lineMask = (uint8_t)(1u << line);
    if (length > NES_TEXT_MAX_CHARS) {
        length = NES_TEXT_MAX_CHARS;
    }
    s_nesTextX[line] = x;
    s_nesTextY[line] = y;
    s_nesTextLength[line] = length;
    s_nesTextAdvance[line] = advancePx;
    s_nesTextRevealed[line] = 0u;
    nes_text_clear_chars(line);
    s_nesTextStaticDrawn[line] = 0u;
    s_nesTextStaticHalfPending[line] = NES_MONUMENT_NO_HALF_PENDING;
    s_nesTextClearMask &= (uint8_t)~lineMask;
    s_nesTextClearBottomMask &= (uint8_t)~lineMask;
    s_nesTextSetupMask &= (uint8_t)~lineMask;
    s_nesTextSetupBottomMask &= (uint8_t)~lineMask;
    if (s_nesTextStaticMonument != 0u) {
        s_nesTextAttrSetupPending = 0u;
        s_nesTextAttrRestorePending = 0u;
        s_nesTextAttrRunCol = 0u;
        s_nesTextStaticRunCol = 0u;
        s_nesTextDirtyTiles[line] = 0u;
        nes_text_update_pending();
    } else {
        s_nesTextSetupMask |= lineMask;
        nes_text_mark_all_dirty(line);
    }
    return true;
}

NES_TEXT_CODE
bool nes_text_clear_banked(uint8_t x, uint8_t y, uint8_t length, uint8_t advancePx) {
    uint8_t line;
    (void)x;
    (void)length;
    (void)advancePx;
    line = nes_text_line_for_y(y);
    if (line == 0xFFu) {
        return true;
    }
    s_nesTextRevealed[line] = 0u;
    nes_text_clear_chars(line);
    s_nesTextStaticDrawn[line] = 0u;
    s_nesTextStaticHalfPending[line] = NES_MONUMENT_NO_HALF_PENDING;
    if (s_nesTextStaticMonument != 0u) {
        uint8_t lineMask = (uint8_t)(1u << line);
        s_nesTextSetupMask &= (uint8_t)~lineMask;
        s_nesTextSetupBottomMask &= (uint8_t)~lineMask;
        s_nesTextClearMask |= lineMask;
        s_nesTextClearBottomMask |= lineMask;
        s_nesTextAttrRestorePending = 1u;
        s_nesTextAttrRunCol = 0u;
        s_nesTextStaticRunCol = 0u;
        s_nesTextDirtyTiles[line] = 0u;
        nes_text_update_pending();
    } else {
        nes_text_mark_all_dirty(line);
    }
    return true;
}

NES_TEXT_CODE
void nes_text_draw_pico8_n_banked(const unsigned char *text, uint8_t length, uint8_t x, uint8_t y) {
    uint8_t line = nes_text_line_for_y(y);
    if (line == 0xFFu || s_nesTextAdvance[line] == 0u) {
        return;
    }
    if (s_nesTextStaticMonument != 0u) {
        for (uint8_t i = 0u; i < length; i++) {
            uint8_t charX = (uint8_t)(x + (i * s_nesTextAdvance[line]));
            uint8_t charIndex = nes_text_char_index(line, charX);
            if (charIndex < s_nesTextLength[line] && charIndex < NES_TEXT_MAX_CHARS) {
                s_nesTextChars[line][charIndex] = text[i];
                if (s_nesTextRevealed[line] <= charIndex) {
                    s_nesTextRevealed[line] = (uint8_t)(charIndex + 1u);
                }
            }
        }
        nes_text_update_pending();
        return;
    }
    for (uint8_t i = 0u; i < length; i++) {
        uint8_t charX = (uint8_t)(x + (i * s_nesTextAdvance[line]));
        uint8_t charIndex = nes_text_char_index(line, charX);
        uint8_t px;
        uint8_t col0;
        uint8_t col1;
        if (charIndex >= s_nesTextLength[line] || charIndex >= NES_TEXT_MAX_CHARS) {
            continue;
        }
        s_nesTextChars[line][charIndex] = text[i];
        if (s_nesTextRevealed[line] <= charIndex) {
            s_nesTextRevealed[line] = (uint8_t)(charIndex + 1u);
        }
        px = (uint8_t)(charIndex * s_nesTextAdvance[line]);
        col0 = (uint8_t)(px >> 3);
        col1 = (uint8_t)((px + NES_TEXT_GLYPH_W - 1u) >> 3);
        if (col0 < NES_TEXT_LINE_TILES) {
            s_nesTextDirtyTiles[line] |= (uint16_t)(1u << col0);
        }
        if (col1 < NES_TEXT_LINE_TILES) {
            s_nesTextDirtyTiles[line] |= (uint16_t)(1u << col1);
        }
    }
    nes_text_update_pending();
}

NES_TEXT_CODE
void nes_text_flush_one_banked(uint8_t scrollY) {
    if (s_nesTextClearMask != 0u) {
        for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
            if ((s_nesTextClearMask & (uint8_t)(1u << line)) != 0u) {
                if (s_nesTextStaticMonument != 0u) {
                    nes_text_write_static_restore_run_to_nt(line, 0u, scrollY);
                } else {
                    nes_text_write_blank_run_to_nt(line, scrollY);
                }
                if (s_nesTextStaticMonument == 0u || s_nesTextStaticRunCol >= NES_TEXT_MAX_CHARS) {
                    s_nesTextStaticRunCol = 0u;
                    s_nesTextClearMask &= (uint8_t)~(uint8_t)(1u << line);
                }
                nes_text_update_pending();
                return;
            }
        }
    }
    if (s_nesTextClearBottomMask != 0u) {
        for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
            if ((s_nesTextClearBottomMask & (uint8_t)(1u << line)) != 0u) {
                nes_text_write_static_restore_run_to_nt(line, 1u, scrollY);
                if (s_nesTextStaticRunCol >= NES_TEXT_MAX_CHARS) {
                    s_nesTextStaticRunCol = 0u;
                    s_nesTextClearBottomMask &= (uint8_t)~(uint8_t)(1u << line);
                    s_nesTextActiveMask &= (uint8_t)~(uint8_t)(1u << line);
                }
                nes_text_update_pending();
                return;
            }
        }
    }
    if (s_nesTextAttrRestorePending != 0u && s_nesTextActiveMask == 0u) {
        nes_text_write_static_attrs_to_nt(1u);
        if (s_nesTextAttrRunCol >= (NES_MONUMENT_ATTR_RUN_LEN * 2u)) {
            s_nesTextAttrRunCol = 0u;
            s_nesTextAttrRestorePending = 0u;
        }
        nes_text_update_pending();
        return;
    }
    if (s_nesTextAttrSetupPending != 0u) {
        nes_text_write_static_attrs_to_nt(0u);
        if (s_nesTextAttrRunCol >= (NES_MONUMENT_ATTR_RUN_LEN * 2u)) {
            s_nesTextAttrRunCol = 0u;
            s_nesTextAttrSetupPending = 0u;
        }
        nes_text_update_pending();
        return;
    }
    if (s_nesTextSetupMask != 0u) {
        for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
            if ((s_nesTextSetupMask & (uint8_t)(1u << line)) != 0u) {
                if (s_nesTextStaticMonument != 0u) {
                    nes_text_write_static_run_to_nt(line, 0u, scrollY);
                } else {
                    nes_text_write_run_to_nt(line, scrollY);
                }
                if (s_nesTextStaticMonument == 0u || s_nesTextStaticRunCol >= NES_TEXT_MAX_CHARS) {
                    s_nesTextStaticRunCol = 0u;
                    s_nesTextSetupMask &= (uint8_t)~(uint8_t)(1u << line);
                }
                nes_text_update_pending();
                return;
            }
        }
    }
    if (s_nesTextSetupBottomMask != 0u) {
        for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
            if ((s_nesTextSetupBottomMask & (uint8_t)(1u << line)) != 0u) {
                nes_text_write_static_run_to_nt(line, 1u, scrollY);
                if (s_nesTextStaticRunCol >= NES_TEXT_MAX_CHARS) {
                    s_nesTextStaticRunCol = 0u;
                    s_nesTextSetupBottomMask &= (uint8_t)~(uint8_t)(1u << line);
                }
                nes_text_update_pending();
                return;
            }
        }
    }
    if (s_nesTextStaticMonument != 0u) {
        if (s_nesTextFastStatic != 0u) {
            for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
                if ((s_nesTextActiveMask & (uint8_t)(1u << line)) == 0u ||
                    s_nesTextStaticDrawn[line] >= s_nesTextRevealed[line]) {
                    continue;
                }
                for (uint8_t row = 0u; row < 2u; row++) {
                    uint16_t addr = nes_text_nt_addr_row(line, row, scrollY);
                    (void)PPU_STATUS;
                    PPU_ADDR = (uint8_t)(addr >> 8);
                    PPU_ADDR = (uint8_t)addr;
                    for (uint8_t charIndex = 0u; charIndex < s_nesTextRevealed[line]; charIndex++) {
                        PPU_DATA = nes_text_static_tile_for_char(s_nesTextChars[line][charIndex], row);
                    }
                }
                for (uint8_t charIndex = 0u; charIndex < s_nesTextRevealed[line]; charIndex++) {
                    nes_text_write_static_attr_for_char(line, charIndex, 0u, scrollY);
                    nes_text_write_static_attr_for_char(line, charIndex, 1u, scrollY);
                }
                s_nesTextStaticDrawn[line] = s_nesTextRevealed[line];
                s_nesTextStaticHalfPending[line] = NES_MONUMENT_NO_HALF_PENDING;
                nes_text_update_pending();
                return;
            }
        }
        for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
            if ((s_nesTextActiveMask & (uint8_t)(1u << line)) == 0u) {
                continue;
            }
            if (s_nesTextStaticHalfPending[line] != NES_MONUMENT_NO_HALF_PENDING) {
                uint8_t charIndex = s_nesTextStaticHalfPending[line];
                nes_text_write_static_attr_for_char(line, charIndex, 1u, scrollY);
                nes_text_write_static_char_half_to_nt(line, charIndex, 1u, scrollY);
                s_nesTextStaticHalfPending[line] = NES_MONUMENT_NO_HALF_PENDING;
                s_nesTextStaticDrawn[line] = (uint8_t)(charIndex + 1u);
                nes_text_update_pending();
                return;
            }
            if (s_nesTextStaticDrawn[line] < s_nesTextRevealed[line]) {
                uint8_t charIndex = s_nesTextStaticDrawn[line];
                nes_text_write_static_attr_for_char(line, charIndex, 0u, scrollY);
                nes_text_write_static_char_half_to_nt(line, charIndex, 0u, scrollY);
                s_nesTextStaticHalfPending[line] = charIndex;
                nes_text_update_pending();
                return;
            }
        }
    }
    for (uint8_t line = 0u; line < NES_TEXT_MAX_LINES; line++) {
        uint16_t dirty = s_nesTextDirtyTiles[line];
        if (dirty != 0u) {
            for (uint8_t col = 0u; col < NES_TEXT_LINE_TILES; col++) {
                if ((dirty & (uint16_t)(1u << col)) != 0u) {
                    nes_text_build_chr_tile(line, col);
                    nes_text_copy_to_ppu((uint16_t)((NES_TEXT_TILE_BASE + (line * NES_TEXT_LINE_TILES) + col) << 4),
                                         s_nesTextChrBuf,
                                         sizeof(s_nesTextChrBuf));
                    s_nesTextDirtyTiles[line] &= (uint16_t)~(uint16_t)(1u << col);
                    nes_text_update_pending();
                    return;
                }
            }
        }
    }
    nes_text_update_pending();
}
