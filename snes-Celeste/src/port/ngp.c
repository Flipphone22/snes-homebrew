// Neo Geo Pocket and Neo Geo Pocket Color. One ROM runs on both: at start-up
// it checks which console it is on, and uses colour when it can.
//
// The room is 128 x 128, so it fits the 160 x 152 screen without scrolling.
//
// This file goes through python/plainC.py before the compiler sees it.

#include "common.h"
#include "narrow_text.h"
#include "pico8_sound.h"

#define ROOM_LEFT 16u // where the room starts on the screen
#define ROOM_TOP 12u

// ---------------------------------------------------------------- hardware

#define REG8(address) (*(volatile uint8_t *)(address))

#define JOYPAD REG8(0x6F82)
#define JOY_UP 0x01u
#define JOY_DOWN 0x02u
#define JOY_LEFT 0x04u
#define JOY_RIGHT 0x08u
#define JOY_A 0x10u
#define JOY_B 0x20u
#define JOY_OPTION 0x40u

#define CONSOLE_TYPE REG8(0x6F91)
#define CONSOLE_COLOUR 0x10u

#define WINDOW_LEFT REG8(0x8002)
#define WINDOW_TOP REG8(0x8003)
#define WINDOW_WIDTH REG8(0x8004)
#define WINDOW_HEIGHT REG8(0x8005)
#define SPRITES_LEFT REG8(0x8020)
#define SPRITES_TOP REG8(0x8021)
#define PLANE1_X REG8(0x8032)
#define PLANE1_Y REG8(0x8033)
#define PLANE2_X REG8(0x8034)
#define PLANE2_Y REG8(0x8035)
#define BACKDROP REG8(0x8118)
#define BACKDROP_ON 0x80u

#define PLANE1_MAP ((volatile uint16_t *)0x9000)
#define PLANE2_MAP ((volatile uint16_t *)0x9800)
#define MAP_SIZE 1024u
#define MAP_PALETTE(n) ((uint16_t)(n) << 9)
#define MAP_SHADES_1 0x2000u // the second palette of the console without colour

#define SPRITE_LIST ((volatile uint8_t *)0x8800)
#define SPRITE_PALETTES ((volatile uint8_t *)0x8C00)
#define SPRITE_FLIPPED_X 0x80u
#define SPRITE_FLIPPED_Y 0x40u
#define SPRITE_SHADES_1 0x20u
#define SPRITE_IN_FRONT 0x18u
#define SPRITE_TILE_BIT_8 0x01u
#define HARDWARE_SPRITES 64u

#define TILES ((volatile uint8_t *)0xA000)
#define TILE_BYTES 16u

// Four colours each. Without colour there are only two of each kind, of four shades.
#define SPRITE_COLOURS ((volatile uint16_t *)0x8200)
#define PLANE1_COLOURS ((volatile uint16_t *)0x8280)
#define PLANE2_COLOURS ((volatile uint16_t *)0x8300)
#define BACKDROP_COLOUR (*(volatile uint16_t *)0x83E0)
#define SPRITE_SHADES ((volatile uint8_t *)0x8100)
#define PLANE1_SHADES ((volatile uint8_t *)0x8108)
#define PLANE2_SHADES ((volatile uint8_t *)0x8110)

// ---------------------------------------------------------------- layout

#define FRAME_TILE 128u
#define CLOUD_TILE 129u
#define SPRITE_TILE_FIRST 130u
#define TEXT_TILE_FIRST (SPRITE_TILE_FIRST + SPRITE_COUNT)

#define PALETTE_TEXT 15u // text and frame: 1 is dark blue, 2 black and 3 white
#define PALETTE_PLAYER 0u
#define PLAYER_HAIR 1u

#define SHADE_BLACK 7u

#define CLOUD_COUNT 5u

extern const uint8_t ngpBackgroundTiles[]; // for the console without colour
extern const uint8_t ngpSpriteTiles[];
extern const uint8_t ngpcBackgroundTiles[];
extern const uint8_t ngpcSpriteTiles[];
extern const uint8_t ngpcBackgroundPalettes[]; // the palette of each tile
extern const uint8_t ngpcSpritePalettes[];
extern const uint16_t ngpcBackgroundColours[]; // PALETTE_COLOURS of each
extern const uint16_t ngpcSpriteColours[];
extern const uint16_t ngpcPalette[]; // the 16 PICO-8 colours
extern const uint8_t ngpFont[];

#define PALETTE_COLOURS 64u

