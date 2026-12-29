// WonderSwan and WonderSwan Color. One ROM runs on both: at start-up it checks
// which console it is on, and uses 16-colour tiles when it can.
//
// The room is 128 x 128, so it fits the 224 x 144 screen without scrolling.
// The console draws 75 pictures a second. The game and its sound keep to 60
// with a timer.

#include <string.h>
#include <wonderful.h>
#include <ws.h>
#include <wse/memory.h>

#include "common.h"
#include "narrow_text.h"
#include "pico8_sound.h"

#define ROOM_COLUMN 6u // where the room starts on the screen, in tiles
#define ROOM_ROW 1u
#define ROOM_LEFT (ROOM_COLUMN * 8u)
#define ROOM_TOP (ROOM_ROW * 8u)

// Backgrounds use palettes 0 to 15 and sprites 8 to 15. Without colour, only
// palettes 4 to 7 and 12 to 15 have a see-through colour 0.
#define PAL_CLOUDS 0u
#define PAL_TEXT 1u
#define PAL_FRAME 2u
#define PAL_ROOM 4u
#define PAL_OBJECTS 12u
#define PAL_PLAYER 13u
#define SPRITE_PALETTE(n) WS_SPRITE_ATTR_PALETTE((n) - 8u)

#define FRAME_TILE 128u
#define CLOUD_TILE 129u
#define SPRITE_TILE_FIRST 130u
#define TEXT_TILE_FIRST (SPRITE_TILE_FIRST + SPRITE_COUNT)

#define TEXT_COLOUR 7u
#define BLACK_IN_TILES 15u // colour 0 is see-through

#define CLOUD_COUNT 5u

#define GAME_LINES (12000u / 60u) // the timer counts 12000 lines a second

// Shades of the original WonderSwan, 0 for white to 7 for black.
#define SHADES(c0, c1, c2, c3) ((c0) | ((c1) << 4) | ((c2) << 8) | ((c3) << 12))
#define SHADES_NORMAL SHADES(7u, 5u, 2u, 0u)
#define SHADES_CLOUDS SHADES(7u, 6u, 6u, 6u)
#define SHADE_BLACK 7u

extern const uint8_t __far wsBackgroundTiles[]; // four shades
extern const uint8_t __far wsSpriteTiles[];
extern const uint8_t __far wscBackgroundTiles[]; // 16 colours
extern const uint8_t __far wscSpriteTiles[];
extern const uint8_t __far wsFont[];
extern const uint16_t __far wscPalette[];
extern const uint8_t __far wscHairColour;

WSE_RESERVE_TILES(330, 330); // every tile the game uses: a plain number, for the assembler

static bool s_colour; // running on a WonderSwan Color
static ws_sprite_table_t *s_sprites; // the list being built; the other one is shown
static uint8_t s_spriteCount;
static uint8_t s_shakeX;
static TitleFlash s_flash;
static bool s_summitSky;

// ---------------------------------------------------------------- frame

__attribute__((assume_ss_data, interrupt)) void __far timerInterrupt(void)
{
    GLOBAL_FrameCount++;
    sound_update();
    ws_int_ack(WS_INT_ACK_HBL_TIMER);
}

__attribute__((assume_ss_data, interrupt)) void __far pictureInterrupt(void)
{
    ws_display_scroll_screen1_to((uint8_t)(GLOBAL_FrameCount >> 1), 0);
    ws_display_scroll_screen2_to(s_shakeX, 0);
    ws_int_ack(WS_INT_ACK_VBLANK);
}

static void setSky(bool summit);

void console_waitFrame(void)
{
    uint16_t frame = GLOBAL_FrameCount;
    while (GLOBAL_FrameCount == frame) {
        ia16_halt();
    }
    if (GLOBAL_PlayerData.doubleDashUnlocked != s_summitSky) {
        setSky(!s_summitSky);
    }
}

// ---------------------------------------------------------------- start-up

static void setShades(uint8_t palette, uint16_t shades)
{
    outportw(WS_SCR_PAL_0_PORT + palette * 2u, shades);
}

// Dark blue clouds on black, then pink ones on purple once the orb is found.
static void setSky(bool summit)
{
    s_summitSky = summit;
    if (s_colour) {
        WS_DISPLAY_COLOR_MEM(PAL_CLOUDS)[0] = wscPalette[summit ? 2 : 0];
        WS_DISPLAY_COLOR_MEM(PAL_CLOUDS)[1] = wscPalette[summit ? 14 : 1];
    }
}

