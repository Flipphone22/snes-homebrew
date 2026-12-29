// Atari 5200, and the 400, 800, XL and XE computers, which have the same chips.
//
// The room is a bitmap of four colours, 128 pixels wide (ANTIC mode E, narrow
// playfield). An interrupt before each row of tiles sets that row's three
// colours, chosen for the tiles in it. Madeline is two players, her hair and
// the rest; the circles of her hair are the four missiles side by side; the
// clouds are the other two players, behind the room. Other sprites are drawn
// in the bitmap, in the dark, middle or bright colour of their row, and taken
// away again from a copy of the room without them.
//
// What is on the screen changes only in the interrupt at the end of the room,
// from the picture the game made last.
//
// Both play from a cartridge of banks that are there one at a time. The 5200
// runs the program from one of them; the computers copy it to the RAM under
// the cartridge, and turn the cartridge on only to read from it.

#include "clouds.h"
#include "common.h"
#include "../assets/data_banks.h"
#include "pico8_sound.h"
#include "pokey.h"

void atari_rowInterrupt(void);      // see the start-up file
void atari_verticalInterrupt(void);
void atari_erase(uint8_t *out, uint8_t width, uint8_t lines); // see atari_draw.s

// In banks of their own (see data_banks.h), but for the colours.
extern const uint8_t atariTiles[];    // for each palette, each tile: eight lines of two bytes
extern const uint8_t atariSprites[];  // for each picture and shift: eight lines of three bytes, then three of mask
extern const uint8_t atariLetters[];  // one byte a line
extern const uint8_t atariPlayers[];  // for each picture of Madeline and way round: eight lines of hair, eight of the rest
extern const uint8_t atariTileNumber[];
extern const uint8_t atariTileErrors[]; // for each tile, how badly each palette suits it
extern const uint8_t atariTileCount;
extern const uint8_t atariSpriteIndex[]; // its picture, then the turned round ones; 0xFF for none
// For each picture and shift: where its first drawn byte is in atariSprites (two bytes),
// first drawn line * 16 + how many, first drawn byte * 16 + how many.
extern const uint8_t atariSpriteShapes[];

extern const uint8_t atariPalettes[]; // three colours each, darkest first
extern const uint8_t atariPico8Colours[];

// ---------------------------------------------------------------- hardware

#define REG8(address) (*(volatile uint8_t *)(address))

#if defined(__ATARI5200__)
#define GTIA 0xC000u
#define POKEY 0xE800u
// The console's ROM starts to measure the stick at each vertical blank, and keeps the
// last result here. The chip's registers are only right once it has finished.
#define STICK_X REG8(0x11)
#define STICK_Y REG8(0x12)
#define BANK_SELECT(bank) REG8(0xBFD0u + ((uint16_t)(bank) << 2))

// The console's ROM copies these to the graphics chips at each vertical blank.
#define DISPLAY_LIST (*(uint8_t *volatile *)0x05)
#define DMA_CONTROL REG8(0x07)
#define COLOUR_PLAYER(n) REG8(0x08 + (n))
#define COLOUR_PF3 REG8(0x0F)
#define COLOUR_BACKGROUND REG8(0x10)

// Then it comes here, with the registers on the stack.
#define VERTICAL_VECTOR (*(void (*volatile *)(void))0x0204)
#define DISPLAY_LIST_VECTOR (*(void (*volatile *)(void))0x0206)
#else
#define GTIA 0xD000u
#define POKEY 0xD200u
#define STICK REG8(0xD300)               // the first joystick in the low four bits, low while pushed
#define SECOND_BUTTON REG8(POKEY + 0x00) // a Joy 2B+ stick's second button pulls the first paddle low
#define PADDLES_COUNTING REG8(POKEY + 0x08) // a bit for each, while its count goes on
#define CARTRIDGE_CONTROL REG8(0xD500)   // the bank, or CARTRIDGE_OFF

