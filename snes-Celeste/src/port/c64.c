// Commodore 64.
//
// The screen is a bitmap with two colours in each 8 x 8 cell, the room in the
// middle of it. Madeline is hardware sprites, one for each of her colours and
// one for her hair. Other sprites are added to the bitmap, and taken away
// again from a copy of the room without them.
//
// The sprites are drawn in the interrupt at each frame, from the list the
// game made last; room cells and letters are written as they change. The
// whole game is in RAM, copied there from the cartridge at the start; only
// the rooms stay on the cartridge.

#include "common.h"
#include "pico8_sound.h"

extern const uint8_t c64Tiles[];
extern const uint8_t c64TileColours[]; // the colour of set pixels * 16 + that of the others
extern const uint8_t c64TileNumber[];
extern const uint8_t c64Letters[];
extern const uint8_t c64Sprites[]; // under the chips, so only c64_drawSprites reads it
extern const uint8_t c64SpriteIndex[];
// For each picture and shift: where its first drawn byte is in c64Sprites (two bytes),
// first drawn line * 16 + how many, first drawn byte * 16 + how many.
extern const uint8_t c64SpriteShapes[];
extern const uint8_t c64SpriteColours[];
extern const uint8_t c64Players[]; // for each picture and way round, eight lines of each colour
extern const uint8_t c64ForPico8[];

void c64_copyUnderChips(uint8_t *buffer); // see c64_start.s

// ---------------------------------------------------------------- hardware

#define REG8(address) (*(volatile uint8_t *)(address))

#define SPRITE_X(n) REG8(0xD000 + 2u * (n))
#define SPRITE_Y(n) REG8(0xD001 + 2u * (n))
#define SPRITES_X_HIGH REG8(0xD010)
#define VIC_CONTROL REG8(0xD011)
#define RASTER REG8(0xD012)
#define SPRITES_ON REG8(0xD015)
#define VIC_CONTROL_2 REG8(0xD016)
#define VIC_MEMORY REG8(0xD018)
#define VIC_INTERRUPTS REG8(0xD019)
#define VIC_INTERRUPTS_ON REG8(0xD01A)
#define SPRITES_TALL REG8(0xD017)
#define SPRITES_BEHIND REG8(0xD01B)
#define SPRITES_MULTICOLOUR REG8(0xD01C)
#define SPRITES_WIDE REG8(0xD01D)
#define BORDER_COLOUR REG8(0xD020)
#define SPRITE_COLOUR(n) REG8(0xD027 + (n))
#define SID_FREQUENCY_LOW(n) REG8(0xD400 + 7u * (n))
#define SID_FREQUENCY_HIGH(n) REG8(0xD401 + 7u * (n))
#define SID_PULSE_LOW(n) REG8(0xD402 + 7u * (n))
#define SID_PULSE_HIGH(n) REG8(0xD403 + 7u * (n))
#define SID_CONTROL(n) REG8(0xD404 + 7u * (n))
#define SID_ATTACK_DECAY(n) REG8(0xD405 + 7u * (n))
#define SID_SUSTAIN_RELEASE(n) REG8(0xD406 + 7u * (n))
#define SID_VOLUME REG8(0xD418)
#define SID_PADDLE_X REG8(0xD419)
#define KEY_COLUMNS REG8(0xDC00) // and joystick port 2, low while held
#define KEY_ROWS REG8(0xDC01)
#define KEY_COLUMNS_OUT REG8(0xDC02)
#define CIA1_INTERRUPTS REG8(0xDC0D)
#define VIC_BANK REG8(0xDD00)
#define VIC_BANK_OUT REG8(0xDD02)
#define CIA2_TIMER_LOW REG8(0xDD04)
#define CIA2_TIMER_HIGH REG8(0xDD05)
#define CIA2_INTERRUPTS REG8(0xDD0D)
#define CIA2_TIMER_CONTROL REG8(0xDD0E)
#define IRQ_VECTOR (*(void (**)(void))0xFFFE)
#define NMI_VECTOR (*(void (**)(void))0xFFFA)

#define COLOURS ((uint8_t *)0xC000u) // for each cell of the screen
#define SPRITE_POINTERS ((uint8_t *)0xC3F8u)
#define SPRITE_GRAPHICS ((uint8_t *)0xC400u)
#define BITMAP ((uint8_t *)0xE000u)
#define SCREEN_CELLS 1000u

