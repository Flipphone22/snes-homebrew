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

#define NES_MONUMENT_TEXT_TILE_BASE 202u
#define NES_FLAG_TEXT_SPRITE_TILE_BASE 192u
#define NES_FLAG_SPRITE_TILE_BASE 232u
#define NES_TEXT_GLYPH_W 4u
#define NES_MONUMENT_TEXT_GLYPH_COUNT 18u
#define NES_FLAG_TEXT_GLYPH_COUNT 20u
#define NES_FLAG_SPRITE_TILE_COUNT 12u
#define NES_TEXT_CODE __attribute__((noinline, section(".prg_rom_0")))

// The monument's text covers tiles 6 to 27 of rows 48 to 53 of the room, which the moving
// background leaves alone. A letter is one tile wide and two high. The edges are on even
// tiles, so no palette is shared with the picture around the text.
#define TEXT_LINES 3u
#define TEXT_COLUMNS 22u
#define TEXT_ROWS (TEXT_LINES * 2u)
#define TEXT_FIRST_TILE_X 6u
#define TEXT_TILES_ADDR 0x2A46u
#define TEXT_LETTERS (TEXT_LINES * PORT_MONUMENT_TEXT_LINE_LEN)
#define PALETTE_ROWS 2u
#define PALETTE_ROW_BYTES 6u
#define PALETTES_ADDR 0x2BE1u // each byte holds the palettes of 4 x 4 tiles, from tile 4
#define RESTORE_STEPS (TEXT_ROWS + 1u) // the rows of tiles, then the palettes

// Bytes in s_writes, to be sent to the video chip in the next vertical blank.
uint8_t g_nesTextPending = 0u;

// For each run of bytes: the high and low byte of its address, its length and the bytes.
static uint8_t s_writes[3u + TEXT_COLUMNS];
static unsigned char s_letters[TEXT_LETTERS];
static uint8_t s_lettersShown;     // letters the game has shown
static uint8_t s_lettersWritten;   // letters that are on the screen
static uint8_t s_restoreStepsLeft; // steps left to put the picture back
static uint8_t s_textVariant;
static uint8_t s_palettes[PALETTE_ROWS][PALETTE_ROW_BYTES];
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

// The picture under the text, in the two art styles.
PORT_DATA_BANK0
static const uint8_t s_pictureTiles[2u][TEXT_ROWS][TEXT_COLUMNS] = {
    {
        {13u, 14u, 13u, 14u, 108u, 109u, 1u, 1u, 108u, 109u, 1u, 2u, 19u, 20u, 3u, 4u, 13u, 14u, 13u, 14u, 13u, 14u},
        {17u, 18u, 17u, 23u, 110u, 111u, 15u, 16u, 110u, 111u, 1u, 8u, 21u, 22u, 9u, 10u, 17u, 18u, 17u, 18u, 17u, 18u},
        {13u, 14u, 25u, 26u, 64u, 65u, 112u, 113u, 94u, 1u, 19u, 20u, 1u, 2u, 40u, 41u, 114u, 14u, 13u, 14u, 13u, 14u},
        {17u, 18u, 32u, 33u, 78u, 79u, 115u, 116u, 100u, 1u, 21u, 22u, 1u, 8u, 29u, 47u, 40u, 117u, 17u, 18u, 17u, 18u},
        {0u, 0u, 6u, 7u, 27u, 28u, 118u, 119u, 94u, 1u, 19u, 20u, 1u, 2u, 40u, 41u, 40u, 41u, 0u, 0u, 0u, 0u},
        {0u, 0u, 11u, 12u, 34u, 35u, 120u, 121u, 100u, 1u, 21u, 22u, 1u, 8u, 29u, 47u, 29u, 47u, 0u, 0u, 0u, 0u}
    },
    {
        {12u, 13u, 12u, 13u, 73u, 90u, 1u, 1u, 73u, 90u, 1u, 2u, 18u, 19u, 3u, 4u, 12u, 13u, 12u, 13u, 12u, 13u},
        {16u, 17u, 16u, 21u, 91u, 9u, 14u, 15u, 91u, 9u, 1u, 8u, 18u, 20u, 9u, 10u, 16u, 17u, 16u, 17u, 16u, 17u},
        {12u, 13u, 23u, 24u, 55u, 24u, 55u, 92u, 79u, 1u, 18u, 19u, 1u, 2u, 26u, 26u, 93u, 94u, 12u, 13u, 12u, 13u},
        {16u, 17u, 28u, 29u, 67u, 68u, 67u, 95u, 83u, 1u, 18u, 20u, 1u, 8u, 26u, 26u, 26u, 96u, 16u, 17u, 16u, 17u},
        {0u, 0u, 6u, 7u, 0u, 25u, 97u, 98u, 79u, 1u, 18u, 19u, 1u, 2u, 26u, 26u, 26u, 26u, 0u, 0u, 0u, 0u},
        {0u, 0u, 11u, 0u, 30u, 0u, 99u, 100u, 83u, 1u, 18u, 20u, 1u, 8u, 26u, 26u, 26u, 26u, 0u, 0u, 0u, 0u}
    }
};

