// Arduboy: an ATmega32U4 at 16 MHz, 2.5K of RAM, and a screen of 128 x 64
// pixels, on or off, with memory of its own.
//
// There is no room in the RAM for a copy of the screen. Each frame is made
// eight lines at a time, the room and then the sprites and text over it,
// and each strip is sent to the screen as soon as it is made.
//
// The screen shows half of the room's height, and follows Madeline up and
// down. The rooms are packed (see generateConsoleAssets.py) and unpacked
// whenever the game reads them.

#include <avr/interrupt.h>
#include <avr/io.h>

#include "common.h"
#include "pico8_sound.h"

extern const __flash uint8_t arduboyTiles[];
extern const __flash uint8_t arduboyTileNumber[];
extern const __flash uint8_t arduboySprites[];    // for each picture, eight columns and their mask
extern const __flash uint8_t arduboySpriteIndex[];
extern const __flash uint8_t arduboyHair[];       // the hair alone in Madeline's pictures, then in the hair's
extern const __flash uint8_t arduboyLetters[];    // four columns for each character the game prints
extern const __flash uint8_t arduboyRooms[];
extern const __flash uint16_t arduboyRoomStarts[];
extern const __flash uint8_t arduboyCodeCounts[]; // how many tiles have a code of each length
extern const __flash uint8_t arduboyCodeTiles[];  // the tiles, in the order of their codes
extern const __flash uint8_t arduboyFollower[];   // the tile that most often follows each one in a row
extern const __flash uint8_t arduboyRoomInfo[];   // spawn x * 16 + y, object count, then type, x * 16 + y per object

// Where the game thinks the rooms are: not in the flash, so that reading
// them can be told apart (Makefile.arduboy places them).
extern const __flash uint8_t roomTiles[];
extern const __flash uint8_t roomInfo[];

extern bool GLOBAL_MonumentTextDisplayed;

// ---------------------------------------------------------------- hardware

// The screen
#define SCREEN_SELECT 6u  // port D, low to talk to the screen
#define SCREEN_DATA 4u    // port D, high for pixels, low for commands
#define SCREEN_RESET 7u   // port D, low to reset it
#define SPI_SS 0u         // port B, an output so that the SPI stays the master
#define SPI_CLOCK 1u
#define SPI_OUT 2u

// The buttons, low while held
#define BUTTON_UP 0x80u    // port F
#define BUTTON_RIGHT 0x40u
#define BUTTON_LEFT 0x20u
#define BUTTON_DOWN 0x10u
#define BUTTON_A 0x40u     // port E
#define BUTTON_B 0x10u     // port B

// The LED's three colours, on port B, lit while low
#define LED_PINS 0xE0u

// The speaker's two pins, on port C: timer 3 toggles the first, and timer 1's
// interrupt the second.
#define SPEAKER_1 6u
#define SPEAKER_2 7u

#define SCREEN_WIDTH 128u
#define SCREEN_HEIGHT 64u
#define STRIPS 8u
#define ROOM_SIZE 128u
#define CAMERA_MAX (ROOM_SIZE - SCREEN_HEIGHT)
#define CAMERA_TITLE 40u

#define MAX_SPRITES 40u
#define MAX_LETTERS 64u
#define NO_PICTURE 0xFFu
#define NO_HAIR 0xF0u // in a sprite's flip, which has the number of its hair picture in the high bits

#define ROOM_TILES_SIZE (32u * ROOM_CELLS)
#define ROOM_INFO_SIZE 42u

// ---------------------------------------------------------------- memory

typedef struct {
    uint8_t picture;
    uint8_t x;
    uint8_t y;
    uint8_t flip;
} Sprite;

static Sprite s_sprites[MAX_SPRITES];
static uint8_t s_spriteCount;
static uint16_t s_letters[MAX_LETTERS]; // row << 12 | column << 7 | character
static uint8_t s_letterCount;
static uint8_t s_strip[SCREEN_WIDTH];
static uint8_t s_cameraY;
static int8_t s_shakeX;
static bool s_dimHair;
static TitleFlash s_flash;
static bool s_inverted;

static volatile uint8_t s_halfFrames;

// ---------------------------------------------------------------- the screen

static void sendByte(uint8_t value)
{
    SPDR = value;
    while (!(SPSR & (1u << SPIF))) {
    }
}

static void sendCommands(const __flash uint8_t *commands, uint8_t count)
{
    PORTD &= (uint8_t)~(1u << SCREEN_DATA);
    while (count != 0u) {
        sendByte(*commands++);
        count--;
    }
    PORTD |= 1u << SCREEN_DATA;
}

