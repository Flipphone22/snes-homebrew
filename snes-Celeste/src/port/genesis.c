// Sega Genesis / Mega Drive.
//
// The room is shown at double size, 256 x 256, and scrolls up and down.
// It is on plane A; the clouds drift behind it on plane B.

#include <stdint.h>

// SGDK's own bool would clash with the standard one that the game uses.
#define bool SgdkBool
#include <genesis.h>
#undef bool
#undef true
#undef false

#include "common.h"
#include "opn_sound.h"
#include "pico8_sound.h"

#define SCREEN_HEIGHT 224u
#define CAMERA_MAX 32u
#define CAMERA_TITLE 24u
#define PLANE_TILES 32u
#define HARDWARE_SPRITES 64u

// Palettes
#define PAL_ROOM PAL0
#define PAL_SPRITES PAL1
#define PAL_CLOUDS PAL2
#define PAL_TEXT PAL3
#define TEXT_BLACK 15u // colour 0 is transparent, so text has its own black

// Tiles in video memory
#define CLOUD_TILE TILE_USER_INDEX
#define ROOM_TILES (CLOUD_TILE + 1u)
#define SPRITE_TILES (ROOM_TILES + 128u * 4u)
#define FONT_TILES (SPRITE_TILES + SPRITE_COUNT * 4u)
#define CLOUD_COLOUR 1u

#define CLOUD_COUNT 7u
#define CLOUD_HEIGHT 2u // in tiles
#define CLOUD_SPACING 4u

extern const uint8_t genesisBackgroundTiles[]; // four tiles for each PICO-8 tile
extern const uint8_t genesisSpriteTiles[];
extern const uint8_t genesisFontTiles[];
extern const uint8_t genesisFontIndex[];
extern const uint16_t genesisPalette[];
extern const uint16_t genesisFontTileCount;
extern const uint8_t genesisHairColour;

static int16_t s_cameraY;
static int16_t s_shakeX;
static uint16_t s_spriteCount;
static uint8_t s_hair = 8u;
static TitleFlash s_flash;
static bool s_coloursChanged;
static uint16_t s_cloudPosition[CLOUD_COUNT]; // quarters of a pixel
static bool s_summitSky;

static const uint8_t cloudWidth[CLOUD_COUNT] = {8, 5, 9, 6, 4, 7, 5}; // in tiles
static const uint8_t cloudSpeed[CLOUD_COUNT] = {9, 14, 7, 12, 17, 10, 15};

static void soundInit(void);

// ---------------------------------------------------------------- start-up

static void frameInterrupt(void)
{
    GLOBAL_FrameCount++;
    sound_update();
}

static void drawClouds(void)
{
    uint16_t i;
    for (i = 0; i < CLOUD_COUNT; i++) {
        s_cloudPosition[i] = i * 397u;
        VDP_fillTileMapRect(BG_B, TILE_ATTR_FULL(PAL_CLOUDS, FALSE, FALSE, FALSE, CLOUD_TILE),
                            0, i * CLOUD_SPACING, cloudWidth[i], CLOUD_HEIGHT);
    }
}

// The hair, and the title's flash. Not while the picture is drawn, where it would show as dots.
static void setColours(void)
{
    uint16_t i;
    for (i = 1; i < 15u; i++) {
        uint16_t colour = genesisPalette[(s_flash == FLASH_OFF) ? i : TITLE_FLASH_COLOUR(s_flash)];
        PAL_setColor(PAL_ROOM * 16u + i, colour);
        PAL_setColor(PAL_TEXT * 16u + i, colour);
    }
    PAL_setColor(PAL_SPRITES * 16u + genesisHairColour, genesisPalette[s_hair]);
    s_coloursChanged = false;
}

// Dark blue clouds on black, then pink ones on purple once the orb is found.
static void setSky(bool summit)
{
    PAL_setColor(0, genesisPalette[summit ? 2 : 0]);
    PAL_setColor(PAL_CLOUDS * 16u + CLOUD_COLOUR, genesisPalette[summit ? 14 : 1]);
    s_summitSky = summit;
}

