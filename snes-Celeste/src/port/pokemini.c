// Pokemon mini: an S1C88 at 4 MHz, 4K of RAM, and a screen of 96 x 64
// pixels, on or off.
//
// Its graphics chip draws a map of tiles and up to 24 sprites of 16 x 16
// pixels into the RAM, and copies that to the screen. The map is the whole
// room, of which the screen shows 12 x 8 tiles, following Madeline.
//
// The map's tiles must all be in one place, and the text is made into tiles
// in the RAM, so the room's tiles are copied there too. A sprite's picture is
// in its top left quarter.
//
// The C code is compiled for the f8 by SDCC and translated (python/f8ToS1c88.py);
// pokemini_start.s has the start-up and the interrupt.

#include "common.h"
#include "narrow_text.h"
#include "pico8_sound.h"
#if OLD_SITE
#include "../assets/oldsite/pokemini/graphics.h"
#else
#include "../assets/pokemini/graphics.h"
#endif

extern const uint8_t pokeminiTiles[];
extern const uint8_t pokeminiTileNumber[];
extern const uint8_t pokeminiSpriteIndex[];
extern const uint8_t pokeminiLetters[]; // four columns for each character the game prints
extern const uint8_t pokeminiSprites[]; // 64 bytes for each picture, then the same with the hair dimmed

extern bool GLOBAL_MonumentTextDisplayed;

// ---------------------------------------------------------------- hardware

#define REGISTER(address) (*(volatile uint8_t *)(address))

#define SYSTEM_CONTROL REGISTER(0x2001)
#define TIMER1_SCALE REGISTER(0x2018)
#define TIMER_OSCILLATORS REGISTER(0x2019)
#define TIMER3_SCALE REGISTER(0x201C)
#define TIMER3_SOURCE REGISTER(0x201D)
#define IRQ_PRIORITY_1 REGISTER(0x2020)
#define IRQ_PRIORITY_2 REGISTER(0x2021)
#define IRQ_ENABLE_1 REGISTER(0x2023)
#define IRQ_ENABLE_3 REGISTER(0x2025)
#define TIMER1_CONTROL REGISTER(0x2030)
#define TIMER1_PRESET_LOW REGISTER(0x2032)
#define TIMER1_PRESET_HIGH REGISTER(0x2033)
#define TIMER3_CONTROL REGISTER(0x2048)
#define TIMER3_PRESET_LOW REGISTER(0x204A)
#define TIMER3_PRESET_HIGH REGISTER(0x204B)
#define TIMER3_PIVOT_LOW REGISTER(0x204C)
#define TIMER3_PIVOT_HIGH REGISTER(0x204D)
#define KEYS REGISTER(0x2052) // low while held
#define VOLUME REGISTER(0x2071)
#define PRC_MODE REGISTER(0x2080)
#define PRC_RATE REGISTER(0x2081)
#define PRC_MAP_TILES_LOW REGISTER(0x2082)
#define PRC_MAP_TILES_MIDDLE REGISTER(0x2083)
#define PRC_MAP_TILES_HIGH REGISTER(0x2084)
#define PRC_SCROLL_Y REGISTER(0x2085)
#define PRC_SCROLL_X REGISTER(0x2086)
#define PRC_SPRITES_LOW REGISTER(0x2087)
#define PRC_SPRITES_MIDDLE REGISTER(0x2088)
#define PRC_SPRITES_HIGH REGISTER(0x2089)

#define KEY_A 0x01u
#define KEY_B 0x02u
#define KEY_C 0x04u
#define KEY_UP 0x08u
#define KEY_DOWN 0x10u
#define KEY_LEFT 0x20u
#define KEY_RIGHT 0x40u

#define PRC_INVERT 0x01u
#define PRC_MAP 0x02u
#define PRC_SPRITES 0x04u
#define PRC_COPY 0x08u
#define PRC_MAP_24_BY_16 0x30u

#define SPRITE_ON 0x08u
#define SPRITE_INVERT 0x04u

