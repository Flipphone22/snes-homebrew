// Sega Master System.
//
// The room is shown at double size, 256 x 256, and scrolls up and down.
// The tile map is only 28 rows high, so rows are drawn as they scroll in.

#include <sms/sms.h>

#include "common.h"
#include "sega_8bit.h"

#define TILE_BANK 3u
#define SPRITE_BANK 4u

// Video memory, as GBDK lays it out: 192 background tiles, the tile map, then
// 256 tiles of which the sprites take the first part and the font the rest.
#define VRAM_MAP (VRAM_WRITE + 0x1800u)
#define MAP_ROWS 28u
#define VISIBLE_ROWS 25u // 24, plus one while scrolled part of the way
#define CAMERA_MAX 64u
#define CAMERA_TITLE 40u
#define SCREEN_HEIGHT 192u

#define FIRST_SPRITE_TILE 256u
#define FONT_ATTRIBUTE 0x01u // tile number 256 and up

#define TILE_NOT_LOADED 0xFFu

extern const uint8_t smsBackgroundTiles[]; // four tiles for each PICO-8 tile
extern const uint8_t smsSpriteTiles[];
extern const uint8_t smsFontTiles[];
extern const uint8_t smsTileIndex[];
extern const uint8_t smsSpriteLeft[]; // first tile of each half; mirrored sprites follow
extern const uint8_t smsSpriteRight[];
extern const uint8_t smsFontIndex[];
extern const uint8_t smsPalette[];
extern const uint8_t smsHairColour;
extern const uint8_t smsSpriteTileCount;
extern const uint8_t smsFontTileCount;
#if OLD_SITE
extern const uint8_t smsGuestTiles[];
extern const uint8_t smsFirstGuestTile;
extern const uint8_t smsGuestTileCount;
#endif

static uint8_t s_loadedTile[128]; // where each PICO-8 tile is in video memory
static uint8_t s_nextTile;
static uint8_t s_firstRow; // first of the 28 rows that are in the tile map
static uint8_t s_cameraY;
static uint8_t s_shakeX; // in game pixels
static TitleFlash s_flash;

// ---------------------------------------------------------------- start-up

void console_init(void)
{
    uint8_t oldBank = MAP_FRAME2;

    DISPLAY_OFF;
    set_palette(0, 1, smsPalette);
    set_palette(1, 1, smsPalette);
    console_setHairColour(8u);

    sega_loadTiles(FIRST_SPRITE_TILE, smsSpriteTileCount, SPRITE_BANK, smsSpriteTiles);
    SWITCH_ROM2(SPRITE_BANK);
    set_tile_1bpp_data(FIRST_SPRITE_TILE + smsSpriteTileCount, smsFontTileCount, smsFontTiles, 0x0007u);
    SWITCH_ROM2(oldBank);

    sega_startFrameInterrupt();
    SPRITES_8x16;
    SHOW_BKG;
    SHOW_SPRITES;
    DISPLAY_ON;
}

static void drawMapRow(uint8_t row);

// Draw the rows that the camera is about to show.
static void scrollRoom(void)
{
    uint8_t top = s_cameraY >> 3;
    while (top < s_firstRow) {
        s_firstRow--;
        drawMapRow(s_firstRow);
    }
    while (top + VISIBLE_ROWS > s_firstRow + MAP_ROWS) {
        drawMapRow((uint8_t)(s_firstRow + MAP_ROWS));
        s_firstRow++;
    }
}

void console_waitFrame(void)
{
    vsync();
    move_bkg((uint8_t)-(s_shakeX << 1), s_cameraY);
}

// ---------------------------------------------------------------- camera

static uint8_t cameraFor(int16_t playerY)
{
    int16_t camera = (playerY << 1) - (int16_t)(SCREEN_HEIGHT / 2u - 8u);
    if (camera < 0) return 0;
    if (camera > (int16_t)CAMERA_MAX) return CAMERA_MAX;
    return (uint8_t)camera;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    s_cameraY = cameraFor(player->objData.pos.y);
    scrollRoom();
    s_shakeX = SHAKE_OFFSET();
}

// ---------------------------------------------------------------- background

static void loadBackgroundTile(uint8_t tile)
{
    sega_loadTiles(s_nextTile, 4u, TILE_BANK, &smsBackgroundTiles[(uint16_t)smsTileIndex[tile] << 7]);
    s_loadedTile[tile] = s_nextTile;
    s_nextTile += 4u;
}

static uint8_t backgroundTile(uint8_t tile)
{
    if (s_loadedTile[tile] == TILE_NOT_LOADED) {
        loadBackgroundTile(tile);
    }
    return s_loadedTile[tile];
}

static uint8_t mapRowOf(uint8_t row)
{
    return (row >= MAP_ROWS) ? (uint8_t)(row - MAP_ROWS) : row;
}

// Rows and columns count 8 x 8 tiles, 32 each way.
static void drawMapRow(uint8_t row)
{
    uint8_t line[64];
    uint8_t *out = line;
    const uint8_t *cells = &roomCells[(uint8_t)((row >> 1) << 4)];
    uint8_t lower = (row & 1u) << 1;
    uint8_t i;

    for (i = 0; i < 16u; i++) {
        uint8_t tile = backgroundTile(cells[i]) + lower;
        *out++ = tile;
        *out++ = 0;
        *out++ = tile + 1u;
        *out++ = 0;
    }
    sega_copyToVram(VRAM_MAP + ((uint16_t)mapRowOf(row) << 6), line, sizeof(line));
}

