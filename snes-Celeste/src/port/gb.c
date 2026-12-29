// Game Boy and Game Boy Color. One ROM runs on both: at start-up it checks
// which console it is on, and uses colour and double speed when it can.
//
// The room is 128 x 128, so it fits the 160 x 144 screen without scrolling.
//
// This file must be linked first: while a data bank is switched in, only
// code below 0x4000 can run.

#include <gb/gb.h>
#include <gb/cgb.h>

#include "common.h"
#include "narrow_text.h"
#include "pico8_sound.h"

#define ROOM_BANK 2u // rooms and sound
#define TILE_BANK 3u

#define SCREEN_LEFT 16u // where the room starts on the screen
#define SCREEN_TOP 8u

#define VRAM_SPRITE_TILES ((uint8_t *)0x8000u)
#define VRAM_FRAME_TILE (VRAM_SPRITE_TILES + FRAME_TILE * 16u)
#define VRAM_BACKGROUND_TILES ((uint8_t *)0x9000u)
#define VRAM_MAP ((uint8_t *)0x9800u)

#define FRAME_TILE ((uint8_t)SPRITE_COUNT) // after the sprites
#define TEXT_TILE_FIRST (SPRITE_COUNT + 1u)
#define FRAME_ATTRIBUTE 135u

#define HARDWARE_SPRITES 40u

// Shades, darkest first: colour 0 is black and colour 3 is white.
#define SHADES_NORMAL 0x1Bu
#define SHADES_WHITE 0x03u
#define SHADES_DARK 0xABu
#define SHADES_DARKER 0xBFu
#define SHADES_BLACK 0xFFu

extern const uint8_t gbBackgroundTiles[];
extern const uint8_t gbSpriteTiles[];
extern const uint8_t gbcBackgroundTiles[];
extern const uint8_t gbcSpriteTiles[];
extern const uint16_t gbcBackgroundPalettes[];
extern const uint16_t gbcSpritePalettes[];
extern const uint8_t gbFont[];
extern const uint8_t gbcTileAttributes[];
extern const uint8_t gbcSpriteAttributes[];
extern const uint8_t gbcTextAttribute;
extern const uint8_t gbcTextColour;

static bool s_colour; // running on a Game Boy Color
static uint8_t s_spriteCount;
static uint8_t *s_nextSprite; // where the next one goes in shadow_OAM
static uint8_t s_shakeX;
static TitleFlash s_flash;

// ---------------------------------------------------------------- banked data

static void copyFromBank(uint8_t bank, void *destination, const void *source, uint16_t size)
{
    uint8_t *to = destination;
    const uint8_t *from = source;
    uint8_t oldBank = CURRENT_BANK;
    SWITCH_ROM(bank);
    while (size != 0u) {
        *to++ = *from++;
        size--;
    }
    SWITCH_ROM(oldBank);
}

void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    copyFromBank(ROOM_BANK, destination, source, size);
}

// ---------------------------------------------------------------- start-up

static void frameInterrupt(void)
{
    uint8_t oldBank = CURRENT_BANK;
    GLOBAL_FrameCount++;
    SWITCH_ROM(ROOM_BANK);
    sound_update();
    SWITCH_ROM(oldBank);
}

static void loadPalettes(void)
{
    uint16_t palettes[32];
    copyFromBank(TILE_BANK, palettes, gbcBackgroundPalettes, sizeof(palettes));
    set_bkg_palette(0, 8, palettes);
}

static void soundInit(void);

void console_init(void)
{
    uint16_t palettes[32];
    uint16_t i;

    DISPLAY_OFF;
    s_colour = (_cpu == CGB_TYPE);

    if (s_colour) {
        cpu_fast();
        loadPalettes();
        copyFromBank(TILE_BANK, palettes, gbcSpritePalettes, sizeof(palettes));
        set_sprite_palette(0, 8, palettes);
    }
    BGP_REG = SHADES_NORMAL;
    OBP0_REG = SHADES_NORMAL;
    console_setHairColour(8u);

    copyFromBank(TILE_BANK, VRAM_SPRITE_TILES, s_colour ? gbcSpriteTiles : gbSpriteTiles, SPRITE_COUNT * 16u);
    copyFromBank(TILE_BANK, VRAM_BACKGROUND_TILES, s_colour ? gbcBackgroundTiles : gbBackgroundTiles, 128u * 16u);
    copyFromBank(TILE_BANK, VRAM_FRAME_TILE,
                 (s_colour ? gbcBackgroundTiles : gbBackgroundTiles) + 128u * 16u, 16u);

    // The room is the top left of the 32 x 32 map; the rest frames it.
    for (i = 0; i < 1024u; i++) {
        VRAM_MAP[i] = FRAME_TILE;
    }
    if (s_colour) {
        VBK_REG = 1;
        for (i = 0; i < 1024u; i++) {
            VRAM_MAP[i] = gbcTileAttributes[FRAME_ATTRIBUTE];
        }
        VBK_REG = 0;
    }
    move_bkg((uint8_t)-SCREEN_LEFT, (uint8_t)-SCREEN_TOP);

    for (i = 0; i < HARDWARE_SPRITES; i++) {
        hide_sprite((uint8_t)i);
    }
    soundInit();
    CRITICAL {
        add_VBL(frameInterrupt);
    }
    SPRITES_8x8;
    SHOW_BKG;
    SHOW_SPRITES;
    DISPLAY_ON;
}