#define BITMAP_ON 0x3Bu        // with the screen on, 25 rows
#define FORTY_COLUMNS 0x08u
#define BITMAP_AT_2000 0x08u   // and the colours at 0, in the graphics chip's 16K
#define LAST_16K 0x00u         // the graphics chip sees 0xC000 to 0xFFFF
#define RASTER_INTERRUPT 0x01u
#define ALL_SOURCES_OFF 0x7Fu
#define TIMER_SOURCE_ON 0x81u
#define TIMER_START_ONCE 0x19u
#define FRAME_LINE 212u        // just below the room

#define STICK_DIRECTIONS 0x0Fu
#define STICK_FIRE 0x10u
#define SELECT_PADDLES_2 0xBFu // the second fire button is read as port 2's paddle
#define SECOND_FIRE_DOWN 0x80u
#define COLUMN_0 0xFEu
#define COLUMN_7 0x7Fu
#define ROW_RETURN 0x02u       // in column 0
#define ROW_SPACE 0x10u        // in column 7

#define SID_GATE 0x01u
#define SID_TRIANGLE 0x10u
#define SID_SAW 0x20u
#define SID_PULSE 0x40u
#define SID_NOISE 0x80u
#define SID_LOUDEST 0x0Fu
#define NOISE_CHANNEL 2u // which the music's third voice shares

#define DARK_GREY 11u
#define OUTSIDE_COLOURS 0xBBu // only dark grey, whatever is in the bitmap

// ---------------------------------------------------------------- memory

#define ROOM_SIZE 128u
#define ROWS 16u
#define COLUMNS 16u
#define CELL_LEFT 12u
#define CELL_TOP 4u
#define ROOM_BITMAP (BITMAP + CELL_TOP * 320u + CELL_LEFT * 8u)
#define ROOM_COLOURS (COLOURS + CELL_TOP * 40u + CELL_LEFT)
#define SPRITE_LEFT 120u // where the room starts, as sprites' places
#define SPRITE_TOP 83u
#define SPRITE_BYTES 64u
#define PLAYER_SPRITES 4u // her colours other than her hair's
#define HAIR_SPRITE 4u
#define PLAYER_SPRITE_BITS 0x0Fu
#define HAIR_SPRITE_BIT 0x10u
#define HAIR_LEFT 8u // where Madeline is in her hair's sprite
#define HAIR_TOP 7u
#define HAIR_LINES 21u
#define MAX_SPRITES 48u
#define NO_SPRITE 0xFFu
#define LETTER_LEFT 0x01u // which halves of a cell have letters
#define LETTER_RIGHT 0x02u

// Where there is room for these, as they do not fit with the rest (see c64.ld).
#define AFTER_SPRITES __attribute__((section(".after_sprites")))
#define ABOVE_ROOM __attribute__((section(".above_room")))

AFTER_SPRITES uint8_t c64Background[ROOM_CELLS][8]; // the room's bitmap without sprites
AFTER_SPRITES uint8_t c64CellColours[ROOM_CELLS];   // and its colours
AFTER_SPRITES static uint8_t s_letters[ROOM_CELLS];

typedef struct {
    uint8_t sprite;
    uint8_t x;
    uint8_t y;
    uint8_t flip;
} Sprite;

// See c64_draw.s.
void c64_eraseSprites(void);
void c64_drawSprites(const Sprite *sprites, uint8_t count);

typedef struct {
    Sprite player;
    Sprite hair[HAIR_DRAWN];
    uint8_t hairCount;
    Sprite sprites[MAX_SPRITES];
    uint8_t count;
} Picture;


ABOVE_ROOM static Picture s_pictures[2];
static Picture *s_making = &s_pictures[0];
static Picture *volatile s_ready; // or 0
static bool s_skipping; // the last picture is not shown yet

static volatile TitleFlash s_flash;
static TitleFlash s_shownFlash;
static bool s_pal;         // 50 frames a second, not 60
static uint8_t s_palFrames;

// For small and big circles of hair, and each of the eight places in a byte:
// for each line, two bytes.
ABOVE_ROOM static uint8_t s_hairCircles[2][8][5][2];

// Where a cell of the room is on the screen.
static inline __attribute__((always_inline)) uint8_t *cellBitmap(uint8_t cell)
{
    static const uint16_t rows[ROWS] = {
        0, 320, 640, 960, 1280, 1600, 1920, 2240, 2560, 2880, 3200, 3520, 3840, 4160, 4480, 4800,
    };
    return ROOM_BITMAP + rows[cell >> 4] + ((cell & 15u) << 3);
}