static const __flash uint8_t screenStart[] = {
    0xD5, 0xF0, // the fastest clock
    0x8D, 0x14, // its own power
    0xA1,       // columns from the left
    0xC8,       // rows from the top
    0x81, 0xCF, // brightness
    0xD9, 0xF1, // charge time
    0x20, 0x00, // across, then down to the next strip
    0xAF,       // on
};

static const __flash uint8_t wholeScreen[] = {0x21, 0, SCREEN_WIDTH - 1u, 0x22, 0, STRIPS - 1u};
static const __flash uint8_t normalScreen[] = {0xA6};
static const __flash uint8_t invertedScreen[] = {0xA7};

static void startScreen(void)
{
    DDRB |= (1u << SPI_SS) | (1u << SPI_CLOCK) | (1u << SPI_OUT) | LED_PINS;
    PORTB |= LED_PINS;
    DDRD |= (1u << SCREEN_SELECT) | (1u << SCREEN_DATA) | (1u << SCREEN_RESET);
    SPCR = (1u << SPE) | (1u << MSTR);
    SPSR = 1u << SPI2X; // 8 MHz
    PORTD &= (uint8_t)~(1u << SCREEN_RESET);
    for (volatile uint16_t i = 0; i < 2000u; i++) {
    }
    PORTD |= 1u << SCREEN_RESET;
    PORTD &= (uint8_t)~(1u << SCREEN_SELECT);
    sendCommands(screenStart, sizeof(screenStart));
}

// ---------------------------------------------------------------- drawing

static uint8_t reverseBits(uint8_t value)
{
    uint8_t result = 0;
    uint8_t i;
    for (i = 0; i < 8u; i++) {
        result = (uint8_t)(result << 1) | (value & 1u);
        value >>= 1;
    }
    return result;
}

static int16_t placeOf(uint8_t position)
{
    return (position >= 0xF0u) ? (int16_t)position - 256 : (int16_t)position;
}

// The room, in the strip whose top line is the room's line "top".
static void drawRoomStrip(uint8_t top)
{
    uint8_t shift = top & 7u;
    uint8_t upper = (uint8_t)((top >> 3) << 4);
    uint8_t *out = s_strip;
    uint8_t column;
    for (column = 0; column < 16u; column++) {
        const __flash uint8_t *a = &arduboyTiles[(uint16_t)arduboyTileNumber[roomCells[upper + column]] << 3];
        if (shift == 0u) {
            uint8_t i;
            for (i = 0; i < 8u; i++) {
                *out++ = a[i];
            }
        } else {
            uint8_t lower = (uint8_t)(upper + 16u + column);
            const __flash uint8_t *b = &arduboyTiles[(upper >= 0xF0u) ? 0u : (uint16_t)arduboyTileNumber[roomCells[lower]] << 3];
            uint8_t i;
            for (i = 0; i < 8u; i++) {
                *out++ = (uint8_t)(a[i] >> shift) | (uint8_t)(b[i] << (8u - shift));
            }
        }
    }
}

// Eight columns over the strip, at "y" lines below its top (-7 to 7).
static void drawColumns(int16_t x, int8_t y, const uint8_t *pixels, const uint8_t *mask)
{
    uint8_t i;
    for (i = 0; i < 8u; i++, x++) {
        uint8_t p = pixels[i];
        uint8_t m = mask[i];
        if ((uint16_t)x >= SCREEN_WIDTH) {
            continue;
        }
        if (y >= 0) {
            p <<= y;
            m <<= y;
        } else {
            p >>= -y;
            m >>= -y;
        }
        s_strip[x] = (uint8_t)(s_strip[x] & (uint8_t)~m) | p;
    }
}

static void drawSprite(const Sprite *sprite, uint8_t top)
{
    uint8_t hair = sprite->flip & NO_HAIR;
    int16_t y = placeOf(sprite->y) - (int16_t)top;
    const __flash uint8_t *in;
    uint8_t pixels[8];
    uint8_t mask[8];
    uint8_t i;

    if (y <= -8 || y >= 8) {
        return;
    }
    in = &arduboySprites[(uint16_t)sprite->picture << 4];
    for (i = 0; i < 8u; i++) {
        uint8_t from = (sprite->flip & SPRITE_FLIP_X) ? (uint8_t)(7u - i) : i;
        uint8_t p = in[from];
        uint8_t m = in[from + 8u];
        if (s_dimHair && hair != NO_HAIR) { // every other pixel of the hair
            p &= (uint8_t)~(arduboyHair[(hair >> 1) + from] & ((i & 1u) ? 0xAAu : 0x55u));
        }
        if (sprite->flip & SPRITE_FLIP_Y) {
            p = reverseBits(p);
            m = reverseBits(m);
        }
        pixels[i] = p;
        mask[i] = m;
    }
    drawColumns(placeOf(sprite->x), (int8_t)y, pixels, mask);
}