// The interrupt at the vertical blank copies these to the graphics chips
// (see the start-up file), as the computer's ROM would.
#define DISPLAY_LIST (*(uint8_t *volatile *)0x0230)
#define DMA_CONTROL REG8(0x022F)
#define COLOUR_PLAYER(n) REG8(0x02C0 + (n))
#define COLOUR_PF3 REG8(0x02C7)
#define COLOUR_BACKGROUND REG8(0x02C8)

// The ROM comes here with the registers on the stack.
#define VERTICAL_VECTOR (*(void (*volatile *)(void))0x0222)
#define DISPLAY_LIST_VECTOR (*(void (*volatile *)(void))0x0200)
#endif

#define HPOS_PLAYER(n) REG8(GTIA + 0x00 + (n))
#define HPOS_MISSILE(n) REG8(GTIA + 0x04 + (n))
#define SIZE_PLAYER(n) REG8(GTIA + 0x08 + (n))
#define TRIGGER REG8(GTIA + 0x10)
#define PRIORITY REG8(GTIA + 0x1B)
#define GRAPHICS_CONTROL REG8(GTIA + 0x1D)
#define CONSOLE REG8(GTIA + 0x1F)
#define PLAYER_BASE REG8(0xD407)
#define INTERRUPTS REG8(0xD40E)
#define KEY_CODE REG8(POKEY + 0x09)
#define KEY_INTERRUPTS REG8(POKEY + 0x0E)
#define SERIAL_CONTROL REG8(POKEY + 0x0F) // when written; the keys' state when read

#define DMA_NARROW 0x01u
#define DMA_MISSILES 0x04u
#define DMA_PLAYERS 0x08u
#define DMA_ONE_LINE 0x10u // player graphics a line each
#define DMA_LIST 0x20u
#define PLAYERS_ON 0x03u
#define FIFTH_PLAYER 0x10u // the missiles have one colour, that of the playfield's fourth
#define PLAYERS_01_FRONT 0x02u // players 0 and 1 in front of the room, 2 and 3 behind
#define QUAD_WIDTH 3u
#define ROW_AND_VERTICAL 0xC0u
#define KEY_HELD 0x04u // low while held
#if defined(__ATARI5200__)
#define POTS_ON 0x04u
#define KEYPAD_SCAN 0x02u
#define LOWER_BUTTON 0x08u
#define KEY_START 0x18u // in bits 1 to 4 of the key code
#define KEY_BITS 0x1Eu
#else
#define STICK_UP 0x01u
#define STICK_DOWN 0x02u
#define STICK_LEFT 0x04u
#define STICK_RIGHT 0x08u
#define START_KEY 0x01u // low while held
#define KEY_SPACE 0x21u
#define KEY_BITS 0x3Fu
#define SECOND_BUTTON_DOWN 0x80u // the paddle's count is below this
#endif

#define MODE_BLANK_8 0x70u
#define MODE_E 0x0Eu
#define LOAD_ADDRESS 0x40u
#define ROW_INTERRUPT 0x80u
#define JUMP_AT_BLANK 0x41u

// The same code is in every bank of the 5200's cartridge (fixed); the
// computers have it in RAM. Either way it is there whichever bank is.
#define FIXED __attribute__((section(".fixed"), noinline))
#if defined(__ATARI5200__)
#define CODE_BANK 0
#define SOUND_BANK_NUMBER 1
#define TILE_BANK 2
#define SPRITE_BANK 2
#define ROOMS_BANK 3
#define FRAME_INTERRUPT __attribute__((interrupt_norecurse, section(".ram_code"), noinline))
#define INTERRUPT_CODE __attribute__((section(".ram_code"), noinline)) // there whichever bank is
#else
#define CODE_BANK 0x80u // the cartridge off, and the RAM under it there
#define TILE_BANK 3
#define SPRITE_BANK 4
#define ROOMS_BANK 5
#define SOUND_BANK_NUMBER 6
#define FRAME_INTERRUPT __attribute__((interrupt_norecurse, section(".fixed"), noinline))
#define INTERRUPT_CODE __attribute__((section(".bank4.code"), noinline)) // with the sprites it draws
#endif

// ---------------------------------------------------------------- memory