static inline __attribute__((always_inline)) uint8_t *cellColours(uint8_t cell)
{
    static const uint16_t rows[ROWS] = {0, 40, 80, 120, 160, 200, 240, 280, 320, 360, 400, 440, 480, 520, 560, 600};
    return ROOM_COLOURS + rows[cell >> 4] + (cell & 15u);
}

// ---------------------------------------------------------------- the frame interrupt

// Lines outside the room are left out. The loops count in bytes, not with
// pointers, which the compiler makes much faster.
static void showPlayer(const Picture *picture)
{
    const Sprite *player = &picture->player;
    const uint8_t *graphics;
    uint8_t *hair = SPRITE_GRAPHICS + HAIR_SPRITE * SPRITE_BYTES;
    uint8_t *circles = &s_hairCircles[0][0][0][0];
    uint8_t pictureNumber;
    uint8_t top = player->y;
    uint16_t x;
    uint16_t hairX;
    uint8_t y;
    uint8_t n;
    uint8_t i;

    if (player->sprite == NO_SPRITE) {
        SPRITES_ON = 0;
        return;
    }
    for (i = 0; i < HAIR_LINES * 3u; i++) {
        hair[i] = 0;
    }
    pictureNumber = (uint8_t)(((player->sprite - 1u) << 1) | (player->flip & SPRITE_FLIP_X));
    graphics = &c64Players[((uint16_t)pictureNumber << 5) + ((uint16_t)pictureNumber << 3)]; // 40 bytes each
    for (i = 0; i < 8u; i++) {
        bool inRoom = (uint8_t)(top + i) < ROOM_SIZE;
        uint8_t at = (uint8_t)(i * 3u);
        hair[(uint8_t)(HAIR_TOP * 3u + 1u + at)] = inRoom ? graphics[i] : 0u;
        for (n = 0; n < PLAYER_SPRITES; n++) {
            SPRITE_GRAPHICS[at] = inRoom ? graphics[(uint8_t)(8u + (n << 3) + i)] : 0u;
            at += SPRITE_BYTES;
        }
    }
    for (n = 0; n < picture->hairCount; n++) {
        const Sprite *circle = &picture->hair[n];
        bool big = (circle->sprite == SPRITE_HAIR_BIG);
        uint8_t size = big ? 5u : 3u;
        uint8_t left = (uint8_t)(circle->x - player->x + HAIR_LEFT);
        uint8_t line = (uint8_t)(circle->y - top + HAIR_TOP);
        uint8_t byte = left >> 3;
        uint8_t from = (uint8_t)((big ? 80u : 0u) + (left & 7u) * 10u);
        uint8_t at = (uint8_t)(line * 3u + byte);
        if (left >= 24u || (uint8_t)(line + size) > HAIR_LINES) {
            continue;
        }
        for (i = 0; i < size; i++, from += 2, at += 3) {
            if ((uint8_t)(circle->y + i) >= ROOM_SIZE) {
                continue;
            }
            hair[at] |= circles[from];
            if (byte < 2u) {
                hair[(uint8_t)(at + 1u)] |= circles[(uint8_t)(from + 1u)];
            }
        }
    }

    x = (uint16_t)(SPRITE_LEFT + (int8_t)player->x);
    hairX = x - HAIR_LEFT;
    y = (uint8_t)(SPRITE_TOP + (int8_t)top);
    for (n = 0; n < PLAYER_SPRITES; n++) {
        SPRITE_X(n) = (uint8_t)x;
        SPRITE_Y(n) = y;
    }
    SPRITE_X(HAIR_SPRITE) = (uint8_t)hairX;
    SPRITE_Y(HAIR_SPRITE) = (uint8_t)(y - HAIR_TOP);
    SPRITES_X_HIGH = ((x >> 8) ? PLAYER_SPRITE_BITS : 0u) | ((hairX >> 8) ? HAIR_SPRITE_BIT : 0u);
    SPRITES_ON = PLAYER_SPRITE_BITS | HAIR_SPRITE_BIT;
}

static void fillRoomColours(uint8_t colours)
{
    uint8_t *out = ROOM_COLOURS;
    uint8_t row;
    for (row = 0; row < ROWS; row++) {
        uint8_t i;
        for (i = 0; i < COLUMNS; i++) {
            out[i] = colours;
        }
        out += 40;
    }
}