// Where a character is in arduboyLetters: space, + and -, 0 to 9 and :, then a to z.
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

static void drawLetter(uint16_t letter, uint8_t top)
{
    static const uint8_t solid[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0};
    int16_t y = (int16_t)((letter >> 12) << 3) - (int16_t)top;
    const __flash uint8_t *in = &arduboyLetters[letterNumber((uint8_t)(letter & 0x7Fu)) << 2];
    uint8_t pixels[8] = {0};
    uint8_t i;
    if (y <= -8 || y >= 8) {
        return;
    }
    for (i = 0; i < 4u; i++) {
        pixels[i] = in[i];
    }
    drawColumns((int16_t)((letter >> 5) & 0x7Cu), (int8_t)y, pixels, solid);
}

static void sendStrip(void)
{
    uint8_t i;
    if (s_shakeX > 0) {
        sendByte(0);
        for (i = 0; i < SCREEN_WIDTH - 1u; i++) {
            sendByte(s_strip[i]);
        }
    } else if (s_shakeX < 0) {
        for (i = 1; i < SCREEN_WIDTH; i++) {
            sendByte(s_strip[i]);
        }
        sendByte(0);
    } else {
        for (i = 0; i < SCREEN_WIDTH; i++) {
            sendByte(s_strip[i]);
        }
    }
}

static void drawScreen(void)
{
    bool inverted = (s_flash == FLASH_WHITE || s_flash == FLASH_PURPLE);
    uint8_t strip;

    if (inverted != s_inverted) {
        s_inverted = inverted;
        sendCommands(inverted ? invertedScreen : normalScreen, 1u);
    }
    sendCommands(wholeScreen, sizeof(wholeScreen));
    for (strip = 0; strip < STRIPS; strip++) {
        uint8_t top = (uint8_t)(s_cameraY + (strip << 3));
        uint8_t i;
        if (s_flash == FLASH_BLACK) {
            for (i = 0; i < SCREEN_WIDTH; i++) {
                s_strip[i] = 0;
            }
        } else {
            drawRoomStrip(top);
            for (i = 0; i < s_spriteCount; i++) {
                drawSprite(&s_sprites[i], top);
            }
            for (i = 0; i < s_letterCount; i++) {
                drawLetter(s_letters[i], top);
            }
        }
        sendStrip();
    }
}

// ---------------------------------------------------------------- the game's drawing

void console_beginSprites(void)
{
    s_spriteCount = 0;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    uint8_t picture = arduboySpriteIndex[sprite];
    uint8_t hair = NO_HAIR;
    Sprite *out;
    if (s_spriteCount == MAX_SPRITES || picture == NO_PICTURE) {
        return;
    }
    if (IS_PLAYER_SPRITE(sprite)) { // Madeline
        hair = (uint8_t)((sprite - 1u) << 4);
    } else if (sprite == SPRITE_HAIR_BIG || sprite == SPRITE_HAIR_SMALL) {
        hair = (uint8_t)((sprite - SPRITE_HAIR_BIG + 7u) << 4);
    }
    out = &s_sprites[s_spriteCount++];
    out->picture = picture;
    out->x = x;
    out->y = y;
    out->flip = flip | hair;
}

void console_endSprites(void)
{
    drawScreen();
}

void console_showRoom(bool title)
{
    if (title) {
        s_cameraY = CAMERA_TITLE;
    }
    s_letterCount = 0;
}

void console_updateCell(uint8_t cell)
{
    (void)cell;
}

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint16_t place = (uint16_t)row << 12 | (uint16_t)column << 7;
    uint8_t i;
    for (i = 0; i < s_letterCount; i++) {
        if ((s_letters[i] & 0xFF80u) == place) {
            break;
        }
    }
    if (character == 0u) {
        if (i < s_letterCount) {
            s_letters[i] = s_letters[--s_letterCount];
        }
        return;
    }
    if (i == s_letterCount) {
        if (s_letterCount == MAX_LETTERS) {
            return;
        }
        s_letterCount++;
    }
    s_letters[i] = place | character;
}

void console_setHairColour(uint8_t pico8Colour)
{
    s_dimHair = (pico8Colour == 12u); // blue: no dash left
}