#define ROOM_SIZE 128u
#define ROWS 16u
#define ROW_TILES 16u
#define LINE_BYTES 32u
#define ROOM_LEFT 64u // in colour clocks, as the players' places
#define ROOM_TOP 40u  // the line of the screen, as the players' graphics
#define MAX_SPRITES 24u
#define NO_SPRITE 0xFFu
#define NO_PICTURE 0xFFu
#define NO_INDEX 0xFFu
#define WHITE 7u
#define SKIN 15u

static uint8_t s_displayList[3u + 1u + 3u + (ROOM_SIZE - 1u) + 3u] __attribute__((section(".lists")));
static uint8_t s_playerGraphics[5][256] __attribute__((section(".players"))); // the missiles, then players 0 to 3
// The room as it is shown, then as it is without sprites.
static uint8_t s_screens[2][ROOM_SIZE][LINE_BYTES] __attribute__((section(".screen")));

#define SCREEN s_screens[0]
#define BACKGROUND s_screens[1]
#define BEHIND sizeof(s_screens[0]) // from a byte of the screen to the same byte of the background

#define MISSILES s_playerGraphics[0]
#define PLAYER(n) s_playerGraphics[1u + (n)]

volatile uint8_t atariBank = CODE_BANK; // which bank of the cartridge is there
volatile uint8_t atariRow;  // the next row of tiles, for the interrupt
uint8_t atariRowColours[ROWS * 3u];
uint8_t atariCloudX[ROWS];

static uint8_t s_rowPalette[ROWS];
static uint8_t s_textColumns[ROWS][LINE_BYTES / 8u]; // a bit for each column with a letter
static bool s_summit;
static uint8_t s_hairColour = 8;
static TitleFlash s_flash;

// ---------------------------------------------------------------- pictures

typedef struct {
    uint8_t sprite;
    uint8_t x;
    uint8_t y;
    uint8_t flip;
} Sprite;

typedef struct {
    uint8_t x; // as the players' places
    uint8_t left;
    uint8_t right;
} Cloud;

typedef struct {
    Sprite sprites[MAX_SPRITES];
    uint8_t count;
    Sprite player;
    Sprite hair[HAIR_DRAWN];
    uint8_t hairCount;
    Cloud clouds[CLOUD_COUNT];
} Picture;

typedef struct {
    uint8_t *out;
    uint8_t width;
    uint8_t lines;
} Drawn;

static Picture s_pictures[2];
static uint8_t s_making;
static volatile uint8_t s_ready = NO_PICTURE;
static bool s_skipping; // the last picture is not shown yet
volatile bool atariBusy; // the frame interrupt has not finished, see the start-up file

static Drawn s_drawn[MAX_SPRITES];
static uint8_t s_drawnCount;
static uint8_t s_playerTop = ROOM_TOP;
static uint8_t s_hairFrom = ROOM_TOP;
static uint8_t s_hairTo = ROOM_TOP;
static Cloud s_shownClouds[CLOUD_COUNT];

ATARI_SPRITE_DATA static const uint8_t cloudRows[CLOUD_COUNT] = {1, 4, 7, 10, 13};
ATARI_SPRITE_DATA static const uint8_t cloudLines[CLOUD_COUNT] = {7, 11, 5, 14, 9};

ATARI_SPRITE_DATA static const uint8_t hairBig[5] = {0x70, 0xF8, 0xF8, 0xF8, 0x70};
ATARI_SPRITE_DATA static const uint8_t hairSmall[3] = {0x40, 0xE0, 0x40};

static inline __attribute__((always_inline)) void selectBank(uint8_t bank)
{
    atariBank = bank;
#if defined(__ATARI5200__)
    (void)BANK_SELECT(bank);
#else
    CARTRIDGE_CONTROL = bank;
#endif
}

// ---------------------------------------------------------------- the frame interrupt

// Places are bytes. Those a little left of or above the room are from 0xF0
// up, so that a line or column that is in the room is below its size.