static bool rowIsInMap(uint8_t row)
{
    return row >= s_firstRow && row < (uint8_t)(s_firstRow + MAP_ROWS);
}

static void writeMapTile(uint8_t column, uint8_t row, uint8_t tile, uint8_t attribute)
{
    if (rowIsInMap(row)) {
        uint8_t *address = (uint8_t *)(VRAM_MAP + ((uint16_t)mapRowOf(row) << 6) + (uint8_t)(column << 1));
        set_vram_byte(address, tile);
        set_vram_byte(address + 1, attribute);
    }
}

void console_updateCell(uint8_t cell)
{
    uint8_t tile = backgroundTile(roomCells[cell]);
    uint8_t column = (uint8_t)(cell & 15u) << 1;
    uint8_t row = (uint8_t)(cell >> 4) << 1;
    writeMapTile(column, row, tile, 0);
    writeMapTile(column + 1u, row, tile + 1u, 0);
    writeMapTile(column, row + 1u, tile + 2u, 0);
    writeMapTile(column + 1u, row + 1u, tile + 3u, 0);
}

#if OLD_SITE
// Video memory is too small for every sprite. In the two rooms with the orb and
// the telephone, which Badeline and the mirror are not in, those take her place.
static void loadGuestTiles(void)
{
    static bool guestsLoaded;
    bool guests = GLOBAL_ActiveLevel.currentRoomID == ROOM_WITH_ORB || GLOBAL_ActiveLevel.currentRoomID == ROOM_WITH_TELEPHONE;
    if (guests != guestsLoaded) {
        guestsLoaded = guests;
        sega_loadTiles(FIRST_SPRITE_TILE + smsFirstGuestTile, smsGuestTileCount, SPRITE_BANK,
                       guests ? smsGuestTiles : &smsSpriteTiles[(uint16_t)smsFirstGuestTile << 5]);
    }
}
#endif

void console_showRoom(bool title)
{
    uint8_t i;

    vsync();
    DISPLAY_OFF;
    for (i = 0; i < 128u; i++) {
        s_loadedTile[i] = TILE_NOT_LOADED;
    }
#if OLD_SITE
    loadGuestTiles();
#endif
    s_nextTile = 0;
    // Rooms start with the player coming in from below.
    s_cameraY = title ? CAMERA_TITLE : CAMERA_MAX;
    s_firstRow = 4u;
    for (i = 0; i < MAP_ROWS; i++) {
        drawMapRow((uint8_t)(s_firstRow + i));
    }
    move_bkg(0, s_cameraY);
    DISPLAY_ON;
}

// ---------------------------------------------------------------- text

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint8_t upper;
    uint8_t lower;
    uint8_t attribute = 0;
    if (character == 0u) {
        uint8_t tile = backgroundTile(roomCells[(uint8_t)(row << 4) | (uint8_t)(column >> 1)]) + (column & 1u);
        upper = tile;
        lower = tile + 2u;
    } else {
        const uint8_t *index = &smsFontIndex[(uint8_t)((character - ' ') << 1)];
        upper = smsSpriteTileCount + index[0];
        lower = smsSpriteTileCount + index[1];
        attribute = FONT_ATTRIBUTE;
    }
    row <<= 1;
    writeMapTile(column, row, upper, attribute);
    writeMapTile(column, row + 1u, lower, attribute);
}

// ---------------------------------------------------------------- sprites

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    uint8_t screenY;

    y -= s_cameraY >> 1;
    if ((uint8_t)(y + 7u) >= SCREEN_HEIGHT / 2u + 7u) {
        return;
    }
    screenY = (uint8_t)(y << 1) - (s_cameraY & 1u) - 1u; // the chip draws them a line late
    x -= s_shakeX;
    // The chip cannot place a sprite left of the screen, so drop the half that would be.
    if ((flip & SPRITE_FLIP_X) && smsSpriteLeft[SPRITE_COUNT + sprite] != SEGA_NO_SPRITE) {
        // Only sprites that need mirroring have a mirrored copy.
        if (x < 128u) sega_addSprite(smsSpriteLeft[SPRITE_COUNT + sprite], (uint8_t)(x << 1), screenY);
        if ((uint8_t)(x + 4u) < 128u) sega_addSprite(smsSpriteRight[SPRITE_COUNT + sprite], (uint8_t)(x << 1) + 8u, screenY);
    } else {
        if (x < 128u) sega_addSprite(smsSpriteLeft[sprite], (uint8_t)(x << 1), screenY);
        if ((uint8_t)(x + 4u) < 128u) sega_addSprite(smsSpriteRight[sprite], (uint8_t)(x << 1) + 8u, screenY);
    }
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    sega_setColour(1, smsHairColour, smsPalette[pico8Colour]);
}

void console_setTitleFlash(TitleFlash flash)
{
    uint8_t i;
    if (flash == s_flash) {
        return;
    }
    s_flash = flash;
    for (i = 1; i < 16u; i++) {
        sega_setColour(0, i, smsPalette[(flash == FLASH_OFF) ? i : TITLE_FLASH_COLOUR(flash)]);
    }
}