void console_init(void)
{
    static bool isStarted;
    static const u32 cloudTile[8] = {
        0x11111111, 0x11111111, 0x11111111, 0x11111111,
        0x11111111, 0x11111111, 0x11111111, 0x11111111
    };

    // The reset button leaves the variables as they were: start again from nothing.
    if (isStarted) {
        SYS_hardReset();
    }
    isStarted = true;

    VDP_setScreenWidth256();
    VDP_setPlaneSize(PLANE_TILES, PLANE_TILES, TRUE);
    VDP_setScrollingMode(HSCROLL_TILE, VSCROLL_PLANE);

    PAL_setColors(PAL_ROOM * 16u, genesisPalette, 16, CPU);
    PAL_setColors(PAL_SPRITES * 16u, genesisPalette, 16, CPU);
    PAL_setColors(PAL_TEXT * 16u, genesisPalette, 16, CPU);
    PAL_setColor(PAL_TEXT * 16u + TEXT_BLACK, genesisPalette[0]);
#if OLD_SITE
    PAL_setColor(PAL_ROOM * 16u + COLOUR_DREAM_BLACK, genesisPalette[0]);
#endif
    setColours();
    setSky(false);

    VDP_loadTileData(cloudTile, CLOUD_TILE, 1, CPU);
    VDP_loadTileData((const u32 *)genesisBackgroundTiles, ROOM_TILES, 128u * 4u, CPU);
    VDP_loadTileData((const u32 *)genesisSpriteTiles, SPRITE_TILES, SPRITE_COUNT * 4u, CPU);
    VDP_loadTileData((const u32 *)genesisFontTiles, FONT_TILES, genesisFontTileCount, CPU);
    drawClouds();

    soundInit();
    SYS_setVIntCallback(frameInterrupt);
}

// ---------------------------------------------------------------- scrolling

static void scrollClouds(void)
{
    static int16_t scroll[PLANE_TILES];
    uint16_t i;
    for (i = 0; i < CLOUD_COUNT; i++) {
        uint16_t row = i * CLOUD_SPACING;
        s_cloudPosition[i] += cloudSpeed[i];
        scroll[row] = s_cloudPosition[i] >> 2;
        scroll[row + 1u] = scroll[row];
    }
    VDP_setHorizontalScrollTile(BG_B, 0, scroll, SCREEN_HEIGHT / 8u, DMA_QUEUE);
}

static void scrollRoom(void)
{
    static int16_t scroll[PLANE_TILES];
    uint16_t i;
    if (scroll[0] != s_shakeX) {
        for (i = 0; i < PLANE_TILES; i++) {
            scroll[i] = s_shakeX;
        }
        VDP_setHorizontalScrollTile(BG_A, 0, scroll, SCREEN_HEIGHT / 8u, DMA_QUEUE);
    }
    VDP_setVerticalScrollVSync(BG_A, s_cameraY);
}

void console_waitFrame(void)
{
    bool summit = GLOBAL_PlayerData.doubleDashUnlocked;
    scrollClouds();
    scrollRoom();
    SYS_doVBlankProcess();
    if (s_coloursChanged) {
        setColours();
    }
    if (summit != s_summitSky) {
        setSky(summit);
    }
}

static int16_t cameraFor(int16_t playerY)
{
    int16_t camera = (playerY << 1) - (int16_t)(SCREEN_HEIGHT / 2u - 8u);
    if (camera < 0) return 0;
    if (camera > (int16_t)CAMERA_MAX) return CAMERA_MAX;
    return camera;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    s_cameraY = cameraFor(player->objData.pos.y);
    s_shakeX = SHAKE_OFFSET() * 2;
}

// ---------------------------------------------------------------- input