INTERRUPT_CODE static void eraseSprites(void)
{
    const Drawn *drawn = s_drawn;
    uint8_t i;
    for (i = 0; i < s_drawnCount; i++, drawn++) {
        atari_erase(drawn->out, drawn->width, drawn->lines);
    }
    s_drawnCount = 0;
}

// A flake is one bright pixel, or two by two; quicker drawn as such.
INTERRUPT_CODE static void drawSnow(const Sprite *flake)
{
    ATARI_SPRITE_DATA static const uint8_t pixels[4] = {0xC0, 0x30, 0x0C, 0x03};
    uint8_t size = (flake->sprite == SPRITE_SNOW_BIG) ? 2u : 1u;
    uint8_t row = flake->y;
    uint8_t column = flake->x >> 2;
    uint8_t first = pixels[flake->x & 3u];
    uint8_t second = 0;
    uint8_t lines = size;
    uint8_t *out;
    Drawn *drawn;

    if (column >= LINE_BYTES || (uint8_t)(row + size) > ROOM_SIZE) {
        return;
    }
    if (size == 2u) {
        first |= (uint8_t)(first >> 2);
        if ((flake->x & 3u) == 3u) {
            second = 0xC0;
        }
    }
    out = &SCREEN[row][column];
    drawn = &s_drawn[s_drawnCount++];
    drawn->out = out;
    drawn->width = (second != 0u && column != LINE_BYTES - 1u) ? 2u : 1u;
    drawn->lines = lines;
    do {
        out[0] |= first;
        if (drawn->width == 2u) {
            out[1] |= second;
        }
        out += LINE_BYTES;
    } while (--lines != 0u);
}

INTERRUPT_CODE static void drawSprite(const Sprite *sprite)
{
    uint8_t number = sprite->sprite;
    uint8_t picture;
    const uint8_t *shape;
    uint8_t row;
    uint8_t count;
    uint8_t column;
    uint8_t width;
    const uint8_t *in;
    uint8_t *out;
    Drawn *drawn;

    if ((sprite->flip & SPRITE_FLIP_X) && atariSpriteIndex[SPRITE_COUNT + number] != NO_INDEX) {
        number += SPRITE_COUNT;
    }
    picture = atariSpriteIndex[number];
    if (picture == NO_INDEX) {
        return;
    }
    shape = &atariSpriteShapes[(uint16_t)((uint8_t)(picture << 2) | (sprite->x & 3u)) << 2];
    in = &atariSprites[shape[0] | (uint16_t)shape[1] << 8];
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

    out = &SCREEN[row][column];
    drawn = &s_drawn[s_drawnCount++];
    drawn->out = out;
    drawn->width = width;
    drawn->lines = count;
    do {
        out[0] = (uint8_t)((out[0] & in[3]) | in[0]);
        if (width > 1u) {
            out[1] = (uint8_t)((out[1] & in[4]) | in[1]);
            if (width > 2u) {
                out[2] = (uint8_t)((out[2] & in[5]) | in[2]);
            }
        }
        out += LINE_BYTES;
        in += 6;
    } while (--count != 0u);
}

INTERRUPT_CODE static void showPlayer(const Sprite *player)
{
    const uint8_t *graphics;
    uint8_t i;

    for (i = 0; i < 8u; i++) {
        PLAYER(0)[(uint8_t)(s_playerTop + i)] = 0;
        PLAYER(1)[(uint8_t)(s_playerTop + i)] = 0;
    }
    if (player->sprite == NO_SPRITE) {
        HPOS_PLAYER(0) = 0;
        HPOS_PLAYER(1) = 0;
        return;
    }
    graphics = &atariPlayers[(uint8_t)(((player->sprite - 1u) << 1) | (player->flip & SPRITE_FLIP_X)) << 4];
    for (i = 0; i < 8u; i++) {
        uint8_t line = (uint8_t)(player->y + i);
        if (line < ROOM_SIZE) {
            PLAYER(0)[ROOM_TOP + line] = graphics[i];
            PLAYER(1)[ROOM_TOP + line] = graphics[8u + i];
        }
    }
    s_playerTop = (uint8_t)(ROOM_TOP + player->y);
    HPOS_PLAYER(0) = (uint8_t)(ROOM_LEFT + player->x);
    HPOS_PLAYER(1) = (uint8_t)(ROOM_LEFT + player->x);
}