static void showRoomColours(void)
{
    const uint8_t *in = c64CellColours;
    uint8_t *out = ROOM_COLOURS;
    uint8_t row;
    for (row = 0; row < ROWS; row++) {
        uint8_t i;
        for (i = 0; i < COLUMNS; i++) {
            out[i] = in[i];
        }
        in += COLUMNS;
        out += 40;
    }
}

// While the title flashes, the room is one colour and has no sprites.
static void showPicture(const Picture *picture)
{
    c64_eraseSprites();
    if (s_flash != s_shownFlash) {
        s_shownFlash = s_flash;
        if (s_flash == FLASH_OFF) {
            showRoomColours();
        } else {
            static const uint8_t flashColours[] = {0, 7, 2, 12, 0};
            uint8_t colour = c64ForPico8[flashColours[s_flash]];
            fillRoomColours((uint8_t)(colour << 4 | colour));
        }
    }
    if (s_flash != FLASH_OFF) {
        SPRITES_ON = 0;
        return;
    }
    showPlayer(picture);
    c64_drawSprites(picture->sprites, picture->count);
}

// From the start-up file, with the next frame's interrupt allowed to come
// before this one has finished; that one only counts the frame.
__attribute__((interrupt_norecurse, noinline)) void c64_frameInterrupt(void)
{
    GLOBAL_FrameCount++;
    if (s_ready) {
        showPicture(s_ready);
        s_ready = 0;
    }
    sound_update();
    if (s_pal && ++s_palFrames == 5u) { // as if a sixth frame had come
        s_palFrames = 0;
        GLOBAL_FrameCount++;
        sound_update();
    }
}

