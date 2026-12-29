// Sega Game Gear.
//
// The same video chip as the Master System, seen through a 160 x 144 window
// in the middle of its picture. The 128 x 128 room fits without scrolling.

#include <sms/sms.h>

#include "common.h"
#include "narrow_text.h"
#include "sega_8bit.h"

#define TILE_BANK 3u

// Video memory, as GBDK lays it out: 192 background tiles, the tile map, then the sprite tiles.
#define VRAM_MAP (VRAM_WRITE + 0x1800u)
#define MAP_TILES (32u * 28u)
#define FIRST_SPRITE_TILE 256u
#define TEXT_TILE_FIRST 128u
#define TEXT_COLOUR 7u

// Where the room starts: the window, plus the frame around the room.
#define ROOM_COLUMN (DEVICE_SCREEN_X_OFFSET + 2u)
#define ROOM_ROW (DEVICE_SCREEN_Y_OFFSET + 1u)

extern const uint8_t ggBackgroundTiles[];
extern const uint8_t ggSpriteTiles[];
extern const uint8_t ggFont[];
extern const uint8_t ggTileIndex[];
extern const uint8_t ggSpriteIndex[]; // mirrored sprites follow
extern const uint16_t ggPalette[];
extern const uint8_t ggHairColour;
extern const uint8_t ggFrameTile;
extern const uint8_t ggSpriteTileCount;

static uint8_t s_shakeX;
static TitleFlash s_flash;

// ---------------------------------------------------------------- start-up and frame

static void writeMap(uint8_t *address, uint8_t tile)
{
    set_vram_byte(address, tile);
    set_vram_byte(address + 1, 0);
}

void console_init(void)
{
    uint16_t i;

    sn76489_silence();
    DISPLAY_OFF;
    set_palette(0, 1, ggPalette);
    set_palette(1, 1, ggPalette);
    console_setHairColour(8u);

    sega_loadTiles(0, ggFrameTile + 1u, TILE_BANK, ggBackgroundTiles);
    sega_loadTiles(FIRST_SPRITE_TILE, ggSpriteTileCount, TILE_BANK, ggSpriteTiles);
    for (i = 0; i < MAP_TILES; i++) {
        writeMap((uint8_t *)(VRAM_MAP + (i << 1)), ggFrameTile);
    }

    sega_startFrameInterrupt();
    SPRITES_8x8;
    SHOW_BKG;
    SHOW_SPRITES;
    DISPLAY_ON;
}

void console_waitFrame(void)
{
    vsync();
    move_bkg(s_shakeX, 0);
}

void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    (void)player;
    s_shakeX = SHAKE_OFFSET();
}

// ---------------------------------------------------------------- background

static void showTile(uint8_t cell, uint8_t tile)
{
    uint16_t position = (((uint16_t)(cell & 0xF0u) << 1) | (cell & 0x0Fu)) + ROOM_ROW * 32u + ROOM_COLUMN;
    writeMap((uint8_t *)(VRAM_MAP + (position << 1)), tile);
}

void console_updateCell(uint8_t cell)
{
    showTile(cell, ggTileIndex[roomCells[cell]]);
}

void console_showRoom(bool title)
{
    uint8_t cell = 0;
    (void)title;

    text_forgetAll();
    vsync();
    DISPLAY_OFF;
    do {
        console_updateCell(cell);
        cell++;
    } while (cell != 0u);
    DISPLAY_ON;
}

// ---------------------------------------------------------------- text

static void readGlyph(uint8_t *glyph, uint8_t character)
{
    uint8_t i;
    if (character < ' ') {
        for (i = 0; i < 8u; i++) {
            glyph[i] = 0;
        }
    } else {
        sega_copyFromBank(TILE_BANK, glyph, &ggFont[(uint16_t)(character - ' ') << 3], 8u);
    }
}

void console_drawTextTile(uint8_t slot, uint8_t cell, uint8_t leftCharacter, uint8_t rightCharacter)
{
    uint8_t tile = (uint8_t)(TEXT_TILE_FIRST + slot);
    uint8_t left[8];
    uint8_t right[8];
    uint8_t pixels[32]; // four bit planes a row
    uint8_t i;
    uint8_t plane;

    readGlyph(left, leftCharacter);
    readGlyph(right, rightCharacter);
    for (i = 0; i < 8u; i++) {
        uint8_t row = (uint8_t)(left[i] << 4) | right[i];
        for (plane = 0; plane < 4u; plane++) {
            pixels[(uint8_t)(i << 2) + plane] = (TEXT_COLOUR & (1u << plane)) ? row : 0u;
        }
    }
    sega_copyToVram((uint16_t)tile << 5, pixels, sizeof(pixels));
    showTile(cell, tile);
}

// ---------------------------------------------------------------- sprites

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    uint8_t tile = ggSpriteIndex[sprite];
    // Only sprites that need mirroring have a mirrored copy.
    if ((flip & SPRITE_FLIP_X) && ggSpriteIndex[SPRITE_COUNT + sprite] != SEGA_NO_SPRITE) {
        tile = ggSpriteIndex[SPRITE_COUNT + sprite];
    }
    // The chip draws sprites a line late.
    sega_addSprite(tile, (uint8_t)(x + ROOM_COLUMN * 8u + s_shakeX), (uint8_t)(y + ROOM_ROW * 8u - 1u));
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    sega_setColour(1, ggHairColour, ggPalette[pico8Colour]);
}

void console_setTitleFlash(TitleFlash flash)
{
    uint8_t i;
    if (flash == s_flash) {
        return;
    }
    s_flash = flash;
    for (i = 1; i < 16u; i++) {
        sega_setColour(0, i, ggPalette[(flash == FLASH_OFF) ? i : TITLE_FLASH_COLOUR(flash)]);
    }
}