// The missiles side by side are a strip 8 pixels wide, from the first circle.
INTERRUPT_CODE static void showHair(const Picture *picture)
{
    uint8_t left = picture->hair[0].x;
    uint8_t line;
    uint8_t i;

    for (line = s_hairFrom; line != s_hairTo; line++) {
        MISSILES[line] = 0;
    }
    s_hairFrom = 0xFF;
    s_hairTo = 0;
    for (i = 0; i < picture->hairCount; i++) {
        const Sprite *circle = &picture->hair[i];
        bool big = (circle->sprite == SPRITE_HAIR_BIG);
        const uint8_t *shape = big ? hairBig : hairSmall;
        uint8_t size = big ? 5u : 3u;
        uint8_t shift = (uint8_t)(circle->x - left);
        bool right = (shift < 8u);
        uint8_t row;
        if (!right) {
            shift = (uint8_t)-shift;
            if (shift >= 8u) {
                continue;
            }
        }
        for (row = 0; row < size; row++) {
            uint8_t y = (uint8_t)(circle->y + row);
            if (y < ROOM_SIZE) {
                line = (uint8_t)(ROOM_TOP + y);
                MISSILES[line] |= right ? (uint8_t)(shape[row] >> shift) : (uint8_t)(shape[row] << shift);
                if (line < s_hairFrom) s_hairFrom = line;
                if (line >= s_hairTo) s_hairTo = (uint8_t)(line + 1u);
            }
        }
    }
    if (s_hairFrom > s_hairTo) {
        s_hairFrom = s_hairTo;
    }
    for (i = 0; i < 4u; i++) {
        HPOS_MISSILE(3u - i) = (uint8_t)(ROOM_LEFT + left + (i << 1));
    }
}

// Each cloud is up to 64 pixels: players 2 and 3, four pixels a bit.
INTERRUPT_CODE static void showClouds(const Picture *picture)
{
    uint8_t i;
    for (i = 0; i < CLOUD_COUNT; i++) {
        const Cloud *cloud = &picture->clouds[i];
        Cloud *shown = &s_shownClouds[i];
        uint8_t row = cloudRows[i];
        atariCloudX[row] = cloud->x;
        atariCloudX[row + 1u] = cloud->x;
        if (cloud->left != shown->left || cloud->right != shown->right) {
            uint8_t line = (uint8_t)(ROOM_TOP + (row << 3));
            uint8_t end = (uint8_t)(line + cloudLines[i]);
            shown->left = cloud->left;
            shown->right = cloud->right;
            for (; line != end; line++) {
                PLAYER(2)[line] = cloud->left;
                PLAYER(3)[line] = cloud->right;
            }
        }
    }
}

INTERRUPT_CODE static void showPicture(const Picture *picture)
{
    uint8_t i;
    eraseSprites();
    for (i = 0; i < picture->count; i++) {
        const Sprite *sprite = &picture->sprites[i];
        if (sprite->sprite == SPRITE_SNOW_SMALL || sprite->sprite == SPRITE_SNOW_BIG) {
            drawSnow(sprite);
        } else {
            drawSprite(sprite);
        }
    }
    showPlayer(&picture->player);
    showHair(picture);
    showClouds(picture);
}

FRAME_INTERRUPT void atari_frameInterrupt(void)
{
    uint8_t bank = atariBank;
    atariBusy = true;
    GLOBAL_FrameCount++;
    if (s_ready != NO_PICTURE) {
        selectBank(SPRITE_BANK);
        showPicture(&s_pictures[s_ready]);
        s_ready = NO_PICTURE;
    }
    selectBank(SOUND_BANK_NUMBER);
    [[clang::noinline]] sound_update(); // stays in its bank, not in RAM with this
    selectBank(bank);
    atariBusy = false;
}