PORT_DATA_BANK0
static const uint8_t s_picturePalettes[PALETTE_ROWS][PALETTE_ROW_BYTES] = {
    {80u, 16u, 69u, 85u, 64u, 80u},
    {5u, 0u, 0u, 17u, 85u, 5u}
};

NES_TEXT_CODE static void nes_text_copy_to_ppu(uint16_t ppuAddr, const uint8_t *src, uint8_t count) {
    (void)PPU_STATUS;
    PPU_ADDR = (uint8_t)(ppuAddr >> 8);
    PPU_ADDR = (uint8_t)ppuAddr;
    while (count != 0u) {
        PPU_DATA = *src++;
        count--;
    }
}

NES_TEXT_CODE static void nes_text_add_run(uint16_t ppuAddr, const uint8_t *bytes, uint8_t count) {
    uint8_t *write = &s_writes[g_nesTextPending];
    *write++ = (uint8_t)(ppuAddr >> 8);
    *write++ = (uint8_t)ppuAddr;
    *write++ = count;
    g_nesTextPending = (uint8_t)(g_nesTextPending + 3u + count);
    while (count != 0u) {
        *write++ = *bytes++;
        count--;
    }
}

NES_TEXT_CODE static uint8_t nes_text_tile_for_letter(unsigned char letter) {
    uint8_t glyph = NES_MONUMENT_TEXT_GLYPH_COUNT - 1u;
    while (glyph != 0u && s_nesMonumentGlyphs[glyph] != letter) {
        glyph--;
    }
    return (uint8_t)(NES_MONUMENT_TEXT_TILE_BASE + (glyph << 1u));
}

NES_TEXT_CODE static void nes_text_prepare_letter(void) {
    uint8_t column = s_lettersWritten;
    uint8_t line = 0u;
    uint8_t tileX;
    uint8_t tile;
    uint8_t mask;
    uint8_t *palettes;
    uint16_t addr = TEXT_TILES_ADDR;

    while (column >= PORT_MONUMENT_TEXT_LINE_LEN) {
        column = (uint8_t)(column - PORT_MONUMENT_TEXT_LINE_LEN);
        line++;
        addr += 64u;
    }
    tile = nes_text_tile_for_letter(s_letters[s_lettersWritten]);
    s_lettersWritten++;
    if (column >= TEXT_COLUMNS) {
        return; // the space at the end of a line
    }

    addr += column;
    nes_text_add_run(addr, &tile, 1u);
    tile++;
    nes_text_add_run((uint16_t)(addr + 32u), &tile, 1u);

    // White is in palette 0. Only the 2 x 2 tiles around the letter change.
    tileX = (uint8_t)(TEXT_FIRST_TILE_X + column);
    mask = (tileX & 2u) ? 0x0Cu : 0x03u;
    if (line != 1u) {
        mask = (uint8_t)(mask << 4);
    }
    column = (uint8_t)((tileX >> 2) - 1u);
    line = (line != 0u) ? 1u : 0u;
    palettes = &s_palettes[line][column];
    if ((*palettes & mask) != 0u) {
        *palettes &= (uint8_t)~mask;
        nes_text_add_run((uint16_t)(PALETTES_ADDR + (uint8_t)(line << 3) + column), palettes, 1u);
    }
}

NES_TEXT_CODE static void nes_text_reset_palettes(void) {
    for (uint8_t row = 0u; row < PALETTE_ROWS; row++) {
        for (uint8_t i = 0u; i < PALETTE_ROW_BYTES; i++) {
            s_palettes[row][i] = s_picturePalettes[row][i];
        }
    }
}

NES_TEXT_CODE static void nes_text_prepare_restore(void) {
    uint8_t row = (uint8_t)(RESTORE_STEPS - s_restoreStepsLeft);
    s_restoreStepsLeft--;
    if (row < TEXT_ROWS) {
        nes_text_add_run((uint16_t)(TEXT_TILES_ADDR + (uint8_t)(row << 5)), s_pictureTiles[s_textVariant][row], TEXT_COLUMNS);
        return;
    }
    nes_text_reset_palettes();
    nes_text_add_run(PALETTES_ADDR, s_palettes[0], PALETTE_ROW_BYTES);
    nes_text_add_run(PALETTES_ADDR + 8u, s_palettes[1], PALETTE_ROW_BYTES);
}

// Gets the next few bytes ready, so that little is left to do in the vertical blank.
NES_TEXT_CODE void nes_text_prepare_banked(void) {
    if (g_nesTextPending != 0u) {
        return;
    }
    if (s_restoreStepsLeft != 0u) {
        nes_text_prepare_restore();
    } else if (s_lettersWritten != s_lettersShown) {
        nes_text_prepare_letter();
    }
}