typedef struct {
    uint8_t tile;
    uint8_t attributes;
    uint8_t x;
    uint8_t y;
    uint8_t palette;
} HardwareSprite;

static bool s_colour; // running on a Neo Geo Pocket Color
static HardwareSprite s_sprites[HARDWARE_SPRITES];
static uint8_t s_spriteCount;
static volatile bool s_spritesReady;
static uint8_t s_shakeX;
static TitleFlash s_flash;
static bool s_summitSky;

// ---------------------------------------------------------------- frame

static void showSprites(void)
{
    static uint8_t lastCount = 0;
    volatile uint8_t *out = SPRITE_LIST;
    const HardwareSprite *item = s_sprites;
    uint8_t i;
    for (i = 0; i < s_spriteCount; i++) {
        out[0] = item->tile;
        out[1] = item->attributes;
        out[2] = item->x;
        out[3] = item->y;
        SPRITE_PALETTES[i] = item->palette;
        out += 4;
        item++;
    }
    for (; i < lastCount; i++) {
        out[1] = 0; // hidden
        out += 4;
    }
    lastCount = s_spriteCount;
}

// Called by the interrupt at the end of every picture.
void ngp_frame(void)
{
    GLOBAL_FrameCount++;
    if (s_spritesReady) {
        s_spritesReady = false;
        showSprites();
    }
    PLANE1_X = (uint8_t)(s_shakeX - ROOM_LEFT);
    SPRITES_LEFT = (uint8_t)(ROOM_LEFT - s_shakeX);
    PLANE2_X = (uint8_t)(GLOBAL_FrameCount >> 1);
    sound_update();
}

static void setSky(bool summit);

void console_waitFrame(void)
{
    uint16_t frame = GLOBAL_FrameCount;
    while (GLOBAL_FrameCount == frame) {
    }
    if (GLOBAL_PlayerData.doubleDashUnlocked != s_summitSky) {
        setSky(!s_summitSky);
    }
}

// ---------------------------------------------------------------- start-up

static void loadTiles(uint16_t first, const uint8_t *tiles, uint16_t count)
{
    volatile uint8_t *to = TILES + first * TILE_BYTES;
    uint16_t size = count * TILE_BYTES;
    while (size != 0u) {
        *to++ = *tiles++;
        size--;
    }
}

static void setShades(volatile uint8_t *palette, uint8_t one, uint8_t two, uint8_t three)
{
    palette[1] = one;
    palette[2] = two;
    palette[3] = three;
}

// Dark blue clouds on black, then pink ones on purple once the orb is found.
static void setSky(bool summit)
{
    s_summitSky = summit;
    if (s_colour) {
        BACKDROP_COLOUR = ngpcPalette[summit ? 2 : 0];
        PLANE2_COLOURS[1] = ngpcPalette[summit ? 14 : 1];
    }
}

static void loadRoomColours(void)
{
    uint8_t i;
    if (s_colour) {
        for (i = 0; i < PALETTE_COLOURS; i++) {
            PLANE1_COLOURS[i] = ngpcBackgroundColours[i];
        }
    } else {
        setShades(PLANE1_SHADES, 5u, 2u, 0u);
        setShades(PLANE1_SHADES + 4, 5u, SHADE_BLACK, 0u);
    }
}

static void loadColours(void)
{
    uint8_t i;
    loadRoomColours();
    if (s_colour) {
        for (i = 0; i < PALETTE_COLOURS; i++) {
            SPRITE_COLOURS[i] = ngpcSpriteColours[i];
        }
        BACKDROP = BACKDROP_ON;
    } else {
        setShades(SPRITE_SHADES, 5u, 2u, 0u);
        setShades(PLANE2_SHADES, 6u, 6u, 6u);
        BACKDROP = BACKDROP_ON | SHADE_BLACK;
    }
    setSky(false);
    console_setHairColour(8u);
}

static void drawClouds(void)
{
    static const uint8_t columns[CLOUD_COUNT] = {2, 19, 9, 25, 14};
    static const uint8_t widths[CLOUD_COUNT] = {8, 6, 7, 5, 9};
    uint8_t i;
    uint8_t x;
    for (i = 0; i < CLOUD_COUNT; i++) {
        for (x = 0; x < widths[i]; x++) {
            PLANE2_MAP[(uint16_t)(4u + i * 3u) * 32u + ((columns[i] + x) & 31u)] = CLOUD_TILE;
        }
    }
}

static void soundInit(void);

