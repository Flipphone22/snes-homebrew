// Watara Supervision.
//
// The screen is a bitmap of four greys, with the room in the middle of it.
// There are no sprites: each is drawn into the bitmap, and taken away again
// from a copy of the room without them.
//
// What is on the screen changes only in the interrupt at each frame, from
// the picture the game made last.
//
// The cartridge has banks of 16K at 0x8000, there one at a time; its last
// bank is always at 0xC000. The program is in bank 0 and the last bank. The
// sound, the graphics and the rooms have a bank each, and the code that
// reads the sound or the graphics is in the same bank.

#include "common.h"
#include "pico8_sound.h"

// In a bank of their own (see data_banks.h).
extern const uint8_t svTiles[];
extern const uint8_t svLetters[];
extern const uint8_t svTileNumber[];
extern const uint8_t svSprites[];
extern const uint8_t svSpriteIndex[];
// For each picture and shift: where its first drawn byte is in svSprites (two bytes),
// first drawn line * 16 + how many, first drawn byte * 16 + how many.
extern const uint8_t svSpriteShapes[];
extern const uint8_t svHairGreys[]; // a byte of Madeline with other hair, for each byte

// ---------------------------------------------------------------- hardware

#define REG8(address) (*(volatile uint8_t *)(address))

#define LCD_WIDTH REG8(0x2000)
#define LCD_HEIGHT REG8(0x2001)
#define LCD_X REG8(0x2002)
#define LCD_Y REG8(0x2003)
#define TONE_DIVIDER_LOW(n) REG8(0x2010 + 4u * (n))
#define TONE_DIVIDER_HIGH(n) REG8(0x2011 + 4u * (n))
#define TONE_CONTROL(n) REG8(0x2012 + 4u * (n))
#define JOYPAD REG8(0x2020) // low while held
#define SYSTEM_CONTROL REG8(0x2026)
#define NOISE_FREQUENCY REG8(0x2028) // the divider in the high bits, the volume in the low
#define NOISE_CONTROL REG8(0x202A)

#define VRAM ((uint8_t *)0x4000u)
#define VRAM_LINES 170u

#define FRAME_INTERRUPT_ON 0x01u
#define LCD_ON 0x08u
#define BANK_SHIFT 5u

#define PAD_START 0x80u
#define PAD_A 0x20u
#define PAD_B 0x10u
#define PAD_DIRECTIONS 0x0Fu // right, left, down and up, as the game's

#define TONE_CHANNELS 2u
#define TONE_ON 0x40u
#define NOISE_ON 0x10u
#define NOISE_BOTH_SIDES 0x0Cu
#define NOISE_UNTIMED 0x02u
#define NOISE_LONG 0x01u

#define CODE_BANK 0u
#define SOUND_BANK_NUMBER 1u
#define GRAPHICS_BANK 2u
#define ROOMS_BANK 3u

// In the last bank, there whichever bank is.
#define FIXED __attribute__((section(".fixed"), noinline))
// With the graphics it draws.
#define GRAPHICS_CODE __attribute__((section(".bank2.code"), noinline))

// ---------------------------------------------------------------- memory

#define ROOM_SIZE 128u
#define ROWS 16u
#define LINE_BYTES 32u    // a line of the room
#define SCREEN_PITCH 48u  // a line of the screen
#define ROOM_LEFT 4u      // in bytes, four pixels each
#define ROOM_TOP 16u
#define SCREEN (VRAM + ROOM_TOP * SCREEN_PITCH + ROOM_LEFT)
#define BORDER_EVEN 0xEEu // dark grey and black, one way round
#define BORDER_ODD 0xBBu  // and the other, on the next line
#define MAX_SPRITES 48u
#define NO_PICTURE 0xFFu
#define NO_INDEX 0xFFu
#define RED_HAIR 0xFFu

static uint8_t s_background[ROOM_SIZE][LINE_BYTES]; // the room without sprites

typedef struct {
    uint8_t sprite;
    uint8_t x;
    uint8_t y;
    uint8_t flip;
} Sprite;

typedef struct {
    Sprite sprites[MAX_SPRITES];
    uint8_t count;
} Picture;

typedef struct {
    uint8_t row;
    uint8_t column;
    uint8_t width;
    uint8_t lines;
} Drawn;

volatile uint8_t svBank = CODE_BANK; // which bank of the cartridge is there

static Picture s_pictures[2];
static uint8_t s_making;
static volatile uint8_t s_ready = NO_PICTURE;
static bool s_skipping; // the last picture is not shown yet