void console_setTitleFlash(TitleFlash flash)
{
    s_flash = flash;
}

// ---------------------------------------------------------------- the rooms

typedef struct {
    const __flash uint8_t *in;
    uint8_t bits;
    uint8_t left;
} BitReader;

static uint8_t readBit(BitReader *reader)
{
    uint8_t bit;
    if (reader->left == 0u) {
        reader->bits = *reader->in++;
        reader->left = 8;
    }
    reader->left--;
    bit = reader->bits >> 7;
    reader->bits <<= 1;
    return bit;
}

static uint8_t readTile(BitReader *reader)
{
    uint16_t code = 0;
    uint16_t first = 0;
    uint8_t index = 0;
    const __flash uint8_t *count = arduboyCodeCounts;
    for (;;) {
        code |= readBit(reader);
        if (code - first < *count) {
            return arduboyCodeTiles[index + (uint8_t)(code - first)];
        }
        index += *count;
        first = (uint16_t)(first + *count) << 1;
        code <<= 1;
        count++;
    }
}

// From the "skip"th cell of a room on, "size" of them.
static void unpackRoom(uint8_t room, uint8_t skip, uint8_t *out, uint16_t size)
{
    uint8_t above[16] = {0};
    BitReader reader = {&arduboyRooms[arduboyRoomStarts[room]], 0, 0};
    uint8_t tile = 0;
    uint8_t cell = 0;
    for (;;) {
        uint8_t column = cell & 15u;
        if (column == 0u) {
            tile = above[0];
        }
        if (readBit(&reader)) {
            if (!readBit(&reader)) {
                tile = above[column];
            } else if (!readBit(&reader)) {
                tile = arduboyFollower[tile];
            } else {
                tile = readTile(&reader);
            }
        }
        above[column] = tile;
        if (cell >= skip) {
            *out++ = tile;
            if (--size == 0u) {
                return;
            }
        }
        cell++;
    }
}

static void unpackInfo(uint8_t room, uint8_t skip, uint8_t *out, uint16_t size)
{
    uint8_t info[ROOM_INFO_SIZE] = {0};
    const __flash uint8_t *in = arduboyRoomInfo;
    uint8_t i;
    for (i = 0; i < room; i++) {
        in += 2u + 2u * in[1];
    }
    info[0] = in[0] >> 4;
    info[1] = in[0] & 15u;
    info[2] = in[1];
    for (i = 0; i < in[1]; i++) {
        info[3u + 3u * i] = in[2u + 2u * i];
        info[4u + 3u * i] = in[3u + 2u * i] >> 4;
        info[5u + 3u * i] = in[3u + 2u * i] & 15u;
    }
    for (i = skip; i < ROOM_INFO_SIZE && size != 0u; i++, size--) {
        *out++ = info[i];
    }
}

void console_copyRoomData(void *destination, const void FAR_DATA *source, uint16_t size)
{
    uint16_t tilesAt = (uint16_t)((const __flash uint8_t *)source - roomTiles);
    uint16_t infoAt = (uint16_t)((const __flash uint8_t *)source - roomInfo);
    if (tilesAt < ROOM_TILES_SIZE) {
        unpackRoom((uint8_t)(tilesAt >> 8), (uint8_t)tilesAt, destination, size);
    } else if (infoAt < 32u * ROOM_INFO_SIZE) {
        unpackInfo((uint8_t)(infoAt / ROOM_INFO_SIZE), (uint8_t)(infoAt % ROOM_INFO_SIZE), destination, size);
    } else {
        const __flash uint8_t *in = source;
        uint8_t *out = destination;
        while (size != 0u) {
            *out++ = *in++;
            size--;
        }
    }
}

// ---------------------------------------------------------------- sound

// Each timer toggles its pin at 16 MHz / 8 / (count + 1): these counts, + 1, are
// for the lowest octave, C2 to B2, and halve with each octave above it.
static const __flash uint16_t octaveCounts[12] = {
    15289, 14431, 13621, 12856, 12135, 11454, 10811, 10204, 9631, 9091, 8581, 8099
};

static Voice s_voices[4]; // the three tones, and the noise
static uint16_t s_noiseCount;
static uint16_t s_random = 0xACE1u;

static uint16_t countFor(const Voice *voice)
{
    uint16_t count = octaveCounts[voice->pitch % 12u] >> (voice->pitch / 12u);
    if (voice->bend) {
        count -= count >> 6;
    }
    return count;
}