NES_TEXT_CODE void nes_text_flush_banked(void) {
    uint8_t i = 0u;
    while (i < g_nesTextPending) {
        uint8_t count;
        PPU_ADDR = s_writes[i++];
        PPU_ADDR = s_writes[i++];
        count = s_writes[i++];
        do {
            PPU_DATA = s_writes[i++];
        } while (--count != 0u);
    }
    g_nesTextPending = 0u;
}

NES_TEXT_CODE void nes_text_show_letter_banked(unsigned char letter) {
    if (s_lettersShown < TEXT_LETTERS) {
        s_letters[s_lettersShown] = letter;
        s_lettersShown++;
    }
}

NES_TEXT_CODE void nes_text_clear_banked(void) {
    if (s_lettersShown != 0u) {
        s_lettersShown = 0u;
        s_lettersWritten = 0u;
        s_restoreStepsLeft = RESTORE_STEPS;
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

NES_TEXT_CODE void nes_text_reset_banked(void) {
    s_lettersShown = 0u;
    s_lettersWritten = 0u;
    s_restoreStepsLeft = 0u;
    g_nesTextPending = 0u;
}

// The credits before the title screen. A line is two tiles high and a letter one wide.
#define SCREEN_COLUMNS 32u
#define CREDIT_LENGTH 28u
#define FIRST_LETTER ' '
#define LETTERS_END 0x80u
typedef struct {
    uint8_t line;
    uint8_t inSecondPalette; // at most one of the lines 2n and 2n + 1: they share their palettes
    char text[CREDIT_LENGTH + 1u];
} Credit;

PORT_DATA_BANK0
static const Credit s_credits[] = {
    {4u, 1u, "original game by"},
    {5u, 0u, "matt thorson"},
    {6u, 0u, "noel berry"},
    {8u, 1u, "nes graphics"},
    {9u, 0u, "benjamin_why8"},
    {10u, 0u, "reddit.com/u/benjamin_why8"}
};

// Draws all credits. The screen is off.
NES_TEXT_CODE void nes_text_draw_credits_banked(void) {
    for (uint8_t letter = FIRST_LETTER; letter < LETTERS_END; letter++) {
        for (uint8_t half = 0u; half < 2u; half++) {
            nes_text_build_monument_glyph_tile(letter, half);
            nes_text_copy_to_ppu((uint16_t)(((letter - FIRST_LETTER) * 2u + half) << 4), s_nesTextChrBuf, sizeof(s_nesTextChrBuf));
        }
    }

    PPU_ADDR = 0x20u;
    PPU_ADDR = 0x00u;
    for (uint16_t i = 0u; i < 0x400u; i++) {
        PPU_DATA = 0u; // a space, or the first palette
    }

    for (uint8_t i = 0u; i < sizeof(s_credits) / sizeof(s_credits[0]); i++) {
        const Credit *credit = &s_credits[i];
        uint8_t length = 0u;
        uint16_t addr;
        while (credit->text[length] != '\0') {
            length++;
        }
        addr = (uint16_t)(0x2000u + ((uint16_t)credit->line << 6) + ((SCREEN_COLUMNS - length) >> 1));
        for (uint8_t half = 0u; half < 2u; half++) {
            PPU_ADDR = (uint8_t)(addr >> 8);
            PPU_ADDR = (uint8_t)addr;
            for (uint8_t column = 0u; column < length; column++) {
                PPU_DATA = (uint8_t)((uint8_t)(credit->text[column] - FIRST_LETTER) * 2u + half);
            }
            addr += SCREEN_COLUMNS;
        }
        if (credit->inSecondPalette) {
            PPU_ADDR = 0x23u;
            PPU_ADDR = (uint8_t)(0xC0u + ((credit->line >> 1) << 3));
            for (uint8_t column = 0u; column < SCREEN_COLUMNS / 4u; column++) {
                PPU_DATA = (credit->line & 1u) ? 0x50u : 0x05u;
            }
        }
    }
}

// Loads the letters, and writes the ones on the screen again if the art style has changed.
// The screen is off.
NES_TEXT_CODE void nes_text_load_monument_banked(uint8_t variant) {
    s_textVariant = variant;
    s_restoreStepsLeft = 0u;
    s_lettersWritten = 0u;
    g_nesTextPending = 0u;
    nes_text_reset_palettes();
    for (uint8_t glyph = 0u; glyph < NES_MONUMENT_TEXT_GLYPH_COUNT; glyph++) {
        for (uint8_t row = 0u; row < 2u; row++) {
            nes_text_build_monument_glyph_tile(s_nesMonumentGlyphs[glyph], row);
            nes_text_copy_to_ppu((uint16_t)((NES_MONUMENT_TEXT_TILE_BASE + (glyph << 1) + row) << 4),
                                 s_nesTextChrBuf,
                                 sizeof(s_nesTextChrBuf));
        }
    }
    while (s_lettersWritten != s_lettersShown) {
        nes_text_prepare_letter();
        nes_text_flush_banked();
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