void console_waitFrame(void)
{
    vsync();
    move_bkg((uint8_t)(s_shakeX - SCREEN_LEFT), (uint8_t)-SCREEN_TOP);
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t pad = joypad();
    uint8_t input = 0;
    if (pad & J_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (pad & J_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (pad & J_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (pad & J_UP) input |= PORT_INPUT_UP_MASK;
    if (pad & J_START) input |= PORT_INPUT_START_MASK;
    if (pad & J_SELECT) input |= PORT_INPUT_SELECT_MASK;
    if (pad & J_A) input |= PORT_INPUT_B_MASK; // jump
    if (pad & J_B) input |= PORT_INPUT_Y_MASK; // dash
    return input;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    (void)player;
    s_shakeX = SHAKE_OFFSET();
}

// ---------------------------------------------------------------- background

static void writeMap(uint8_t cell, uint8_t tile, uint8_t attribute)
{
    uint8_t *address = VRAM_MAP + ((uint16_t)(cell & 0xF0u) << 1) + (cell & 0x0Fu);
    if (s_colour) {
        VBK_REG = 1;
        set_vram_byte(address, attribute);
        VBK_REG = 0;
    }
    set_vram_byte(address, tile);
}

void console_updateCell(uint8_t cell)
{
    uint8_t tile = roomCells[cell];
    writeMap(cell, tile, gbcTileAttributes[tile]);
}

void console_showRoom(bool title)
{
    uint8_t cell = 0;
    (void)title;

    text_forgetAll();
    CRITICAL {
        DISPLAY_OFF; // waits for a line that the sound interrupt would hide from it
    }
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
        copyFromBank(TILE_BANK, glyph, &gbFont[(uint16_t)(character - ' ') << 3], 8u);
    }
}

void console_drawTextTile(uint8_t slot, uint8_t cell, uint8_t leftCharacter, uint8_t rightCharacter)
{
    uint8_t tile = (uint8_t)(TEXT_TILE_FIRST + slot);
    uint8_t left[8];
    uint8_t right[8];
    uint8_t pixels[16];
    uint8_t planes = s_colour ? gbcTextColour : 3u;
    uint8_t *out = pixels;
    uint8_t i;

    readGlyph(left, leftCharacter);
    readGlyph(right, rightCharacter);
    for (i = 0; i < 8u; i++) {
        uint8_t row = (uint8_t)(left[i] << 4) | right[i];
        *out++ = (planes & 1u) ? row : 0u;
        *out++ = (planes & 2u) ? row : 0u;
    }
    set_bkg_data(tile, 1, pixels);
    writeMap(cell, tile, gbcTextAttribute);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    DISABLE_OAM_DMA; // never show a half-built sprite list
    s_spriteCount = 0;
    s_nextSprite = (uint8_t *)shadow_OAM;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    uint8_t *item = s_nextSprite;
    if (s_spriteCount == HARDWARE_SPRITES) {
        return;
    }
    *item++ = (uint8_t)(y + SCREEN_TOP + DEVICE_SPRITE_PX_OFFSET_Y);
    *item++ = (uint8_t)(x + SCREEN_LEFT + DEVICE_SPRITE_PX_OFFSET_X - s_shakeX);
    *item++ = sprite;
    *item++ = gbcSpriteAttributes[sprite] | (uint8_t)(flip << 5);
    s_nextSprite = item;
    s_spriteCount++;
}

void console_endSprites(void)
{
    static uint8_t lastCount = 0;
    uint8_t i;
    for (i = s_spriteCount; i < lastCount; i++) {
        shadow_OAM[i].y = 0;
    }
    lastCount = s_spriteCount;
    ENABLE_OAM_DMA;
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    uint16_t colour;
    uint8_t shade;
    switch (pico8Colour) {
        case 12: // blue
            colour = RGB8(41, 173, 255);
            shade = 2;
            break;
        case 7: // white
            colour = RGB8(255, 241, 232);
            shade = 0;
            break;
        case 11: // green
            colour = RGB8(0, 228, 54);
            shade = 2;
            break;
        default: // red
            colour = RGB8(255, 0, 77);
            shade = 1;
            break;
    }
    if (s_colour) {
        set_sprite_palette_entry(0, 1, colour);
    } else {
        OBP1_REG = 0x20u | (uint8_t)(shade << 2); // skin white, clothes dark
    }
}

void console_setTitleFlash(TitleFlash flash)
{
    static const uint8_t shades[] = {SHADES_NORMAL, SHADES_WHITE, SHADES_DARK, SHADES_DARKER, SHADES_BLACK};
    static const uint16_t colours[] = {0, RGB8(255, 241, 232), RGB8(126, 37, 83), RGB8(29, 43, 83), 0};
    uint8_t palette;
    uint8_t entry;

    if (flash == s_flash) {
        return;
    }
    s_flash = flash;
    if (!s_colour) {
        BGP_REG = shades[flash];
    } else if (flash == FLASH_OFF) {
        loadPalettes();
    } else {
        for (palette = 0; palette < 8u; palette++) {
            for (entry = 1; entry < 4u; entry++) {
                set_bkg_palette_entry(palette, entry, colours[flash]);
            }
        }
    }
}

// ---------------------------------------------------------------- sound

// 2048 - 131072 / frequency, for each PICO-8 pitch.
static const uint16_t squarePeriods[64] = {
      44,  156,  263,  363,  457,  547,  631,  711,  786,  856,  923,  986,
    1046, 1102, 1155, 1205, 1253, 1297, 1339, 1379, 1417, 1452, 1486, 1517,
    1547, 1575, 1602, 1627, 1650, 1673, 1694, 1714, 1732, 1750, 1767, 1783,
    1798, 1812, 1825, 1837, 1849, 1860, 1871, 1881, 1890, 1899, 1907, 1915,
    1923, 1930, 1936, 1943, 1949, 1954, 1959, 1964, 1969, 1974, 1978, 1982,
    1985, 1989, 1992, 1995
};

static const uint8_t squareDuty[8] = {0x80, 0x40, 0x40, 0x80, 0x40, 0x80, 0x80, 0x40};

static const uint8_t waveShapes[2][16] = {
    // Triangle, for the soft instruments.
    {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, 0xFE, 0xDC, 0xBA, 0x98, 0x76, 0x54, 0x32, 0x10},
    // Saw, for the bright ones.
    {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF}
};

static void soundInit(void)
{
    NR52_REG = 0x80; // sound on
    NR50_REG = 0x77; // full volume
    NR51_REG = 0xFF; // every channel, both sides
    NR10_REG = 0x00;
}

static void setWaveChannel(uint16_t period, uint8_t wave, uint8_t volume)
{
    static uint8_t shape = 0xFFu;
    uint8_t wanted = (wave == 1u || wave == 2u || wave == 4u) ? 1u : 0u;
    uint8_t i;

    if (volume == 0u) {
        NR30_REG = 0x00;
        return;
    }
    // Off first: on the first Game Boy, starting the channel again while it
    // plays spoils the wave, which can also only be changed while it is off.
    NR30_REG = 0x00;
    if (wanted != shape) {
        shape = wanted;
        for (i = 0; i < 16u; i++) {
            ((volatile uint8_t *)0xFF30u)[i] = waveShapes[wanted][i];
        }
    }
    NR30_REG = 0x80;
    NR32_REG = (volume >= 5u) ? 0x20 : ((volume >= 3u) ? 0x40 : 0x60);
    NR33_REG = (uint8_t)period;
    NR34_REG = 0x80u | (uint8_t)(period >> 8);
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    uint8_t pitch = voice->pitch;
    uint16_t period;
    uint8_t envelope = (uint8_t)(voice->volume << 4) | 0x08u; // bit 3 keeps the channel on

    if (channel == 2u) {
        // This channel sounds an octave lower for the same period.
        pitch = (pitch < 52u) ? (uint8_t)(pitch + 12u) : 63u;
        period = squarePeriods[pitch] + voice->bend * 3u;
        setWaveChannel(period, voice->wave, voice->volume);
        return;
    }
    if (voice->volume == 0u) {
        envelope = 0x08u;
    }
    period = squarePeriods[pitch] + voice->bend * 3u;
    if (channel == 0u) {
        NR11_REG = squareDuty[voice->wave];
        NR12_REG = envelope;
        NR13_REG = (uint8_t)period;
        NR14_REG = 0x80u | (uint8_t)(period >> 8);
    } else {
        NR21_REG = squareDuty[voice->wave];
        NR22_REG = envelope;
        NR23_REG = (uint8_t)period;
        NR24_REG = 0x80u | (uint8_t)(period >> 8);
    }
}

void console_setNoise(const Voice *voice)
{
    uint8_t shift = (uint8_t)(63u - voice->pitch) >> 3;
    NR42_REG = (uint8_t)(voice->volume << 4) | 0x08u;
    NR43_REG = (uint8_t)(shift << 4) | 0x02u;
    NR44_REG = 0x80;
}