void console_waitFrame(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

// ---------------------------------------------------------------- sound

// For the PAL console's clock; the NTSC one's is 1/27 faster.
static const uint16_t noteFrequencies[64] = {
    1114, 1180, 1250, 1324, 1403, 1487, 1575, 1669,
    1768, 1873, 1984, 2103, 2228, 2360, 2500, 2649,
    2807, 2973, 3150, 3338, 3536, 3746, 3969, 4205,
    4455, 4720, 5001, 5298, 5613, 5947, 6300, 6675,
    7072, 7492, 7938, 8410, 8910, 9440, 10001, 10596,
    11226, 11894, 12601, 13350, 14144, 14985, 15876, 16820,
    17820, 18880, 20002, 21192, 22452, 23787, 25202, 26700,
    28288, 29970, 31752, 33640, 35640, 37760, 40005, 42384,
};

// The nearest of the SID's waves to each PICO-8 instrument, and how much of a pulse is high.
static const uint8_t waves[8] = {
    SID_TRIANGLE, SID_SAW, SID_SAW, SID_PULSE, SID_PULSE, SID_PULSE, SID_NOISE, SID_TRIANGLE,
};
static const uint8_t pulseWidths[8] = {0, 0, 0, 0x08, 0x04, 0x06, 0, 0};

static uint8_t s_volumes[3];
static Voice s_thirdVoice; // to play again when the noise stops
static bool s_noise;

// A voice gets quieter by lowering its sustain, but louder only by starting again.
static void play(uint8_t channel, const Voice *voice)
{
    uint8_t wave = waves[voice->wave];
    uint16_t frequency = noteFrequencies[voice->pitch];
    if (voice->volume == 0u) {
        SID_CONTROL(channel) = wave;
        s_volumes[channel] = 0;
        return;
    }
    if (!s_pal) {
        frequency -= (frequency >> 5) + (frequency >> 8);
    }
    if (voice->bend) {
        frequency += frequency >> 7;
    }
    SID_FREQUENCY_LOW(channel) = (uint8_t)frequency;
    SID_FREQUENCY_HIGH(channel) = (uint8_t)(frequency >> 8);
    SID_PULSE_HIGH(channel) = pulseWidths[voice->wave];
    SID_SUSTAIN_RELEASE(channel) = (uint8_t)(voice->volume << 5);
    if (voice->volume > s_volumes[channel]) {
        SID_CONTROL(channel) = wave;
    }
    SID_CONTROL(channel) = wave | SID_GATE;
    s_volumes[channel] = voice->volume;
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    if (channel == NOISE_CHANNEL) {
        s_thirdVoice = *voice;
        if (s_noise) {
            return;
        }
    }
    play(channel, voice);
}

void console_setNoise(const Voice *voice)
{
    s_noise = (voice->volume != 0u);
    play(NOISE_CHANNEL, s_noise ? voice : &s_thirdVoice);
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    SPRITE_COLOUR(HAIR_SPRITE) = c64ForPico8[pico8Colour];
}

void console_setTitleFlash(TitleFlash flash)
{
    s_flash = flash;
}

// ---------------------------------------------------------------- start-up

void c64_frameStart(void);
void c64_ignore(void);

static void makeHairCircles(void)
{
    static const uint8_t shapes[2][5] = {{0x40, 0xE0, 0x40}, {0x70, 0xF8, 0xF8, 0xF8, 0x70}};
    uint8_t big;
    for (big = 0; big < 2u; big++) {
        uint8_t shift;
        for (shift = 0; shift < 8u; shift++) {
            uint8_t line;
            for (line = 0; line < 5u; line++) {
                uint16_t pixels = (uint16_t)shapes[big][line] << (8u - shift);
                s_hairCircles[big][shift][line][0] = (uint8_t)(pixels >> 8);
                s_hairCircles[big][shift][line][1] = (uint8_t)pixels;
            }
        }
    }
}

// Counts the lines of a frame: up to 311 on a PAL console, 262 on an NTSC one.
static bool isPal(void)
{
    uint8_t highest = 0;
    while (!(VIC_CONTROL & 0x80u)) {
    }
    while (VIC_CONTROL & 0x80u) {
        uint8_t line = RASTER;
        if (line > highest) {
            highest = line;
        }
    }
    return highest > 0x10u;
}

// The RESTORE key's interrupt cannot be turned off, and would crash the game while the
// cartridge hides the RAM. It comes only when its line goes down, so this holds the line
// down: an interrupt from the timer that is never acknowledged.
static void disableRestoreKey(void)
{
    CIA2_INTERRUPTS = ALL_SOURCES_OFF;
    (void)CIA2_INTERRUPTS;
    NMI_VECTOR = c64_ignore;
    CIA2_TIMER_LOW = 1;
    CIA2_TIMER_HIGH = 0;
    CIA2_INTERRUPTS = TIMER_SOURCE_ON;
    CIA2_TIMER_CONTROL = TIMER_START_ONCE;
}

void console_init(void)
{
    static const uint8_t playerColours[PLAYER_SPRITES] = {3, 15, 7, 1};
    uint16_t i;
    uint8_t n;

    disableRestoreKey();
    // These keep what the last program left in them, even after a reset.
    SPRITES_ON = 0;
    SPRITES_TALL = 0;
    SPRITES_BEHIND = 0;
    SPRITES_MULTICOLOUR = 0;
    SPRITES_WIDE = 0;
    for (i = 0; i < SCREEN_CELLS; i++) {
        COLOURS[i] = OUTSIDE_COLOURS;
    }
    fillRoomColours(0);
    for (i = 0; i < (HAIR_SPRITE + 1u) * SPRITE_BYTES; i++) {
        SPRITE_GRAPHICS[i] = 0;
    }
    for (n = 0; n <= HAIR_SPRITE; n++) {
        SPRITE_POINTERS[n] = (uint8_t)((uint16_t)(SPRITE_GRAPHICS + n * SPRITE_BYTES - COLOURS) / SPRITE_BYTES);
    }
    for (n = 0; n < PLAYER_SPRITES; n++) {
        SPRITE_COLOUR(n) = c64ForPico8[playerColours[n]];
    }
    console_setHairColour(8);
    c64_copyUnderChips(c64Background[0]);
    makeHairCircles();
    s_pal = isPal();

    VIC_BANK_OUT |= 0x03u;
    VIC_BANK = (uint8_t)((VIC_BANK & 0xFCu) | LAST_16K);
    VIC_MEMORY = BITMAP_AT_2000;
    VIC_CONTROL_2 = FORTY_COLUMNS;
    BORDER_COLOUR = DARK_GREY;
    KEY_COLUMNS_OUT = 0xFF;
    KEY_COLUMNS = SELECT_PADDLES_2;

    for (n = 0; n < 3u; n++) {
        SID_ATTACK_DECAY(n) = 0;
        SID_PULSE_LOW(n) = 0;
    }
    SID_VOLUME = SID_LOUDEST;

    CIA1_INTERRUPTS = ALL_SOURCES_OFF;
    (void)CIA1_INTERRUPTS;
    IRQ_VECTOR = c64_frameStart;
    RASTER = FRAME_LINE;
    VIC_CONTROL = BITMAP_ON;
    VIC_INTERRUPTS = 0xFF;
    VIC_INTERRUPTS_ON = RASTER_INTERRUPT;
    __asm__ volatile("cli");
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    // The joystick has up, down, left and right the other way round from the game.
    static const uint8_t directions[16] = {0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15};
    uint8_t stick = (uint8_t)~KEY_COLUMNS;
    uint8_t input = directions[stick & STICK_DIRECTIONS];
    bool secondFire = SID_PADDLE_X < SECOND_FIRE_DOWN;
    uint8_t keys;

    KEY_COLUMNS = COLUMN_0;
    keys = (uint8_t)~KEY_ROWS;
    if (keys & ROW_RETURN) input |= PORT_INPUT_START_MASK;
    KEY_COLUMNS = COLUMN_7;
    keys = (uint8_t)~KEY_ROWS;
    KEY_COLUMNS = SELECT_PADDLES_2;

    if (stick & STICK_FIRE) input |= PORT_INPUT_B_MASK; // fire jumps
    if (secondFire || (keys & ROW_SPACE)) input |= PORT_INPUT_Y_MASK; // and the second fire button or space dashes
    return input;
}

// The whole room fits on the screen, which does not shake.
void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    (void)player;
}