static void playOnFirst(const Voice *voice, bool noise)
{
    if (voice == 0) {
        TCCR3A = 0;
        TIMSK3 = 0;
        return;
    }
    TIMSK3 = 0; // the noise interrupt also changes these
    s_noiseCount = countFor(voice) >> 3;
    OCR3A = noise ? s_noiseCount : countFor(voice) - 1u;
    if (TCNT3 > OCR3A) { // or it would count on to 65535 first
        TCNT3 = 0;
    }
    TIMSK3 = noise ? (1u << OCIE3A) : 0u;
    TCCR3A = 1u << COM3A0; // toggle the pin
}

static void playOnSecond(const Voice *voice)
{
    if (voice == 0) {
        TIMSK1 = 0;
        return;
    }
    OCR1A = countFor(voice) - 1u;
    if (TCNT1 > OCR1A) {
        TCNT1 = 0;
    }
    TIMSK1 = 1u << OCIE1A;
}

ISR(TIMER1_COMPA_vect)
{
    PINC = 1u << SPEAKER_2; // toggles it
}

// Two pins for three voices and the noise: the second voice (which the
// sound effects use) always has one; the first, or else the noise, or else the
// third, has the other.
static void playVoices(void)
{
    const Voice *first = 0;
    const Voice *second = 0;
    bool noise = false;
    if (s_voices[0].volume != 0u) {
        first = &s_voices[0];
    } else if (s_voices[3].volume != 0u) {
        first = &s_voices[3];
        noise = true;
    } else if (s_voices[2].volume != 0u) {
        first = &s_voices[2];
    }
    if (s_voices[1].volume != 0u) {
        second = &s_voices[1];
    } else if (s_voices[2].volume != 0u && first != &s_voices[2]) {
        second = &s_voices[2];
    }
    playOnFirst(first, noise);
    playOnSecond(second);
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    s_voices[channel] = *voice;
    playVoices();
}

void console_setNoise(const Voice *voice)
{
    s_voices[3] = *voice;
    playVoices();
}

// The noise: the first pin, toggled after a different time each time.
ISR(TIMER3_COMPA_vect)
{
    s_random = (uint16_t)(s_random >> 1) ^ ((s_random & 1u) ? 0xB400u : 0u);
    OCR3A = s_noiseCount + (s_random & (s_noiseCount | 1u));
}

// ---------------------------------------------------------------- frames

// 120 times a second: every other one is a frame.
ISR(TIMER0_COMPA_vect)
{
    if (++s_halfFrames & 1u) {
        return;
    }
    GLOBAL_FrameCount++;
    sei(); // the noise goes on
    sound_update();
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
    // The buttons on port F are also the debugging port's, until that is turned off.
    MCUCR = 1u << JTD;
    MCUCR = 1u << JTD;
    PORTF |= BUTTON_UP | BUTTON_RIGHT | BUTTON_LEFT | BUTTON_DOWN;
    PORTE |= BUTTON_A;
    PORTB |= BUTTON_B;

    startScreen();

    DDRC |= (1u << SPEAKER_1) | (1u << SPEAKER_2);
    TCCR3B = (1u << WGM32) | (1u << CS31); // counting to OCR3A, at 2 MHz
    TCCR1B = (1u << WGM12) | (1u << CS11); // and to OCR1A

    TCCR0A = 1u << WGM01;                  // counting to OCR0A
    TCCR0B = (1u << CS02) | (1u << CS00);  // at 15625 Hz
    OCR0A = 129;
    TIMSK0 = 1u << OCIE0A;
    sei();
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t f = (uint8_t)~PINF;
    uint8_t input = 0;
    if (f & BUTTON_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (f & BUTTON_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (f & BUTTON_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (f & BUTTON_UP) input |= PORT_INPUT_UP_MASK;
    if (!(PINE & BUTTON_A)) input |= PORT_INPUT_B_MASK; // A jumps
    if (!(PINB & BUTTON_B)) input |= PORT_INPUT_Y_MASK; // B dashes
    if ((input & (PORT_INPUT_B_MASK | PORT_INPUT_Y_MASK)) == (PORT_INPUT_B_MASK | PORT_INPUT_Y_MASK)) {
        input |= PORT_INPUT_START_MASK; // both
    }
    return input;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    int16_t camera = player->objData.pos.y - (int16_t)(SCREEN_HEIGHT / 2u - 4u);
    if (camera < 0) camera = 0;
    if (camera > (int16_t)CAMERA_MAX || GLOBAL_MonumentTextDisplayed) camera = CAMERA_MAX; // the text is at the bottom
    s_cameraY = (uint8_t)camera;
    s_shakeX = SHAKE_OFFSET();
}