void console_waitFrame(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

// ---------------------------------------------------------------- colours

static bool hasText(uint8_t row)
{
    const uint8_t *columns = s_textColumns[row];
    return (columns[0] | columns[1] | columns[2] | columns[3]) != 0u;
}

static void setRowColours(uint8_t row)
{
    const uint8_t *palette = &atariPalettes[s_rowPalette[row] * 3u];
    uint8_t i;
    for (i = 0; i < 3u; i++) {
        uint8_t colour = palette[i];
        if (s_flash != FLASH_OFF) {
            colour = atariPico8Colours[TITLE_FLASH_COLOUR(s_flash)];
        }
        if (i == 2u && hasText(row)) {
            colour = atariPico8Colours[WHITE]; // the colour of text
        }
        atariRowColours[i * ROWS + row] = colour;
    }
}

static void setColours(void)
{
    uint8_t row;
    for (row = 0; row < ROWS; row++) {
        setRowColours(row);
    }
    COLOUR_BACKGROUND = atariPico8Colours[s_summit ? 2u : 0u];
    COLOUR_PLAYER(2) = atariPico8Colours[s_summit ? 14u : 1u];
    COLOUR_PLAYER(3) = atariPico8Colours[s_summit ? 14u : 1u];
}

void console_setHairColour(uint8_t pico8Colour)
{
    s_hairColour = pico8Colour;
    COLOUR_PLAYER(0) = atariPico8Colours[pico8Colour];
    COLOUR_PF3 = atariPico8Colours[pico8Colour];
}

void console_setTitleFlash(TitleFlash flash)
{
    s_flash = flash;
    setColours();
}

// ---------------------------------------------------------------- start-up

static void makeDisplayList(void)
{
    uint8_t *out = s_displayList;
    uint8_t line;
    *out++ = MODE_BLANK_8;
    *out++ = MODE_BLANK_8;
    *out++ = MODE_BLANK_8;
    *out++ = MODE_BLANK_8 | ROW_INTERRUPT; // the first row's colours
    *out++ = MODE_E | LOAD_ADDRESS;
    *out++ = (uint8_t)(uint16_t)SCREEN;
    *out++ = (uint8_t)((uint16_t)SCREEN >> 8);
    // Reading the room's bytes takes so much of the processor's time that a
    // row's interrupt comes two lines before it. The last is the room's end.
    for (line = 1; line < ROOM_SIZE; line++) {
        *out++ = ((line & 7u) == 6u) ? (MODE_E | ROW_INTERRUPT) : MODE_E;
    }
    *out++ = JUMP_AT_BLANK;
    *out++ = (uint8_t)(uint16_t)s_displayList;
    *out = (uint8_t)((uint16_t)s_displayList >> 8);
}

void console_init(void)
{
    uint8_t i;
    uint16_t n;

    for (n = 0; n < sizeof(s_playerGraphics); n++) {
        (&s_playerGraphics[0][0])[n] = 0;
    }
    for (n = 0; n < sizeof(s_screens); n++) {
        (&s_screens[0][0][0])[n] = 0;
    }
    clouds_reset();
    makeDisplayList();

    pokey_init();
#if defined(__ATARI5200__)
    CONSOLE = POTS_ON;
    SERIAL_CONTROL = KEYPAD_SCAN; // without debouncing, which some emulators do not have
#endif
    KEY_INTERRUPTS = 0;

    COLOUR_PLAYER(1) = atariPico8Colours[SKIN];
    console_setHairColour(s_hairColour);
    setColours();
    SIZE_PLAYER(2) = QUAD_WIDTH;
    SIZE_PLAYER(3) = QUAD_WIDTH;
    PRIORITY = FIFTH_PLAYER | PLAYERS_01_FRONT;
    PLAYER_BASE = (uint8_t)((uint16_t)s_playerGraphics >> 8) - 3u; // the missiles are 0x300 in
    GRAPHICS_CONTROL = PLAYERS_ON;

    VERTICAL_VECTOR = atari_verticalInterrupt;
    DISPLAY_LIST_VECTOR = atari_rowInterrupt;
    DISPLAY_LIST = s_displayList;
    DMA_CONTROL = DMA_NARROW | DMA_MISSILES | DMA_PLAYERS | DMA_ONE_LINE | DMA_LIST;
    atariRow = 0;
    INTERRUPTS = ROW_AND_VERTICAL;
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

#if defined(__ATARI5200__)
uint8_t port_getInputs(void)
{
    uint8_t x = STICK_X;
    uint8_t y = STICK_Y;
    uint8_t keypad = SERIAL_CONTROL;
    uint8_t input = 0;
    if (x < 0x40u) input |= PORT_INPUT_LEFT_MASK;
    if (x >= 0xA8u) input |= PORT_INPUT_RIGHT_MASK;
    if (y < 0x40u) input |= PORT_INPUT_UP_MASK;
    if (y >= 0xA8u) input |= PORT_INPUT_DOWN_MASK;
    if ((keypad & KEY_HELD) == 0u && (KEY_CODE & KEY_BITS) == KEY_START) input |= PORT_INPUT_START_MASK;
    if (TRIGGER == 0u) input |= PORT_INPUT_B_MASK;               // the upper button jumps
    if ((keypad & LOWER_BUTTON) == 0u) input |= PORT_INPUT_Y_MASK; // and the lower one dashes
    return input;
}
#else
uint8_t port_getInputs(void)
{
    uint8_t stick = STICK;
    uint8_t input = 0;
    if ((stick & STICK_LEFT) == 0u) input |= PORT_INPUT_LEFT_MASK;
    if ((stick & STICK_RIGHT) == 0u) input |= PORT_INPUT_RIGHT_MASK;
    if ((stick & STICK_UP) == 0u) input |= PORT_INPUT_UP_MASK;
    if ((stick & STICK_DOWN) == 0u) input |= PORT_INPUT_DOWN_MASK;
    if ((CONSOLE & START_KEY) == 0u) input |= PORT_INPUT_START_MASK;
    if (TRIGGER == 0u) input |= PORT_INPUT_B_MASK; // the button jumps
    // and a second one, or the space bar, dashes
    if (((PADDLES_COUNTING & 1u) == 0u && SECOND_BUTTON < SECOND_BUTTON_DOWN) ||
        ((SERIAL_CONTROL & KEY_HELD) == 0u && (KEY_CODE & KEY_BITS) == KEY_SPACE)) {
        input |= PORT_INPUT_Y_MASK;
    }
    return input;
}
#endif

// The whole room fits on the screen, which does not shake.
void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    (void)player;
}

// ---------------------------------------------------------------- background

// With the graphics bank there.
FIXED static void drawCell(uint8_t cell)
{
    uint8_t row = cell >> 4;
    uint8_t number = atariTileNumber[roomCells[cell]];
    const uint8_t *in = &atariTiles[(uint16_t)(s_rowPalette[row] * atariTileCount + number) << 4];
    uint8_t *screen = &SCREEN[row << 3][(cell & 15u) << 1];
    uint8_t *background = &BACKGROUND[row << 3][(cell & 15u) << 1];
    uint8_t line;
    for (line = 0; line < 8u; line++) {
        screen[0] = background[0] = in[0];
        screen[1] = background[1] = in[1];
        in += 2;
        screen += LINE_BYTES;
        background += LINE_BYTES;
    }
}

FIXED void console_updateCell(uint8_t cell)
{
    selectBank(TILE_BANK);
    drawCell(cell);
    selectBank(CODE_BANK);
}

// The palette that suits the tiles of each row best, then the tiles.
FIXED static void drawRoom(void)
{
    uint8_t cell = 0;
    uint8_t row;
    selectBank(TILE_BANK);
    for (row = 0; row < ROWS; row++) {
        uint16_t best = 0xFFFF;
        uint8_t palette;
        for (palette = 0; palette < 8u; palette++) {
            const uint8_t *cells = &roomCells[row << 4];
            uint16_t errors = 0;
            uint8_t column;
            for (column = 0; column < ROW_TILES; column++) {
                errors += atariTileErrors[(atariTileNumber[cells[column]] << 3) + palette];
            }
            if (errors < best) {
                best = errors;
                s_rowPalette[row] = palette;
            }
        }
    }
    do {
        drawCell(cell);
        cell++;
    } while (cell != 0u);
    selectBank(CODE_BANK);
}

void console_showRoom(bool title)
{
    uint8_t row;
    (void)title;
    for (row = 0; row < ROWS; row++) {
        uint8_t i;
        for (i = 0; i < LINE_BYTES / 8u; i++) {
            s_textColumns[row][i] = 0;
        }
    }
    drawRoom();
    setColours();
}

// A letter is one byte wide; character 0 puts back that byte of the room.
FIXED static void drawLetter(uint8_t column, uint8_t row, uint8_t character)
{
    const uint8_t *in;
    uint8_t step = 1;
    uint8_t line;
    selectBank(TILE_BANK);
    if (character != 0u) {
        in = &atariLetters[(uint8_t)(character - ' ') << 3];
    } else {
        uint8_t number = atariTileNumber[roomCells[(row << 4) | (column >> 1)]];
        in = &atariTiles[((uint16_t)(s_rowPalette[row] * atariTileCount + number) << 4) + (column & 1u)];
        step = 2;
    }
    for (line = 0; line < 8u; line++) {
        SCREEN[(row << 3) + line][column] = *in;
        BACKGROUND[(row << 3) + line][column] = *in;
        in += step;
    }
    selectBank(CODE_BANK);
}

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint8_t *columns;
    uint8_t bit;
    bool hadText;
    if (column >= LINE_BYTES || row >= ROWS) {
        return;
    }
    columns = &s_textColumns[row][column >> 3];
    bit = (uint8_t)(1u << (column & 7u));
    hadText = hasText(row);
    if (character == 0u) {
        *columns &= (uint8_t)~bit;
    } else {
        *columns |= bit;
    }
    drawLetter(column, row, character);
    if (hadText != hasText(row)) {
        setRowColours(row);
    }
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    Picture *picture = &s_pictures[s_making];
    s_skipping = (s_ready != NO_PICTURE);
    if (s_skipping) {
        return;
    }
    picture->count = 0;
    picture->hairCount = 0;
    picture->player.sprite = NO_SPRITE;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    Picture *picture = &s_pictures[s_making];
    Sprite *out;
    if (s_skipping) {
        return;
    }
    if (IS_PLAYER_SPRITE(sprite)) {
        out = &picture->player;
    } else if (sprite == SPRITE_HAIR_BIG || sprite == SPRITE_HAIR_SMALL) {
        if (picture->hairCount == HAIR_DRAWN) {
            return;
        }
        out = &picture->hair[picture->hairCount++];
    } else {
        if (picture->count == MAX_SPRITES) {
            return;
        }
        out = &picture->sprites[picture->count++];
    }
    out->sprite = sprite;
    out->x = x;
    out->y = y;
    out->flip = flip;
}

// Only the part in the room is drawn, four pixels at a time.
static void moveClouds(Picture *picture)
{
    uint8_t i;
    for (i = 0; i < CLOUD_COUNT; i++) {
        Cloud *cloud = &picture->clouds[i];
        uint8_t left;
        uint8_t right;
        uint8_t quads;
        clouds_move(i, &left, &right);
        quads = (uint8_t)(right - left) >> 2;
        cloud->x = (uint8_t)(ROOM_LEFT + left);
        cloud->left = (quads >= 8u) ? 0xFFu : (uint8_t)~(0xFFu >> quads);
        cloud->right = (quads >= 16u) ? 0xFFu : (quads > 8u) ? (uint8_t)~(0xFFu >> (quads - 8u)) : 0u;
    }
}

void console_endSprites(void)
{
    if (s_skipping) {
        return;
    }
    moveClouds(&s_pictures[s_making]);
    if (s_summit != GLOBAL_PlayerData.doubleDashUnlocked) {
        s_summit = GLOBAL_PlayerData.doubleDashUnlocked;
        setColours();
    }
    s_ready = s_making;
    s_making ^= 1u;
}
