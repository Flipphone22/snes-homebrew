// PC Engine / TurboGrafx-16.
//
// The room is shown at double size, 256 x 256, and scrolls up and down.

#define PCE_CONFIG_IMPLEMENTATION
#include <pce.h>
#include <string.h>

#include "common.h"
#include "pico8_sound.h"

// The code is always there, at 0x6000 and up. The data banks take turns at 0x4000.
PCE_ROM_FIXED_BANK_SIZE(5);
PCE_ROM_BANK_AT(5, 2); // room tiles (the code is in banks 0 to 4)
PCE_ROM_BANK_AT(6, 2); // sound
PCE_ROM_BANK_AT(7, 2); // background tiles
PCE_ROM_BANK_AT(8, 2); // the rest of them
PCE_ROM_BANK_AT(9, 2); // sprites and font

#define SCREEN_HEIGHT 224u
#define CAMERA_MAX 32u
#define CAMERA_TITLE 24u
#define MAP_COLUMNS 32u
#define HARDWARE_SPRITES 64u

// Video memory, in 16-bit words. The tile map is at 0.
#define VRAM_BACKGROUND 0x0400u
#define VRAM_FONT 0x2400u
#define VRAM_SPRITES 0x3000u
#define VRAM_SPRITE_LIST 0x7F00u
#define TILE_WORDS 16u
#define TILE(address, palette) ((address) / TILE_WORDS + ((palette) << 12))

#define KEY_DIRECTIONS (KEY_LEFT | KEY_DOWN | KEY_RIGHT | KEY_UP)

#define PALETTE_ROOM 0u
#define PALETTE_TEXT 1u
#define PALETTE_SPRITES 16u

// The chip counts sprite positions from this far outside the screen.
#define SPRITE_LEFT 32
#define SPRITE_TOP 64

extern const uint8_t pceBackgroundTiles[]; // four tiles for each PICO-8 tile
extern const uint8_t pceMoreBackgroundTiles[];
extern const uint8_t pceSpriteTiles[];
extern const uint8_t pceFontTiles[];
extern const uint8_t pceTileIndex[];
extern const uint8_t pceSpriteIndex[];
extern const uint8_t pceFontIndex[];
extern const uint16_t pcePalette[];
extern const uint16_t pceMoreBackgroundSize;
extern const uint16_t pceSpriteSize;
extern const uint16_t pceFontSize;
extern const uint8_t pceHairColour;

static vdc_sprite_t s_sprites[HARDWARE_SPRITES];
static uint8_t s_spriteCount;
static uint8_t s_cameraY;
static int8_t s_shakeX;
static uint8_t s_hair = 8u;
static TitleFlash s_flash;
static bool s_coloursChanged;
static bool s_summitSky;
static bool s_newRoom;

static void soundInit(void);

// ---------------------------------------------------------------- start-up and frame

__attribute__((interrupt_norecurse)) void irq_vdc(void)
{
    (void)*IO_VDC_STATUS; // tells the chip that we have seen it
    GLOBAL_FrameCount++;
    pce_bank2_size1_push();
    pce_rom_bank6_map();
    sound_update();
    pce_bank2_size1_pop();
}