#define SCREEN ((uint8_t *)0x1000)          // 96 x 64, a byte is a column of eight
#define SPRITE_TABLE ((uint8_t *)0x1300)    // x + 16, y + 16, picture and flags for each
#define MAP ((uint8_t *)0x1360)             // 24 x 16 tiles
#define TILES ((uint8_t *)0x14E0)           // the room's tiles, then the text's
#define MAP_WIDTH 24u
#define TEXT_TILE POKEMINI_TILE_COUNT

#define SCREEN_WIDTH 96u
#define SCREEN_HEIGHT 64u
#define ROOM_SIZE 128u
#define CAMERA_MAX_X (ROOM_SIZE - SCREEN_WIDTH)
#define CAMERA_MAX_Y (ROOM_SIZE - SCREEN_HEIGHT)
#define CAMERA_TITLE_X 16u
#define CAMERA_TITLE_Y 40u

#define MAX_SPRITES 24u
#define NO_PICTURE 0xFFu

// ---------------------------------------------------------------- memory

static uint8_t s_spriteCount;
static uint8_t s_spritesShown;
static uint8_t s_cameraX;
static uint8_t s_cameraY;
static int8_t s_shakeX;
static bool s_dimHair;
static TitleFlash s_flash;
static TitleFlash s_flashShown;

// ---------------------------------------------------------------- the game's drawing

void console_beginSprites(void)
{
    s_spriteCount = 0;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    // Positions from 0xF0 are just left of or above the room. On the screen
    // + 7, so that a sprite partly off its left or top edge is kept.
    uint8_t screenX = (uint8_t)(x - s_cameraX + 7u);
    uint8_t screenY = (uint8_t)(y - s_cameraY + 7u);
    uint8_t picture;
    uint8_t *out;
    if (s_spriteCount == MAX_SPRITES || screenX >= SCREEN_WIDTH + 7u || screenY >= SCREEN_HEIGHT + 7u) {
        return;
    }
    picture = pokeminiSpriteIndex[sprite];
    if (picture == NO_PICTURE) {
        return;
    }
    if (s_dimHair && (IS_PLAYER_SPRITE(sprite) || sprite == SPRITE_HAIR_BIG || sprite == SPRITE_HAIR_SMALL)) {
        picture += POKEMINI_PICTURES;
    }
    // Flipped, the picture's quarter is drawn on the other side.
    if (flip & SPRITE_FLIP_X) {
        screenX -= 8u;
    }
    if (flip & SPRITE_FLIP_Y) {
        screenY -= 8u;
    }
    out = &SPRITE_TABLE[s_spriteCount << 2];
    out[0] = (uint8_t)(screenX + 16u - 7u);
    out[1] = (uint8_t)(screenY + 16u - 7u);
    out[2] = picture;
    out[3] = SPRITE_ON | (flip & (SPRITE_FLIP_X | SPRITE_FLIP_Y))
           | ((s_flash == FLASH_WHITE || s_flash == FLASH_PURPLE) ? SPRITE_INVERT : 0u);
    s_spriteCount++;
}

static void showFlash(void)
{
    uint16_t i;
    if (s_flash == s_flashShown) {
        return;
    }
    s_flashShown = s_flash;
    if (s_flash == FLASH_BLACK) {
        PRC_MODE = PRC_MAP_24_BY_16 | PRC_COPY; // the screen as it is left
        for (i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT / 8u; i++) {
            SCREEN[i] = 0;
        }
    } else if (s_flash == FLASH_WHITE || s_flash == FLASH_PURPLE) {
        PRC_MODE = PRC_MAP_24_BY_16 | PRC_COPY | PRC_SPRITES | PRC_MAP | PRC_INVERT;
    } else {
        PRC_MODE = PRC_MAP_24_BY_16 | PRC_COPY | PRC_SPRITES | PRC_MAP;
    }
}

void console_endSprites(void)
{
    uint8_t i;
    int16_t scrollX = (int16_t)s_cameraX + s_shakeX;
    for (i = s_spriteCount; i < s_spritesShown; i++) {
        SPRITE_TABLE[(i << 2) + 3u] = 0;
    }
    s_spritesShown = s_spriteCount;
    if (scrollX < 0) scrollX = 0;
    if (scrollX > (int16_t)CAMERA_MAX_X) scrollX = CAMERA_MAX_X;
    PRC_SCROLL_X = (uint8_t)scrollX;
    PRC_SCROLL_Y = s_cameraY;
    showFlash();
}