static Drawn s_drawn[MAX_SPRITES];
static uint8_t s_drawnCount;
static uint8_t s_hairGreys = RED_HAIR;
static volatile TitleFlash s_flash;
static TitleFlash s_shownFlash;

static inline __attribute__((always_inline)) void selectBank(uint8_t bank)
{
    svBank = bank;
    SYSTEM_CONTROL = FRAME_INTERRUPT_ON | LCD_ON | (uint8_t)(bank << BANK_SHIFT);
}

static inline __attribute__((always_inline)) uint8_t *screenAt(uint8_t row, uint8_t column)
{
    return SCREEN + ((uint16_t)row << 5) + ((uint16_t)row << 4) + column;
}

// ---------------------------------------------------------------- the frame interrupt

// Places are bytes. Those a little left of or above the room are from 0xF0
// up, so that a line or column that is in the room is below its size.

GRAPHICS_CODE static void eraseSprites(void)
{
    const Drawn *drawn = s_drawn;
    uint8_t i;
    for (i = 0; i < s_drawnCount; i++, drawn++) {
        uint8_t *out = screenAt(drawn->row, drawn->column);
        const uint8_t *in = &s_background[drawn->row][drawn->column];
        uint8_t width = drawn->width;
        uint8_t lines = drawn->lines;
        do {
            out[0] = in[0];
            if (width > 1u) {
                out[1] = in[1];
                if (width > 2u) {
                    out[2] = in[2];
                }
            }
            out += SCREEN_PITCH;
            in += LINE_BYTES;
        } while (--lines != 0u);
    }
    s_drawnCount = 0;
}

GRAPHICS_CODE static void drawSprite(const Sprite *sprite)
{
    uint8_t number = sprite->sprite;
    uint8_t picture;
    const uint8_t *shape;
    const uint8_t *in;
    const uint8_t *hair = 0;
    uint8_t row;
    uint8_t count;
    uint8_t column;
    uint8_t width;
    uint8_t *out;
    Drawn *drawn;

    if ((sprite->flip & SPRITE_FLIP_X) && svSpriteIndex[SPRITE_COUNT + number] != NO_INDEX) {
        number += SPRITE_COUNT;
    }
    picture = svSpriteIndex[number];
    if (picture == NO_INDEX) {
        return;
    }
    if (s_hairGreys != RED_HAIR &&
        (sprite->sprite <= 7u || sprite->sprite == SPRITE_HAIR_BIG || sprite->sprite == SPRITE_HAIR_SMALL)) {
        hair = &svHairGreys[(uint16_t)s_hairGreys << 8];
    }
    shape = &svSpriteShapes[((uint16_t)picture << 4) | (uint8_t)((sprite->x & 3u) << 2)];
    in = &svSprites[shape[0] | (uint16_t)shape[1] << 8];
    row = (uint8_t)(sprite->y + (shape[2] >> 4));
    count = shape[2] & 15u;
    column = (uint8_t)((sprite->x >> 2) + (shape[3] >> 4)) & 63u;
    width = shape[3] & 15u;

    if (row >= 0xF0u) { // starts above the room
        while (row >= ROOM_SIZE) {
            if (--count == 0u) {
                return;
            }
            row++;
            in += 6;
        }
    } else if (row >= ROOM_SIZE) {
        return;
    } else if ((uint8_t)(row + count) > ROOM_SIZE) {
        count = (uint8_t)(ROOM_SIZE - row);
    }
    if (column >= 0xF0u >> 2) { // starts left of the room
        uint8_t skip = (uint8_t)(64u - column);
        if (skip >= width) {
            return;
        }
        width -= skip;
        in += skip;
        column = 0;
    } else if (column >= LINE_BYTES) {
        return;
    } else if ((uint8_t)(column + width) > LINE_BYTES) {
        width = (uint8_t)(LINE_BYTES - column);
    }

    drawn = &s_drawn[s_drawnCount++];
    drawn->row = row;
    drawn->column = column;
    drawn->width = width;
    drawn->lines = count;
    out = screenAt(row, column);
    do {
        uint8_t i;
        for (i = 0; i < width; i++) {
            uint8_t pixels = hair ? hair[in[i]] : in[i];
            out[i] = (uint8_t)((out[i] & in[3u + i]) | pixels);
        }
        out += SCREEN_PITCH;
        in += 6;
    } while (--count != 0u);
}