static void loadColours(void)
{
    static const uint8_t palettes[] = {PAL_TEXT, PAL_FRAME, PAL_ROOM, PAL_OBJECTS, PAL_PLAYER};
    uint8_t i;
    for (i = 0; i < sizeof(palettes); i++) {
        memcpy(WS_DISPLAY_COLOR_MEM(palettes[i]), wscPalette, 32u);
    }
    WS_DISPLAY_COLOR_MEM(PAL_TEXT)[BLACK_IN_TILES] = wscPalette[0];
    WS_DISPLAY_COLOR_MEM(PAL_FRAME)[BLACK_IN_TILES] = wscPalette[0];
#if OLD_SITE
    WS_DISPLAY_COLOR_MEM(PAL_ROOM)[COLOUR_DREAM_BLACK] = wscPalette[0];
#endif
}

static void loadShades(void)
{
    ws_display_set_shade_lut(WS_DISPLAY_SHADE_LUT_DEFAULT);
    setShades(PAL_CLOUDS, SHADES_CLOUDS);
    setShades(PAL_TEXT, SHADES_NORMAL);
    setShades(PAL_FRAME, SHADES_NORMAL);
    setShades(PAL_ROOM, SHADES_NORMAL);
    setShades(PAL_OBJECTS, SHADES_NORMAL);
}

static void loadTiles(void)
{
    if (s_colour) {
        memcpy(WS_TILE_4BPP_MEM(0), wscBackgroundTiles, SPRITE_TILE_FIRST * 32u);
        memcpy(WS_TILE_4BPP_MEM(SPRITE_TILE_FIRST), wscSpriteTiles, SPRITE_COUNT * 32u);
    } else {
        memcpy(WS_TILE_MEM(0), wsBackgroundTiles, SPRITE_TILE_FIRST * 16u);
        memcpy(WS_TILE_MEM(SPRITE_TILE_FIRST), wsSpriteTiles, SPRITE_COUNT * 16u);
    }
}

static void drawClouds(void)
{
    static const uint8_t columns[CLOUD_COUNT] = {2, 19, 9, 25, 14};
    static const uint8_t widths[CLOUD_COUNT] = {8, 6, 7, 5, 9};
    uint8_t i;
    ws_screen_fill_tiles(&wse_screen1, 0, 0, 0, 32, 32);
    for (i = 0; i < CLOUD_COUNT; i++) {
        uint8_t x;
        for (x = 0; x < widths[i]; x++) {
            ws_screen_put_tile(&wse_screen1, CLOUD_TILE | WS_SCREEN_ATTR_PALETTE(PAL_CLOUDS),
                               (columns[i] + x) & 31u, 3u + i * 3u);
        }
    }
}

static void soundInit(void);

void console_init(void)
{
    ws_display_set_control(0);
    s_colour = ws_system_set_mode(WS_MODE_COLOR_4BPP);
    loadTiles();
    if (s_colour) {
        loadColours();
    } else {
        loadShades();
    }
    outportb(WS_DISPLAY_BACK_PORT, s_colour ? 0u : SHADE_BLACK);
    setSky(false);
    console_setHairColour(8u);

    drawClouds();
    ws_screen_fill_tiles(&wse_screen2, FRAME_TILE | WS_SCREEN_ATTR_PALETTE(PAL_FRAME), 0, 0, 32, 32);
    ws_display_set_screen_addresses(&wse_screen1, &wse_screen2);
    ws_display_set_sprite_window(ROOM_LEFT, ROOM_TOP, 128, 128);
    s_sprites = &wse_sprites1;
    console_beginSprites();
    console_endSprites();
    soundInit();

    ws_int_set_handler(WS_INT_HBL_TIMER, timerInterrupt);
    ws_int_set_handler(WS_INT_VBLANK, pictureInterrupt);
    ws_timer_hblank_start_repeat(GAME_LINES);
    ws_int_set_enabled(WS_INT_ENABLE_HBL_TIMER | WS_INT_ENABLE_VBLANK);
    ia16_enable_irq();
    ws_display_set_control(WS_DISPLAY_CTRL_SCR1_ENABLE | WS_DISPLAY_CTRL_SCR2_ENABLE |
                           WS_DISPLAY_CTRL_SPR_ENABLE | WS_DISPLAY_CTRL_SPR_WIN_ENABLE);
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint16_t pad = ws_keypad_scan();
    uint8_t input = 0;
    if (pad & WS_KEY_X1) input |= PORT_INPUT_UP_MASK;
    if (pad & WS_KEY_X2) input |= PORT_INPUT_RIGHT_MASK;
    if (pad & WS_KEY_X3) input |= PORT_INPUT_DOWN_MASK;
    if (pad & WS_KEY_X4) input |= PORT_INPUT_LEFT_MASK;
    if (pad & WS_KEY_START) input |= PORT_INPUT_START_MASK;
    if (pad & WS_KEY_A) input |= PORT_INPUT_B_MASK; // jump
    if (pad & WS_KEY_B) input |= PORT_INPUT_Y_MASK; // dash
    return input;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    (void)player;
    s_shakeX = SHAKE_OFFSET();
}