static uint8_t *mapCell(uint8_t cell)
{
    return &MAP[(uint8_t)(cell >> 4) * MAP_WIDTH + (cell & 15u)];
}

void console_showRoom(bool title)
{
    uint8_t cell = 0;
    if (title) {
        s_cameraX = CAMERA_TITLE_X;
        s_cameraY = CAMERA_TITLE_Y;
    }
    text_forgetAll();
    do {
        *mapCell(cell) = pokeminiTileNumber[roomCells[cell]];
        cell++;
    } while (cell != 0u);
}

void console_updateCell(uint8_t cell)
{
    *mapCell(cell) = pokeminiTileNumber[roomCells[cell]];
}

// Where a character is in pokeminiLetters: space, + and -, 0 to 9 and :, then a to z.
static uint8_t letterNumber(uint8_t character)
{
    if (character >= 'a') return (uint8_t)(character - 'a' + 14u);
    if (character >= '0') return (uint8_t)(character - '0' + 3u);
    if (character == '+') return 1;
    if (character == '-') return 2;
#if OLD_SITE
    if (character == '/') return 40; // the last
#endif
    return 0;
}

void console_drawTextTile(uint8_t slot, uint8_t cell, uint8_t leftCharacter, uint8_t rightCharacter)
{
    uint8_t *out = &TILES[(uint16_t)(TEXT_TILE + slot) << 3];
    const uint8_t *left = &pokeminiLetters[letterNumber(leftCharacter) << 2];
    const uint8_t *right = &pokeminiLetters[letterNumber(rightCharacter) << 2];
    uint8_t i;
    for (i = 0; i < 4u; i++) {
        out[i] = left[i];
        out[i + 4u] = right[i];
    }
    *mapCell(cell) = (uint8_t)(TEXT_TILE + slot);
}

void console_setHairColour(uint8_t pico8Colour)
{
    s_dimHair = (pico8Colour == 12u); // blue: no dash left
}

void console_setTitleFlash(TitleFlash flash)
{
    s_flash = flash;
}

// The rooms are read where they are, in the cartridge.
void console_copyRoomData(void *destination, const void FAR_DATA *source, uint16_t size)
{
    const uint8_t *in = source;
    uint8_t *out = destination;
    while (size != 0u) {
        *out++ = *in++;
        size--;
    }
}

// ---------------------------------------------------------------- sound

// Timer 3 makes the one square wave, at 2 MHz / (count + 1): these counts,
// + 1, are for the lowest octave, C2 to B2, and halve with each octave above it.
static const uint16_t octaveCounts[12] = {
    30579, 28863, 27243, 25713, 24271, 22909, 21623, 20409, 19263, 18183, 17163, 16199
};

static Voice s_voices[4]; // the three tones, and the noise
static bool s_voicesChanged; // played once a frame, after all the changes
static uint16_t s_random = 0xACE1u;

static uint16_t countFor(const Voice *voice)
{
    uint16_t count = octaveCounts[voice->pitch % 12u] >> (voice->pitch / 12u);
    if (voice->bend) {
        count -= count >> 6;
    }
    return count;
}

static void play(uint16_t count, uint8_t volume)
{
    TIMER3_PRESET_LOW = (uint8_t)count;
    TIMER3_PRESET_HIGH = (uint8_t)(count >> 8);
    count >>= 1;
    TIMER3_PIVOT_LOW = (uint8_t)count;
    TIMER3_PIVOT_HIGH = (uint8_t)(count >> 8);
    VOLUME = (uint8_t)((volume + 2u) / 3u);
}

// One voice at a time: the second (which the sound effects use), or else the
// first, or else the third, or else the noise, whose pitch jumps about.
static void playVoices(void)
{
    const Voice *voice;
    if (s_voices[1].volume != 0u) {
        voice = &s_voices[1];
    } else if (s_voices[0].volume != 0u) {
        voice = &s_voices[0];
    } else if (s_voices[2].volume != 0u) {
        voice = &s_voices[2];
    } else if (s_voices[3].volume != 0u) {
        uint16_t count = countFor(&s_voices[3]) >> 2;
        s_random = (uint16_t)(s_random >> 1) ^ ((s_random & 1u) ? 0xB400u : 0u);
        play(count + (s_random & count), s_voices[3].volume);
        return;
    } else {
        VOLUME = 0;
        return;
    }
    play(countFor(voice) - 1u, voice->volume);
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    s_voices[channel] = *voice;
    s_voicesChanged = true;
}