GRAPHICS_CODE static void fillRoom(uint8_t pixels)
{
    uint8_t *out = SCREEN;
    uint8_t line;
    for (line = 0; line < ROOM_SIZE; line++) {
        uint8_t i;
        for (i = 0; i < LINE_BYTES; i++) {
            out[i] = pixels;
        }
        out += SCREEN_PITCH;
    }
}

GRAPHICS_CODE static void copyRoom(void)
{
    uint8_t *out = SCREEN;
    uint8_t line;
    for (line = 0; line < ROOM_SIZE; line++) {
        const uint8_t *in = s_background[line];
        uint8_t i;
        for (i = 0; i < LINE_BYTES; i++) {
            out[i] = in[i];
        }
        out += SCREEN_PITCH;
    }
}

// While the title flashes, the room is one grey and has no sprites.
GRAPHICS_CODE static void showPicture(const Picture *picture)
{
    static const uint8_t flashGreys[] = {0, 0x00, 0x55, 0xAA, 0xFF};
    uint8_t i;
    eraseSprites();
    if (s_flash != s_shownFlash) {
        s_shownFlash = s_flash;
        if (s_flash == FLASH_OFF) {
            copyRoom();
        } else {
            fillRoom(flashGreys[s_flash]);
        }
    }
    if (s_flash != FLASH_OFF) {
        return;
    }
    for (i = 0; i < picture->count; i++) {
        drawSprite(&picture->sprites[i]);
    }
}

// From the start-up file, which stops it coming again before it has finished.
__attribute__((interrupt_norecurse, section(".fixed"), noinline)) void sv_frameInterrupt(void)
{
    uint8_t bank = svBank;
    GLOBAL_FrameCount++;
    if (s_ready != NO_PICTURE) {
        selectBank(GRAPHICS_BANK);
        showPicture(&s_pictures[s_ready]);
        s_ready = NO_PICTURE;
    }
    selectBank(SOUND_BANK_NUMBER);
    [[clang::noinline]] sound_update(); // stays in its bank
    selectBank(bank);
}

void console_waitFrame(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

// ---------------------------------------------------------------- sound

// The frequency is 4 MHz / (32 * (divider + 1)).
static const uint16_t noteDividers[64] = {
    1910, 1803, 1702, 1606, 1516, 1431, 1350, 1275,
    1203, 1135, 1072, 1011, 955, 901, 850, 803,
    757, 715, 675, 637, 601, 567, 535, 505,
    477, 450, 425, 401, 378, 357, 337, 318,
    300, 283, 267, 252, 238, 224, 212, 200,
    189, 178, 168, 158, 149, 141, 133, 126,
    118, 112, 105, 99, 94, 88, 83, 79,
    74, 70, 66, 62, 59, 55, 52, 49,
};

// Half or a quarter of each wave high, for each PICO-8 instrument.
static const uint8_t toneDuty[8] = {0x20, 0x30, 0x30, 0x20, 0x30, 0x20, 0x20, 0x30};

// There are two channels of tones, so the music's third voice is not played.
void console_setTone(uint8_t channel, const Voice *voice)
{
    uint16_t divider = noteDividers[voice->pitch];
    if (channel >= TONE_CHANNELS) {
        return;
    }
    if (voice->volume == 0u) {
        TONE_CONTROL(channel) = 0;
        return;
    }
    if (voice->bend) {
        divider -= divider >> 7;
    }
    TONE_DIVIDER_LOW(channel) = (uint8_t)divider;
    TONE_DIVIDER_HIGH(channel) = (uint8_t)(divider >> 8);
    TONE_CONTROL(channel) = TONE_ON | toneDuty[voice->wave] | (uint8_t)(voice->volume << 1);
}

// The noise changes 4 MHz / (8 << divider) times a second.
void console_setNoise(const Voice *voice)
{
    uint8_t divider = (voice->pitch < 60u) ? (uint8_t)(10u - voice->pitch / 6u) : 0u;
    if (voice->volume == 0u) {
        NOISE_CONTROL = 0;
        return;
    }
    NOISE_FREQUENCY = (uint8_t)(divider << 4) | (uint8_t)(voice->volume << 1);
    NOISE_CONTROL = NOISE_ON | NOISE_BOTH_SIDES | NOISE_UNTIMED | NOISE_LONG;
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    if (pico8Colour == 7u) {
        s_hairGreys = 1; // white
    } else if (pico8Colour == 8u) {
        s_hairGreys = RED_HAIR;
    } else {
        s_hairGreys = 0; // blue or green
    }
}

void console_setTitleFlash(TitleFlash flash)
{
    s_flash = flash;
}

// ---------------------------------------------------------------- start-up

void console_init(void)
{
    uint8_t *out = VRAM;
    uint8_t line;
    for (line = 0; line < VRAM_LINES; line++) {
        uint8_t i;
        for (i = 0; i < SCREEN_PITCH; i++) {
            out[i] = (line & 1u) ? BORDER_ODD : BORDER_EVEN;
        }
        out += SCREEN_PITCH;
    }
    LCD_WIDTH = 160;
    LCD_HEIGHT = 160;
    LCD_X = 0;
    LCD_Y = 0;
    selectBank(CODE_BANK);
}

// ---------------------------------------------------------------- cartridge

FIXED void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    uint8_t *out = destination;
    const volatile uint8_t *in = source;
    selectBank(ROOMS_BANK);
    while (size != 0u) {
        *out++ = *in++;
        size--;
    }
    selectBank(CODE_BANK);
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t pad = (uint8_t)~JOYPAD;
    uint8_t input = pad & PAD_DIRECTIONS;
    if (pad & PAD_START) input |= PORT_INPUT_START_MASK;
    if (pad & PAD_A) input |= PORT_INPUT_B_MASK; // A jumps
    if (pad & PAD_B) input |= PORT_INPUT_Y_MASK; // and B dashes
    return input;
}