// ---------------------------------------------------------------- background

static void showCellColours(uint8_t cell)
{
    if (s_flash == FLASH_OFF) {
        *cellColours(cell) = c64CellColours[cell];
    }
}

void console_updateCell(uint8_t cell)
{
    uint8_t tile = c64TileNumber[roomCells[cell]];
    const uint8_t *in = &c64Tiles[(uint16_t)tile << 3];
    uint8_t *screen = cellBitmap(cell);
    uint8_t *background = c64Background[cell];
    uint8_t line;
    for (line = 0; line < 8u; line++) {
        screen[line] = background[line] = in[line];
    }
    c64CellColours[cell] = c64TileColours[tile];
    s_letters[cell] = 0;
    showCellColours(cell);
}

void console_showRoom(bool title)
{
    uint8_t cell = 0;
    (void)title;
    do {
        console_updateCell(cell);
        cell++;
    } while (cell != 0u);
}

// A letter is half a cell wide, white on black; character 0 puts back that half of the room.
void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint8_t cell = (uint8_t)((row << 4) | (column >> 1));
    bool right = column & 1u;
    uint8_t keep = right ? 0xF0u : 0x0Fu;
    uint8_t half = right ? LETTER_RIGHT : LETTER_LEFT;
    uint8_t tile;
    const uint8_t *in;
    uint8_t *screen;
    uint8_t *background;
    uint8_t line;

    if (column >= 2u * COLUMNS || row >= ROWS) {
        return;
    }
    tile = c64TileNumber[roomCells[cell]];
    in = (character != 0u) ? &c64Letters[(uint8_t)(character - ' ') << 3] : &c64Tiles[(uint16_t)tile << 3];
    screen = cellBitmap(cell);
    background = c64Background[cell];
    for (line = 0; line < 8u; line++) {
        uint8_t pixels = in[line];
        if (character != 0u && right) {
            pixels >>= 4;
        }
        screen[line] = background[line] = (uint8_t)((background[line] & keep) | (pixels & (uint8_t)~keep));
    }
    if (character != 0u) {
        s_letters[cell] |= half;
        c64CellColours[cell] = 0x10; // white on black
    } else {
        s_letters[cell] &= (uint8_t)~half;
        if (s_letters[cell] == 0u) {
            c64CellColours[cell] = c64TileColours[tile];
        }
    }
    showCellColours(cell);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    Picture *picture = s_making;
    s_skipping = (s_ready != 0);
    if (s_skipping) {
        return;
    }
    picture->count = 0;
    picture->hairCount = 0;
    picture->player.sprite = NO_SPRITE;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    Picture *picture = s_making;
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

void console_endSprites(void)
{
    if (s_skipping) {
        return;
    }
    s_ready = s_making;
    s_making = (s_making == &s_pictures[0]) ? &s_pictures[1] : &s_pictures[0];
}