void console_init(void)
{
    uint16_t i;
    uint8_t type = CONSOLE_TYPE;

    s_colour = (type == CONSOLE_COLOUR);
    WINDOW_LEFT = 0;
    WINDOW_TOP = 0;
    WINDOW_WIDTH = 160;
    WINDOW_HEIGHT = 152;
    SPRITES_TOP = ROOM_TOP;
    PLANE1_Y = (uint8_t)(0u - ROOM_TOP);
    PLANE2_Y = 0;

    loadTiles(0, s_colour ? ngpcBackgroundTiles : ngpBackgroundTiles, SPRITE_TILE_FIRST);
    loadTiles(SPRITE_TILE_FIRST, s_colour ? ngpcSpriteTiles : ngpSpriteTiles, SPRITE_COUNT);
    loadColours();
    for (i = 0; i < MAP_SIZE; i++) {
        PLANE1_MAP[i] = FRAME_TILE | MAP_PALETTE(PALETTE_TEXT) | MAP_SHADES_1;
        PLANE2_MAP[i] = 0;
    }
    for (i = 0; i < HARDWARE_SPRITES; i++) {
        SPRITE_LIST[i * 4u + 1u] = 0;
    }
    drawClouds();
    soundInit();
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t pad = JOYPAD;
    uint8_t input = 0;
    if (pad & JOY_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (pad & JOY_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (pad & JOY_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (pad & JOY_UP) input |= PORT_INPUT_UP_MASK;
    if (pad & JOY_OPTION) input |= PORT_INPUT_START_MASK;
    if (pad & JOY_A) input |= PORT_INPUT_B_MASK; // jump
    if (pad & JOY_B) input |= PORT_INPUT_Y_MASK; // dash
    return input;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    (void)player;
    s_shakeX = SHAKE_OFFSET();
}

// ---------------------------------------------------------------- background

void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    uint8_t *to = destination;
    const uint8_t *from = source;
    while (size != 0u) {
        *to++ = *from++;
        size--;
    }
}

static void showTile(uint8_t cell, uint16_t tile)
{
    PLANE1_MAP[((uint16_t)(cell & 0xF0u) << 1) | (cell & 0x0Fu)] = tile;
}

void console_updateCell(uint8_t cell)
{
    uint8_t tile = roomCells[cell];
    showTile(cell, tile | MAP_PALETTE(ngpcBackgroundPalettes[tile]));
}

void console_showRoom(bool title)
{
    uint8_t cell = 0;
    (void)title;
    text_forgetAll();
    do {
        console_updateCell(cell);
        cell++;
    } while (cell != 0u);
}

// ---------------------------------------------------------------- text

static uint8_t glyphRow(uint8_t character, uint8_t row)
{
    return (character < ' ') ? 0u : ngpFont[(uint16_t)(character - ' ') * 8u + row];
}

// Four pixels as four pairs of bits: white (3) where there is one, black (2) where not.
static uint8_t whiteOnBlack(uint8_t pixels)
{
    uint8_t out = 0xAAu;
    if (pixels & 8u) out |= 0x40u;
    if (pixels & 4u) out |= 0x10u;
    if (pixels & 2u) out |= 0x04u;
    if (pixels & 1u) out |= 0x01u;
    return out;
}

void console_drawTextTile(uint8_t slot, uint8_t cell, uint8_t leftCharacter, uint8_t rightCharacter)
{
    uint16_t tile = TEXT_TILE_FIRST + slot;
    volatile uint8_t *out = TILES + tile * TILE_BYTES;
    uint8_t row;
    for (row = 0; row < 8u; row++) {
        out[0] = whiteOnBlack(glyphRow(rightCharacter, row)); // the right half comes first
        out[1] = whiteOnBlack(glyphRow(leftCharacter, row));
        out += 2;
    }
    showTile(cell, tile | MAP_PALETTE(PALETTE_TEXT) | MAP_SHADES_1);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    s_spritesReady = false;
    s_spriteCount = 0;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    HardwareSprite *item = &s_sprites[s_spriteCount];
    uint16_t tile = SPRITE_TILE_FIRST + sprite;
    uint8_t attributes = SPRITE_IN_FRONT;
    if (s_spriteCount == HARDWARE_SPRITES) {
        return;
    }
    if (flip & SPRITE_FLIP_X) attributes |= SPRITE_FLIPPED_X;
    if (flip & SPRITE_FLIP_Y) attributes |= SPRITE_FLIPPED_Y;
    if (tile >= 256u) attributes |= SPRITE_TILE_BIT_8;
    item->palette = ngpcSpritePalettes[sprite];
    if (item->palette == PALETTE_PLAYER) attributes |= SPRITE_SHADES_1;
    item->tile = (uint8_t)tile;
    item->attributes = attributes;
    item->x = x;
    item->y = y;
    s_spriteCount++;
}

void console_endSprites(void)
{
    s_spritesReady = true;
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    uint8_t shade = 2; // blue and green
    if (s_colour) {
        SPRITE_COLOURS[PALETTE_PLAYER * 4u + PLAYER_HAIR] = ngpcPalette[pico8Colour];
        return;
    }
    if (pico8Colour == 7u) {
        shade = 0; // white
    } else if (pico8Colour == 8u) {
        shade = 4; // red
    }
    setShades(SPRITE_SHADES + 4, shade, 5u, 0u); // hair, clothes, skin
}

void console_setTitleFlash(TitleFlash flash)
{
    static const uint8_t shades[] = {0, 0, 4, 6, SHADE_BLACK};
    uint8_t i;
    if (flash == s_flash) {
        return;
    }
    s_flash = flash;
    loadRoomColours();
    if (flash == FLASH_OFF) {
        return;
    }
    if (s_colour) {
        for (i = 0; i < PALETTE_TEXT * 4u; i++) {
            PLANE1_COLOURS[i] = ngpcPalette[TITLE_FLASH_COLOUR(flash)];
        }
        PLANE1_COLOURS[PALETTE_TEXT * 4u + 3u] = ngpcPalette[TITLE_FLASH_COLOUR(flash)];
    } else {
        setShades(PLANE1_SHADES, shades[flash], shades[flash], shades[flash]);
        PLANE1_SHADES[4 + 3] = shades[flash];
    }
}

// ---------------------------------------------------------------- sound

// The sound chip is the Master System's with a volume for each ear. The main
// processor may write to it while the Z80 is off.
#define SOUND_CHIP REG8(0x00B8)
#define SOUND_Z80 REG8(0x00B9)
#define SOUND_ON 0x55u
#define SOUND_OFF 0xAAu
#define SOUND_LEFT REG8(0x00A1)  // also the pitch of the tones
#define SOUND_RIGHT REG8(0x00A0) // also the noise

static void soundInit(void)
{
    uint8_t channel;
    SOUND_CHIP = SOUND_ON;
    SOUND_Z80 = SOUND_OFF;
    for (channel = 0; channel < 4u; channel++) {
        SOUND_LEFT = 0x9Fu | (uint8_t)(channel << 5); // silent
        SOUND_RIGHT = 0x9Fu | (uint8_t)(channel << 5);
    }
}

// 96000 / frequency, for each PICO-8 pitch.
// The lowest seven notes are out of reach and play an octave higher.
static const uint16_t tonePeriods[64] = {
    734, 693, 654, 617, 582, 550, 519, 980, 925, 873, 824, 778,
    734, 693, 654, 617, 582, 550, 519, 490, 462, 436, 412, 389,
    367, 346, 327, 309, 291, 275, 259, 245, 231, 218, 206, 194,
    183, 173, 163, 154, 146, 137, 130, 122, 116, 109, 103, 97,
    92, 87, 82, 77, 73, 69, 65, 61, 58, 55, 51, 49,
    46, 43, 41, 39
};

static const uint8_t attenuation[8] = {15, 9, 7, 5, 4, 3, 2, 1};

void console_setTone(uint8_t channel, const Voice *voice)
{
    uint8_t select = 0x80u | (uint8_t)(channel << 5);
    uint8_t quietness = select | 0x10u | attenuation[voice->volume];
    uint16_t period = tonePeriods[voice->pitch];
    if (voice->bend) {
        period -= (uint8_t)(period >> 6);
    }
    SOUND_LEFT = select | (uint8_t)(period & 15u);
    SOUND_LEFT = (uint8_t)(period >> 4);
    SOUND_LEFT = quietness;
    SOUND_RIGHT = quietness;
}

void console_setNoise(const Voice *voice)
{
    static uint8_t lastRate = 0;
    uint8_t quietness = 0xF0u | attenuation[voice->volume];
    uint8_t rate = 0xE4u | ((voice->pitch >= 40u) ? 0u : ((voice->pitch >= 20u) ? 1u : 2u));
    if (rate != lastRate) { // each write starts the same noise again, which soon sounds like a tone
        lastRate = rate;
        SOUND_RIGHT = rate;
    }
    SOUND_LEFT = quietness;
    SOUND_RIGHT = quietness;
}