void console_setNoise(const Voice *voice)
{
    s_voices[3] = *voice;
    s_voicesChanged = true;
}

// ---------------------------------------------------------------- frames

// Timer 1's interrupt, 60 times a second (see pokemini_start.s).
void pokemini_frame(void)
{
    GLOBAL_FrameCount++;
    // The sounds move on 30 times a second (TICKS_PER_FRAME in
    // console_settings.h), which leaves the game more of the processor.
    if ((GLOBAL_FrameCount & 1u) == 0u) {
        sound_update();
    }
    if (s_voicesChanged || s_voices[3].volume != 0u) {
        s_voicesChanged = false;
        playVoices();
    }
}

void console_waitFrame(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

// ---------------------------------------------------------------- start-up

void console_init(void)
{
    uint16_t i;
    uint16_t sprites = (uint16_t)pokeminiSprites;

    for (i = 0; i < POKEMINI_TILE_COUNT * 8u; i++) {
        TILES[i] = pokeminiTiles[i];
    }
    PRC_MAP_TILES_LOW = (uint8_t)(uint16_t)TILES;
    PRC_MAP_TILES_MIDDLE = (uint8_t)((uint16_t)TILES >> 8);
    PRC_MAP_TILES_HIGH = 0;
    PRC_SPRITES_LOW = (uint8_t)sprites;
    PRC_SPRITES_MIDDLE = (uint8_t)(sprites >> 8);
    PRC_SPRITES_HIGH = 0;
    PRC_RATE = 0x08; // a picture every other refresh of the screen, 36 a second
    s_flashShown = FLASH_BLACK;
    showFlash();

    // Timer 3, the sound, counts at 2 MHz.
    TIMER_OSCILLATORS = 0x20;
    TIMER3_SCALE = 0x08;
    TIMER3_SOURCE = 0;
    TIMER3_CONTROL = 0x86; // 16 bits, running
    VOLUME = 0;

    // Timer 1, the frames, at 2 MHz / 33333.
    TIMER1_SCALE = 0x08;
    TIMER1_PRESET_LOW = 0x34;
    TIMER1_PRESET_HIGH = 0x82;
    TIMER1_CONTROL = 0x86;
    IRQ_PRIORITY_1 = 0x0C;
    IRQ_ENABLE_1 = 0x08;
    IRQ_PRIORITY_2 = 0x0C; // and the power key's (see pokemini_start.s)
    IRQ_ENABLE_3 = 0x80;
    SYSTEM_CONTROL |= 0x20; // the BIOS passes interrupts on to the cartridge
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t keys = (uint8_t)~KEYS;
    uint8_t input = 0;
    if (keys & KEY_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (keys & KEY_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (keys & KEY_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (keys & KEY_UP) input |= PORT_INPUT_UP_MASK;
    if (keys & KEY_A) input |= PORT_INPUT_B_MASK; // A jumps
    if (keys & KEY_B) input |= PORT_INPUT_Y_MASK; // B dashes
    if (keys & KEY_C) input |= PORT_INPUT_START_MASK;
    return input;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    int16_t x = player->objData.pos.x - (int16_t)(SCREEN_WIDTH / 2u - 4u);
    int16_t y = player->objData.pos.y - (int16_t)(SCREEN_HEIGHT / 2u - 4u);
    if (x < 0) x = 0;
    if (x > (int16_t)CAMERA_MAX_X) x = CAMERA_MAX_X;
    if (y < 0) y = 0;
    if (y > (int16_t)CAMERA_MAX_Y || GLOBAL_MonumentTextDisplayed) y = CAMERA_MAX_Y; // the text is at the bottom
    s_cameraX = (uint8_t)x;
    s_cameraY = (uint8_t)y;
    s_shakeX = SHAKE_OFFSET();
}