static void waitVblank(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

static void setPalette(uint8_t palette)
{
    pce_vce_copy_palette(palette, pcePalette, 1);
}

// The hair, and the title's flash. Not while the picture is drawn, where it would show as dots.
static void setColours(void)
{
    uint8_t i;
    for (i = 1; i < 16u; i++) {
        uint16_t colour = pcePalette[(s_flash == FLASH_OFF) ? i : TITLE_FLASH_COLOUR(s_flash)];
        pce_vce_set_color(VCE_COLOR_INDEX(PALETTE_ROOM, i), colour);
        pce_vce_set_color(VCE_COLOR_INDEX(PALETTE_TEXT, i), colour);
    }
#if OLD_SITE
    pce_vce_set_color(VCE_COLOR_INDEX(PALETTE_ROOM, COLOUR_DREAM_BLACK), pcePalette[0]);
#endif
    pce_vce_set_color(VCE_COLOR_INDEX(PALETTE_SPRITES, pceHairColour), pcePalette[s_hair]);
    s_coloursChanged = false;
}

// Black, then purple once the orb is found.
static void setSky(bool summit)
{
    pce_vce_set_color(0, pcePalette[summit ? 2 : 0]);
    s_summitSky = summit;
}

void console_init(void)
{
    pce_vdc_set_resolution(256, SCREEN_HEIGHT, 0);
    pce_vdc_bg_set_size(VDC_BG_SIZE_32_32);
    pce_vdc_set_copy_word();

    setPalette(PALETTE_ROOM);
    setPalette(PALETTE_TEXT);
    setPalette(PALETTE_SPRITES);
    setColours();

    pce_rom_bank7_map();
    pce_vdc_copy_to_vram(VRAM_BACKGROUND, pceBackgroundTiles, 0x2000u);
    pce_rom_bank8_map();
    pce_vdc_copy_to_vram(VRAM_BACKGROUND + 0x1000u, pceMoreBackgroundTiles, pceMoreBackgroundSize);
    pce_rom_bank9_map();
    pce_vdc_copy_to_vram(VRAM_SPRITES, pceSpriteTiles, pceSpriteSize);
    pce_vdc_copy_to_vram(VRAM_FONT, pceFontTiles, pceFontSize);

    pce_vdc_sprite_set_table_start(VRAM_SPRITE_LIST);
    pce_vdc_poke(VDC_REG_DMA_CONTROL, VDC_DMA_REPEAT_SATB);
    console_beginSprites();
    console_endSprites();

    soundInit();
    pce_vdc_irq_vblank_enable();
    pce_irq_enable(IRQ_VDC);
    pce_cpu_irq_enable();
    pce_vdc_bg_enable();
    pce_vdc_sprite_enable();
}

void console_waitFrame(void)
{
    // The video chip has already taken the sprites sent at the last frame, and takes these
    // at the next one, so the room also moves a frame later.
    static int8_t sentShakeX;
    static uint8_t sentCameraY;

    if (s_newRoom) {
        s_newRoom = false;
        sentShakeX = s_shakeX;
        sentCameraY = s_cameraY;
    }
    waitVblank();
    pce_vdc_poke(VDC_REG_BG_SCROLL_X, (uint16_t)-sentShakeX);
    pce_vdc_poke(VDC_REG_BG_SCROLL_Y, sentCameraY);
    sentShakeX = s_shakeX;
    sentCameraY = s_cameraY;
    if (s_coloursChanged) {
        setColours();
    }
    pce_vdc_copy_to_vram(VRAM_SPRITE_LIST, s_sprites, sizeof(s_sprites));
    if (GLOBAL_PlayerData.doubleDashUnlocked != s_summitSky) {
        setSky(!s_summitSky);
    }
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t pad = (uint8_t)~pce_joypad_read(); // a pressed button reads as 0
    static uint8_t input;
    // A pad of six buttons sends the other four every second time, with all directions held.
    if ((pad & KEY_DIRECTIONS) == KEY_DIRECTIONS) {
        return input;
    }
    input = 0;
    if (pad & KEY_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (pad & KEY_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (pad & KEY_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (pad & KEY_UP) input |= PORT_INPUT_UP_MASK;
    if (pad & KEY_RUN) input |= PORT_INPUT_START_MASK;
    if (pad & KEY_SELECT) input |= PORT_INPUT_SELECT_MASK;
    if (pad & KEY_1) input |= PORT_INPUT_B_MASK; // button I jumps
    if (pad & KEY_2) input |= PORT_INPUT_Y_MASK; // button II dashes
    return input;
}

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
    s_shakeX = SHAKE_OFFSET() * 2;
}

// ---------------------------------------------------------------- background

void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    pce_rom_bank5_map();
    memcpy(destination, source, size);
}

static uint16_t roomTile(uint8_t cell, uint8_t part)
{
    return TILE(VRAM_BACKGROUND, PALETTE_ROOM) + ((uint16_t)pceTileIndex[roomCells[cell]] << 2) + part;
}

// Write two tiles side by side.
static void writeMap(uint8_t column, uint8_t row, uint16_t left, uint16_t right)
{
    pce_vdc_poke(VDC_REG_VRAM_WRITE_ADDR, (uint16_t)row * MAP_COLUMNS + column);
    *IO_VDC_INDEX = VDC_REG_VRAM_DATA;
    *IO_VDC_DATA = left;
    *IO_VDC_DATA = right;
}

void console_updateCell(uint8_t cell)
{
    uint8_t column = (uint8_t)(cell & 15u) << 1;
    uint8_t row = (uint8_t)(cell >> 4) << 1;
    uint16_t tile = roomTile(cell, 0);
    writeMap(column, row, tile, tile + 1u);
    writeMap(column, row + 1u, tile + 2u, tile + 3u);
}

void console_showRoom(bool title)
{
    uint8_t cell = 0;
    s_newRoom = true;
    if (title) {
        s_cameraY = CAMERA_TITLE;
    }
    waitVblank();
    pce_vdc_bg_disable();
    do {
        console_updateCell(cell);
        cell++;
    } while (cell != 0u);
    pce_vdc_bg_enable();
}

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint16_t upper;
    uint16_t lower;
    if (character == 0u) {
        uint8_t cell = (uint8_t)(row << 4) | (uint8_t)(column >> 1);
        upper = roomTile(cell, column & 1u);
        lower = upper + 2u;
    } else {
        const uint8_t *index = &pceFontIndex[(uint8_t)((character - ' ') << 1)];
        upper = TILE(VRAM_FONT, PALETTE_TEXT) + index[0];
        lower = TILE(VRAM_FONT, PALETTE_TEXT) + index[1];
    }
    pce_vdc_poke(VDC_REG_VRAM_WRITE_ADDR, (uint16_t)row * (MAP_COLUMNS * 2u) + column);
    pce_vdc_poke(VDC_REG_VRAM_DATA, upper);
    pce_vdc_poke(VDC_REG_VRAM_WRITE_ADDR, (uint16_t)row * (MAP_COLUMNS * 2u) + MAP_COLUMNS + column);
    pce_vdc_poke(VDC_REG_VRAM_DATA, lower);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    s_spriteCount = 0;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    vdc_sprite_t *item = &s_sprites[s_spriteCount];
    uint16_t attributes = VDC_SPRITE_FG;
    if (s_spriteCount == HARDWARE_SPRITES) {
        return;
    }
    if (flip & SPRITE_FLIP_X) attributes |= VDC_SPRITE_FLIP_X;
    if (flip & SPRITE_FLIP_Y) attributes |= VDC_SPRITE_FLIP_Y;
    item->x = (uint16_t)(((int16_t)(int8_t)x << 1) + SPRITE_LEFT + s_shakeX);
    item->y = (uint16_t)(((int16_t)(int8_t)y << 1) + SPRITE_TOP - s_cameraY);
    item->pattern = (VRAM_SPRITES >> 5) + ((uint16_t)pceSpriteIndex[sprite] << 1);
    item->attr = attributes;
    s_spriteCount++;
}

void console_endSprites(void)
{
    uint8_t i;
    for (i = s_spriteCount; i < HARDWARE_SPRITES; i++) {
        s_sprites[i].y = 0;
    }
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

#define WAVE_LENGTH 32u
#define NOISE_CHANNEL 5u

// 3579545 / 32 / frequency, for each PICO-8 pitch.
static const uint16_t tonePeriods[64] = {
    1710, 1614, 1524, 1438, 1357, 1281, 1209, 1141, 1077, 1017, 960, 906,
    855, 807, 762, 719, 679, 641, 605, 571, 539, 508, 480, 453,
    428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
    214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113,
    107, 101, 95, 90, 85, 80, 76, 71, 67, 64, 60, 57,
    53, 50, 48, 45
};

// One period of each PICO-8 instrument.
static const uint8_t waves[8][WAVE_LENGTH] = {
    // triangle
    {0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, 31, 29, 27, 25, 23, 21, 19, 17, 15, 13, 11, 9, 7, 5, 3, 1},
    // tilted saw
    {0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17, 19, 20, 21, 22, 23, 24, 26, 27, 28, 29, 30, 31, 24, 16, 8, 2},
    // saw
    {4, 5, 5, 6, 7, 8, 8, 9, 10, 11, 11, 12, 13, 14, 14, 15, 16, 17, 17, 18, 19, 20, 20, 21, 22, 23, 23, 24, 25, 26, 26, 27},
    // square
    {24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7},
    // pulse
    {24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7},
    // organ
    {4, 9, 14, 19, 24, 28, 31, 28, 24, 20, 16, 12, 10, 12, 16, 20, 23, 20, 16, 12, 10, 12, 14, 16, 14, 12, 10, 8, 6, 4, 2, 1},
    // noise, which has its own channel
    {0},
    // phaser
    {2, 5, 8, 11, 14, 17, 20, 23, 26, 28, 30, 31, 29, 27, 24, 21, 18, 20, 22, 23, 22, 20, 18, 15, 13, 10, 8, 6, 5, 4, 3, 2}
};

static const uint8_t channelVolume[8] = {0, 19, 22, 24, 26, 27, 28, 29};
static uint8_t s_wave[SOUND_VOICE_COUNT];

static void soundInit(void)
{
    uint8_t i;
    pce_psg_reset();
    *IO_PSG_VOLUME = 0xFFu;
    *IO_PSG_CH_LFO = 0; // PSG_CH_LFO_OFF would silence channel 1
    for (i = 0; i < 6u; i++) {
        *IO_PSG_CH_SELECT = i;
        *IO_PSG_CH_CONTROL = PSG_CH_OFF;
        *IO_PSG_CH_VOLUME = 0xFFu;
    }
    for (i = 0; i < SOUND_VOICE_COUNT; i++) {
        s_wave[i] = PICO8_WAVE_NOISE;
    }
}

static void loadWave(const uint8_t *wave)
{
    uint8_t i;
    *IO_PSG_CH_CONTROL = PSG_CH_DDA; // back to the first sample
    *IO_PSG_CH_CONTROL = PSG_CH_OFF;
    for (i = 0; i < WAVE_LENGTH; i++) {
        *IO_PSG_CH_SAMPLE = wave[i];
    }
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    uint16_t period = tonePeriods[voice->pitch];

    *IO_PSG_CH_SELECT = channel;
    if (voice->volume == 0u) {
        *IO_PSG_CH_CONTROL = PSG_CH_ON;
        return;
    }
    if (s_wave[channel] != voice->wave) {
        s_wave[channel] = voice->wave;
        loadWave(waves[voice->wave]);
    }
    if (voice->bend) {
        period -= period >> 6;
    }
    *IO_PSG_CH_FREQ_FINE = (uint8_t)period;
    *IO_PSG_CH_FREQ_COARSE = (uint8_t)(period >> 8);
    *IO_PSG_CH_CONTROL = PSG_CH_ON | channelVolume[voice->volume];
}

void console_setNoise(const Voice *voice)
{
    *IO_PSG_CH_SELECT = NOISE_CHANNEL;
    *IO_PSG_CH_NOISE = PSG_CH_NOISE_ON | (voice->pitch >> 1);
    *IO_PSG_CH_CONTROL = PSG_CH_ON | channelVolume[voice->volume];
}