// The whole room fits on the screen, which does not shake.
void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    (void)player;
}

// ---------------------------------------------------------------- background

GRAPHICS_CODE static void drawCell(uint8_t cell)
{
    uint8_t row = (uint8_t)((cell >> 4) << 3);
    uint8_t column = (uint8_t)((cell & 15u) << 1);
    const uint8_t *in = &svTiles[(uint16_t)svTileNumber[roomCells[cell]] << 4];
    uint8_t *screen = screenAt(row, column);
    uint8_t *background = &s_background[row][column];
    uint8_t line;
    for (line = 0; line < 8u; line++) {
        screen[0] = background[0] = in[0];
        screen[1] = background[1] = in[1];
        in += 2;
        screen += SCREEN_PITCH;
        background += LINE_BYTES;
    }
}

GRAPHICS_CODE static void drawRoom(void)
{
    uint8_t cell = 0;
    do {
        drawCell(cell);
        cell++;
    } while (cell != 0u);
}

FIXED void console_updateCell(uint8_t cell)
{
    selectBank(GRAPHICS_BANK);
    drawCell(cell);
    selectBank(CODE_BANK);
}

FIXED void console_showRoom(bool title)
{
    (void)title;
    selectBank(GRAPHICS_BANK);
    drawRoom();
    selectBank(CODE_BANK);
}

// A letter is one byte wide; character 0 puts back that byte of the room.
GRAPHICS_CODE static void drawLetter(uint8_t column, uint8_t row, uint8_t character)
{
    const uint8_t *in;
    uint8_t step = 1;
    uint8_t line;
    uint8_t *screen;
    uint8_t *background;
    if (character != 0u) {
        in = &svLetters[(uint8_t)(character - ' ') << 3];
    } else {
        in = &svTiles[((uint16_t)svTileNumber[roomCells[(row << 4) | (column >> 1)]] << 4) + (column & 1u)];
        step = 2;
    }
    row <<= 3;
    screen = screenAt(row, column);
    background = &s_background[row][column];
    for (line = 0; line < 8u; line++) {
        *screen = *background = *in;
        in += step;
        screen += SCREEN_PITCH;
        background += LINE_BYTES;
    }
}

FIXED void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    if (column >= LINE_BYTES || row >= ROWS) {
        return;
    }
    selectBank(GRAPHICS_BANK);
    drawLetter(column, row, character);
    selectBank(CODE_BANK);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    s_skipping = (s_ready != NO_PICTURE);
    if (!s_skipping) {
        s_pictures[s_making].count = 0;
    }
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    Picture *picture = &s_pictures[s_making];
    Sprite *out;
    if (s_skipping || picture->count == MAX_SPRITES) {
        return;
    }
    out = &picture->sprites[picture->count++];
    out->sprite = sprite;
    out->x = x;
    out->y = y;
    out->flip = flip;
}

void console_endSprites(void)
{
    if (s_skipping) {
        return;
    }
    s_ready = s_making;
    s_making ^= 1u;
}