// ---------------------------------------------------------------- background

void console_copyRoomData(void *destination, const void FAR_DATA *source, uint16_t size)
{
    memcpy(destination, source, size);
}

static void showTile(uint8_t cell, uint16_t tile)
{
    ws_screen_put_tile(&wse_screen2, tile, ROOM_COLUMN + (cell & 15u), ROOM_ROW + (cell >> 4));
}

void console_updateCell(uint8_t cell)
{
    showTile(cell, roomCells[cell] | WS_SCREEN_ATTR_PALETTE(PAL_ROOM));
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
    return (character < ' ') ? 0u : wsFont[(uint16_t)(character - ' ') * 8u + row];
}

void console_drawTextTile(uint8_t slot, uint8_t cell, uint8_t leftCharacter, uint8_t rightCharacter)
{
    uint16_t tile = TEXT_TILE_FIRST + slot;
    uint8_t row;
    for (row = 0; row < 8u; row++) {
        uint8_t pixels = (uint8_t)(glyphRow(leftCharacter, row) << 4) | glyphRow(rightCharacter, row);
        if (s_colour) {
            // White (7) where there is a pixel, black (15) where there is none.
            WS_TILE_4BPP_MEM(tile)->row[row] = 0x00FFFFFFul | ((uint32_t)(uint8_t)~pixels << 24);
        } else {
            WS_TILE_MEM(tile)->row[row] = pixels * 0x0101u;
        }
    }
    showTile(cell, tile | WS_SCREEN_ATTR_PALETTE(PAL_TEXT));
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    s_spriteCount = 0;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    ws_sprite_t *item = &s_sprites->entry[s_spriteCount];
    bool isPlayer = IS_PLAYER_SPRITE(sprite) || sprite == SPRITE_HAIR_BIG || sprite == SPRITE_HAIR_SMALL;
    if (s_spriteCount == WS_SPRITE_MAX_COUNT) {
        return;
    }
    item->attr = (SPRITE_TILE_FIRST + sprite) | ((uint16_t)flip << 14) | WS_SPRITE_ATTR_PRIORITY
                 | (isPlayer ? SPRITE_PALETTE(PAL_PLAYER) : SPRITE_PALETTE(PAL_OBJECTS));
    item->y = y + ROOM_TOP;
    item->x = x + ROOM_LEFT - s_shakeX;
    s_spriteCount++;
}

void console_endSprites(void)
{
    outportb(WS_SPR_COUNT_PORT, s_spriteCount);
    ws_display_set_sprite_address(s_sprites);
    s_sprites = (s_sprites == &wse_sprites1) ? &wse_sprites2 : &wse_sprites1;
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    uint16_t shade;
    if (s_colour) {
        WS_DISPLAY_COLOR_MEM(PAL_PLAYER)[wscHairColour] = wscPalette[pico8Colour];
        return;
    }
    switch (pico8Colour) {
        case 7: // white
            shade = 0;
            break;
        case 8: // red
            shade = 4;
            break;
        default: // blue and green
            shade = 2;
            break;
    }
    setShades(PAL_PLAYER, SHADES(0u, shade, 5u, 0u)); // see-through, hair, clothes, skin
}

void console_setTitleFlash(TitleFlash flash)
{
    static const uint16_t shades[] = {
        SHADES_NORMAL, SHADES(7u, 0u, 0u, 0u), SHADES(7u, 4u, 4u, 4u), SHADES(7u, 6u, 6u, 6u), SHADES(7u, 7u, 7u, 7u)
    };
    uint8_t i;
    if (flash == s_flash) {
        return;
    }
    s_flash = flash;
    if (!s_colour) {
        setShades(PAL_ROOM, shades[flash]);
        setShades(PAL_TEXT, shades[flash]);
        return;
    }
    for (i = 1; i < BLACK_IN_TILES; i++) {
        uint16_t colour = wscPalette[(flash == FLASH_OFF) ? i : TITLE_FLASH_COLOUR(flash)];
        WS_DISPLAY_COLOR_MEM(PAL_ROOM)[i] = colour;
        WS_DISPLAY_COLOR_MEM(PAL_TEXT)[i] = colour;
    }
}