uint8_t port_getInputs(void)
{
    uint16_t pad = JOY_readJoypad(JOY_1);
    uint8_t input = 0;
    if (pad & BUTTON_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (pad & BUTTON_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (pad & BUTTON_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (pad & BUTTON_UP) input |= PORT_INPUT_UP_MASK;
    if (pad & BUTTON_START) input |= PORT_INPUT_START_MASK;
    if (pad & BUTTON_C) input |= PORT_INPUT_B_MASK; // jump
    if (pad & (BUTTON_A | BUTTON_B)) input |= PORT_INPUT_Y_MASK; // dash
    return input;
}

// ---------------------------------------------------------------- background

void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    memcpy(destination, source, size);
}

static uint16_t roomTile(uint8_t cell, uint8_t part)
{
    return TILE_ATTR_FULL(PAL_ROOM, FALSE, FALSE, FALSE, ROOM_TILES + ((uint16_t)roomCells[cell] << 2) + part);
}

void console_updateCell(uint8_t cell)
{
    uint16_t column = (cell & 15u) << 1;
    uint16_t row = (cell >> 4) << 1;
    VDP_setTileMapXY(BG_A, roomTile(cell, 0), column, row);
    VDP_setTileMapXY(BG_A, roomTile(cell, 1), column + 1u, row);
    VDP_setTileMapXY(BG_A, roomTile(cell, 2), column, row + 1u);
    VDP_setTileMapXY(BG_A, roomTile(cell, 3), column + 1u, row + 1u);
}

void console_showRoom(bool title)
{
    uint16_t cell;
    if (title) {
        s_cameraY = CAMERA_TITLE;
    }
    VDP_setEnable(FALSE);
    for (cell = 0; cell < ROOM_CELLS; cell++) {
        console_updateCell((uint8_t)cell);
    }
    VDP_setEnable(TRUE);
}

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint16_t upper;
    uint16_t lower;
    if (character == 0u) {
        uint8_t cell = (uint8_t)(row << 4) | (uint8_t)(column >> 1);
        upper = roomTile(cell, column & 1u);
        lower = roomTile(cell, (column & 1u) + 2u);
    } else {
        const uint8_t *index = &genesisFontIndex[(character - ' ') * 2u];
        upper = TILE_ATTR_FULL(PAL_TEXT, FALSE, FALSE, FALSE, FONT_TILES + index[0]);
        lower = TILE_ATTR_FULL(PAL_TEXT, FALSE, FALSE, FALSE, FONT_TILES + index[1]);
    }
    VDP_setTileMapXY(BG_A, upper, column, row * 2u);
    VDP_setTileMapXY(BG_A, lower, column, row * 2u + 1u);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    s_spriteCount = 0;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    int16_t screenY = ((int8_t)y * 2) - s_cameraY;
    if (screenY <= -16 || screenY >= (int16_t)SCREEN_HEIGHT || s_spriteCount == HARDWARE_SPRITES) {
        return;
    }
    VDP_setSpriteFull(s_spriteCount, ((int8_t)x * 2) + s_shakeX, screenY, SPRITE_SIZE(2, 2),
                      TILE_ATTR_FULL(PAL_SPRITES, FALSE, (flip & SPRITE_FLIP_Y) != 0u, (flip & SPRITE_FLIP_X) != 0u,
                                     SPRITE_TILES + ((uint16_t)sprite << 2)),
                      (uint8_t)(s_spriteCount + 1u));
    s_spriteCount++;
}

void console_endSprites(void)
{
    if (s_spriteCount == 0u) {
        VDP_setSpriteFull(0, 0, -32, SPRITE_SIZE(1, 1), 0, 0); // the list cannot be empty
        s_spriteCount = 1u;
    }
    VDP_setSpriteLink(s_spriteCount - 1u, 0);
    VDP_updateSprites(s_spriteCount, DMA_QUEUE);
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    if (pico8Colour != s_hair) {
        s_hair = pico8Colour;
        s_coloursChanged = true;
    }
}

void console_setTitleFlash(TitleFlash flash)
{
    if (flash != s_flash) {
        s_flash = flash;
        s_coloursChanged = true;
    }
}

// ---------------------------------------------------------------- sound

void opn_write(uint8_t part, uint8_t reg, uint8_t value)
{
    YM2612_writeReg(part, reg, value);
}

static void soundInit(void)
{
    Z80_requestBus(TRUE); // the sound is played from here, not by the Z80
    YM2612_reset();
    PSG_reset();
    opn_init();
}

void console_setNoise(const Voice *voice)
{
    static const uint8_t attenuation[8] = {15, 11, 9, 7, 6, 5, 4, 3};
    PSG_setNoise(PSG_NOISE_TYPE_WHITE, (voice->pitch >= 40u) ? PSG_NOISE_FREQ_CLOCK2
                                       : (voice->pitch >= 20u) ? PSG_NOISE_FREQ_CLOCK4 : PSG_NOISE_FREQ_CLOCK8);
    PSG_setEnvelope(3, attenuation[voice->volume]);
}