// ---------------------------------------------------------------- sound

#define NOISE_CHANNEL 3u
#define WAVE_BYTES 16u

// 2048 - 96000 / frequency, for each PICO-8 pitch.
static const uint16_t __far tonePeriods[64] = {
     580,  663,  741,  814,  883,  948, 1010, 1068, 1123, 1175, 1224, 1270,
    1314, 1355, 1394, 1431, 1466, 1498, 1529, 1558, 1586, 1612, 1636, 1659,
    1681, 1702, 1721, 1739, 1757, 1773, 1789, 1803, 1817, 1830, 1842, 1854,
    1865, 1875, 1885, 1894, 1902, 1911, 1918, 1926, 1932, 1939, 1945, 1951,
    1956, 1961, 1966, 1971, 1975, 1979, 1983, 1987, 1990, 1993, 1997, 2000,
    2002, 2005, 2007, 2009
};

// One period of each PICO-8 instrument: 32 steps, two to a byte, the low half first.
static const uint8_t __far waves[8][WAVE_BYTES] = {
    // triangle
    {0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE, 0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01},
    // tilted saw
    {0x00, 0x11, 0x32, 0x43, 0x44, 0x65, 0x76, 0x87, 0x98, 0xA9, 0xBA, 0xCB, 0xED, 0xFE, 0x8C, 0x14},
    // saw
    {0x22, 0x32, 0x43, 0x44, 0x55, 0x65, 0x76, 0x77, 0x88, 0x98, 0xA9, 0xAA, 0xBB, 0xCB, 0xDC, 0xDD},
    // square
    {0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33},
    // pulse
    {0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33},
    // organ
    {0x42, 0x97, 0xEC, 0xEF, 0xAC, 0x68, 0x65, 0xA8, 0xAB, 0x68, 0x65, 0x87, 0x67, 0x45, 0x23, 0x01},
    // noise, which has its own channel
    {0},
    // phaser
    {0x21, 0x54, 0x87, 0xBA, 0xED, 0xFF, 0xDE, 0xAC, 0xA9, 0xBB, 0xAB, 0x79, 0x56, 0x34, 0x22, 0x11}
};

static void soundInit(void)
{
    ws_sound_reset();
    ws_sound_set_wavetable_address(&wse_wavetable1);
    outportb(WS_SOUND_NOISE_CTRL_PORT,
             WS_SOUND_NOISE_CTRL_ENABLE | WS_SOUND_NOISE_CTRL_RESET | WS_SOUND_NOISE_CTRL_LENGTH_32767);
    outportb(WS_SOUND_CH_CTRL_PORT, WS_SOUND_CH_CTRL_CH1_ENABLE | WS_SOUND_CH_CTRL_CH2_ENABLE |
             WS_SOUND_CH_CTRL_CH3_ENABLE | WS_SOUND_CH_CTRL_CH4_ENABLE | WS_SOUND_CH_CTRL_CH4_NOISE);
    outportb(WS_SOUND_OUT_CTRL_PORT, WS_SOUND_OUT_CTRL_HEADPHONE_ENABLE | WS_SOUND_OUT_CTRL_SPEAKER_ENABLE |
             WS_SOUND_OUT_CTRL_SPEAKER_VOLUME_200);
}

static void setChannel(uint8_t channel, uint16_t period, uint8_t volume)
{
    static const uint8_t levels[8] = {0, 2, 4, 5, 7, 8, 10, 11};
    outportw(WS_SOUND_FREQ_CH1_PORT + channel * 2u, period);
    outportb(WS_SOUND_VOL_CH1_PORT + channel, levels[volume] * 0x11u); // left and right
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    static uint8_t shown[SOUND_VOICE_COUNT] = {PICO8_WAVE_NOISE, PICO8_WAVE_NOISE, PICO8_WAVE_NOISE};
    if (voice->volume != 0u && voice->wave != shown[channel]) {
        shown[channel] = voice->wave;
        memcpy(&wse_wavetable1.wave[channel], waves[voice->wave], WAVE_BYTES);
    }
    setChannel(channel, tonePeriods[voice->pitch] + voice->bend * 6u, voice->volume);
}

void console_setNoise(const Voice *voice)
{
    setChannel(NOISE_CHANNEL, 1536u + voice->pitch * 8u, voice->volume);
}
