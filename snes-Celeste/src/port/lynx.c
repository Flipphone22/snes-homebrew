// Atari Lynx.
//
// There are no background tiles: a chip draws sprites into a picture in
// memory, and everything here is a sprite. Each picture is drawn from nothing
// while the one before it is shown.
//
// The room is 128 pixels tall and the screen 102, so the view follows the player.
// Only the cells that are not empty are drawn, a row at a time.

#include <lynx.h>

#include "clouds.h"
#include "common.h"
#include "pico8_sound.h"

#define SCREEN_HEIGHT 102u
#define SCREEN_LINE 80u // bytes
#define SCREEN_SIZE (SCREEN_HEIGHT * SCREEN_LINE)
#define ROOM_LEFT 16
#define ROOM_SIZE 128u
#define CAMERA_MAX (ROOM_SIZE - SCREEN_HEIGHT)
#define CAMERA_TITLE 12u

extern uint8_t __screens[]; // from lynx.ld

extern const uint8_t lynxBackground[];
extern const uint16_t lynxBackgroundOffsets[];
extern const uint8_t lynxSprites[];
extern const uint16_t lynxSpriteOffsets[];
extern const uint8_t lynxLetters[]; // characters 32 to 127
extern const uint16_t lynxLetterOffsets[];
extern const uint16_t lynxPalette[];
extern const uint8_t lynxHairPen;
extern bool GLOBAL_MonumentTextDisplayed;

// ---------------------------------------------------------------- hardware

#define REG8(address) (*(volatile uint8_t *)(address))
#define REG16(address) (*(volatile uint16_t *)(address))

// The sprite chip.
#define SPRITE_OFFSET_X REG16(0xFC04)
#define SPRITE_OFFSET_Y REG16(0xFC06)
#define SPRITE_SCREEN REG16(0xFC08)
#define SPRITE_LIST REG16(0xFC10)
#define SPRITE_CENTRE_X REG16(0xFC28)
#define SPRITE_CENTRE_Y REG16(0xFC2A)
#define SPRITE_INIT REG8(0xFC83)
#define SPRITE_BUS REG8(0xFC90)
#define SPRITE_START REG8(0xFC91)
#define SPRITE_SYSTEM REG8(0xFC92)
#define PAD REG8(0xFCB0)
#define SWITCHES REG8(0xFCB1)
#define CARTRIDGE REG8(0xFCB2)

// Timers, sound, cartridge address and screen.
#define LINE_TIMER_RELOAD REG8(0xFD00)
#define LINE_TIMER_CONTROL REG8(0xFD01)
#define FRAME_TIMER_RELOAD REG8(0xFD08)
#define FRAME_TIMER_CONTROL REG8(0xFD09)
#define INTERRUPT_CLEAR REG8(0xFD80)
#define CARTRIDGE_CLOCK REG8(0xFD87)
#define PORT_DATA REG8(0xFD8B)
#define SPRITE_DONE REG8(0xFD90)
#define PROCESSOR_SLEEP REG8(0xFD91)
#define SCREEN_CONTROL REG8(0xFD92)
#define SCREEN_BACKUP REG8(0xFD93)
#define SCREEN_ADDRESS REG16(0xFD94)
#define PALETTE_GREEN ((volatile uint8_t *)0xFDA0)
#define PALETTE_BLUE_RED ((volatile uint8_t *)0xFDB0)

// What the processor sees from 0xFC00 up: hardware, or the memory under it.
#define MEMORY_MAP REG8(0xFFF9)
#define SEE_HARDWARE 0x0Cu
#define INTERRUPT_VECTOR REG16(0xFFFE)

// A sprite as the chip reads it. Position is the last thing in the short kind.
typedef struct Sprite {
    uint8_t control;
    uint8_t parts;
    uint8_t collision;
    const struct Sprite *next;
    const uint8_t *picture;
    int16_t x;
    int16_t y;
} Sprite;

typedef struct {
    Sprite sprite;
    uint16_t width; // times 256
    uint16_t height;
} ScaledSprite;

// The sprite chip ends a list at a sprite in page zero, so none may go there.
#define NOT_PAGE_ZERO __attribute__((section(".noinit")))

typedef struct {
    ScaledSprite scaled;
    uint8_t pens[8]; // which colour each pen number of the pictures is
} FirstSprite;

typedef struct {
    Sprite sprite;
    uint8_t pens[8];
} PenSprite; // draws nothing, but sets the pens for the sprites after it

#define SOLID (BPP_4 | TYPE_BACKNONCOLL)
#define SEE_THROUGH (BPP_4 | TYPE_NONCOLL)
#define SAME_SIZE (RENONE | REUSEPAL)
#define NEW_SIZE (REHV | REUSEPAL)
#define NO_COLLISION 0x20u
#define ACTUAL_SIZE 0x100u

// ---------------------------------------------------------------- the picture

#define ROW_CELLS 16u
#define MAX_SPRITES 64u

// Pictures of a single pixel, to be drawn at any size: 3 is the offset to the next line.
#define ONE_PIXEL(colour) {3, 0x80u | ((colour) >> 1), (uint8_t)((colour) << 7), 0}

static uint8_t s_skyPixel[] = ONE_PIXEL(0);
static uint8_t s_cloudPixel[] = ONE_PIXEL(1);
static const uint8_t noPicture[] = {0};
static const uint8_t stripes[] = {10, 0xF8, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0};

static NOT_PAGE_ZERO FirstSprite s_sky; // loads the pens for all the others
static NOT_PAGE_ZERO PenSprite s_spritePens; // the same, but the hair pen is the colour of the hair
static NOT_PAGE_ZERO ScaledSprite s_clouds[CLOUD_COUNT];
static NOT_PAGE_ZERO ScaledSprite s_actualSize; // draws nothing, but the sprites after it are not scaled
#define ROWS (ROOM_SIZE / 8u)

// The cells of each row that are not empty, packed to the left. Made again
// when the row changes.
static const uint8_t *s_rowPictures[ROWS][ROW_CELLS];
static uint8_t s_rowX[ROWS][ROW_CELLS];
static uint8_t s_rowCells[ROWS];
static bool s_rowChanged[ROWS];
static NOT_PAGE_ZERO Sprite s_row[ROW_CELLS]; // the room is drawn a row at a time
static const void *s_overRoom; // text and sprites, drawn after the room
static NOT_PAGE_ZERO Sprite s_sprites[MAX_SPRITES];
static NOT_PAGE_ZERO ScaledSprite s_frame[2]; // left and right of the room

static uint8_t s_spriteCount;
static uint8_t s_framesToDraw = 2; // the strips beside the room, in pictures still to draw
static bool s_overFrame; // something is drawn over the strips this time
static uint8_t s_cameraY;
static int8_t s_shakeX;
static TitleFlash s_flash;
static uint8_t *s_drawing; // the picture that is not on the screen
static volatile uint8_t s_showNext; // which picture to show next: 1 or 2, 0 once it is on the screen

#define MAX_LETTERS 96u
static NOT_PAGE_ZERO Sprite s_letters[MAX_LETTERS]; // drawn before the other sprites
static uint8_t s_letterCount;

static void soundInit(void);

__attribute__((interrupt_norecurse)) static void onFrame(void)
{
    INTERRUPT_CLEAR = 0xFF;
    if (s_showNext != 0u) {
        SCREEN_ADDRESS = (uint16_t)(s_showNext == 1u ? __screens : __screens + SCREEN_SIZE);
        s_showNext = 0;
    }
    GLOBAL_FrameCount++;
    sound_update();
}

void console_waitFrame(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

static void drawSprites(const void *first, int16_t offsetX, int16_t offsetY)
{
    SPRITE_SCREEN = (uint16_t)s_drawing;
    SPRITE_OFFSET_X = (uint16_t)offsetX;
    SPRITE_OFFSET_Y = (uint16_t)offsetY;
    SPRITE_LIST = (uint16_t)first;
    SPRITE_DONE = 0;
    SPRITE_START = SPRITE_GO;
    do {
        PROCESSOR_SLEEP = 0; // until the sprites are done, or an interrupt
    } while (SPRITE_SYSTEM & SPRITEWORKING);
    SPRITE_DONE = 0;
}


// Only the part in the room is drawn.
static void moveClouds(void)
{
    uint8_t i;
    for (i = 0; i < CLOUD_COUNT; i++) {
        uint8_t left;
        uint8_t right;
        clouds_move(i, &left, &right);
        if (right == left) {
            right = left + 1u;
            s_clouds[i].sprite.picture = noPicture;
        } else {
            s_clouds[i].sprite.picture = s_cloudPixel;
        }
        s_clouds[i].sprite.x = left;
        s_clouds[i].width = (uint16_t)(right - left) << 8;
    }
}

static void packRow(uint8_t row)
{
    const uint8_t *tiles = &roomCells[row << 4];
    uint8_t count = 0;
    uint8_t column;
    for (column = 0; column < ROW_CELLS; column++) {
        uint8_t tile = tiles[column];
        if (tile != 0u) {
            s_rowPictures[row][count] = &lynxBackground[lynxBackgroundOffsets[tile]];
            s_rowX[row][count] = (uint8_t)(column << 3);
            count++;
        }
    }
    s_rowCells[row] = count;
}

// Only the rows that can be seen.
static void drawRoom(void)
{
    uint8_t top = s_cameraY >> 3;
    uint8_t bottom = (uint8_t)(s_cameraY + SCREEN_HEIGHT + 7u) >> 3;
    uint8_t row;
    if (bottom > ROWS) {
        bottom = ROWS;
    }
    for (row = top; row < bottom; row++) {
        uint8_t count;
        uint8_t i;
        if (s_rowChanged[row]) {
            s_rowChanged[row] = false;
            packRow(row);
        }
        count = s_rowCells[row];
        if (count == 0u) {
            continue;
        }
        for (i = 0; i < count; i++) {
            s_row[i].picture = s_rowPictures[row][i];
            s_row[i].x = s_rowX[row][i];
        }
        s_row[count - 1u].next = 0; // the end of this row
        drawSprites(&s_row[0], s_shakeX - ROOM_LEFT, (int16_t)s_cameraY - (int16_t)(row << 3));
        if (count != ROW_CELLS) {
            s_row[count - 1u].next = &s_row[count];
        }
    }
}

static void drawPicture(void)
{
    bool summit = GLOBAL_PlayerData.doubleDashUnlocked;
    s_skyPixel[1] = summit ? 0x81 : 0x80; // purple or black
    s_cloudPixel[1] = summit ? 0x87 : 0x80; // pink or dark blue
    s_cloudPixel[2] = summit ? 0x00 : 0x80;
    moveClouds();
    s_sky.scaled.sprite.y = s_cameraY;
    // When the screen shakes, one pixel wider than the room on both sides.
    s_sky.scaled.sprite.x = (s_shakeX != 0) ? -1 : 0;
    s_sky.scaled.width = (s_shakeX != 0) ? (ROOM_SIZE + 2u) << 8 : ROOM_SIZE << 8;
    drawSprites(&s_sky, s_shakeX - ROOM_LEFT, s_cameraY);
    drawRoom();
    if (s_overRoom != 0) {
        drawSprites(s_overRoom, s_shakeX - ROOM_LEFT, s_cameraY);
    }
    if (s_shakeX != 0 || s_overFrame) {
        s_framesToDraw = 2;
    }
    if (s_framesToDraw != 0u) { // otherwise this picture still has them
        drawSprites(&s_frame[0], 0, 0);
        s_framesToDraw--;
    }
    s_showNext = (s_drawing == __screens) ? 1u : 2u;
    s_drawing = (s_drawing == __screens) ? __screens + SCREEN_SIZE : __screens;
}

// ---------------------------------------------------------------- start-up

static void setColour(uint8_t number, uint16_t colour)
{
    PALETTE_GREEN[number] = (uint8_t)(colour >> 4) & 0x0Fu;
    PALETTE_BLUE_RED[number] = (uint8_t)((colour >> 4) & 0xF0u) | (uint8_t)(colour & 0x0Fu);
}

static const void *setSprite(Sprite *sprite, uint8_t control, const uint8_t *picture, const void *next)
{
    sprite->control = control;
    sprite->parts = SAME_SIZE;
    sprite->collision = NO_COLLISION;
    sprite->picture = picture;
    sprite->next = next;
    return sprite;
}

static const void *setScaled(ScaledSprite *item, uint8_t control, const uint8_t *picture,
                             uint16_t width, uint16_t height, const void *next)
{
    setSprite(&item->sprite, control, picture, next);
    item->sprite.parts = NEW_SIZE;
    item->width = width;
    item->height = height;
    return item;
}

static void setUpSprites(void)
{
    const void *next = 0;
    uint8_t i;

    for (i = 0; i < MAX_LETTERS; i++) {
        setSprite(&s_letters[i], SOLID, noPicture, 0);
    }
    next = setScaled(&s_frame[1], SOLID, stripes, ACTUAL_SIZE, SCREEN_HEIGHT << 8, 0);
    s_frame[1].sprite.x = ROOM_LEFT + (int16_t)ROOM_SIZE;
    setScaled(&s_frame[0], SOLID, stripes, ACTUAL_SIZE, SCREEN_HEIGHT << 8, next);

    for (i = 0; i < MAX_SPRITES; i++) {
        setSprite(&s_sprites[i], SEE_THROUGH, noPicture, (i == MAX_SPRITES - 1u) ? 0 : &s_sprites[i + 1u]);
    }
    next = 0;
    for (i = ROW_CELLS; i != 0u; i--) {
        next = setSprite(&s_row[i - 1u], SEE_THROUGH, noPicture, next);
        s_row[i - 1u].x = 0;
        s_row[i - 1u].y = 0;
    }
    for (i = 0; i < ROWS; i++) {
        s_rowChanged[i] = true;
    }
    next = setScaled(&s_actualSize, SEE_THROUGH, noPicture, ACTUAL_SIZE, ACTUAL_SIZE, 0);
    for (i = 0; i < CLOUD_COUNT; i++) {
        next = setScaled(&s_clouds[i], SOLID, s_cloudPixel, 1u << 8, 8u << 8, next); // moveClouds sets the width
        s_clouds[i].sprite.y = 8 + (uint8_t)(i * 24u);
    }
    clouds_reset();
    setScaled(&s_sky.scaled, SOLID, s_skyPixel, ROOM_SIZE << 8, SCREEN_HEIGHT << 8, next);
    s_sky.scaled.sprite.parts = REHV;
    setSprite(&s_spritePens.sprite, SEE_THROUGH, noPicture, 0);
    s_spritePens.sprite.parts = RENONE;
    for (i = 0; i < 8u; i++) {
        s_sky.pens[i] = (uint8_t)(i << 5) | (uint8_t)((i << 1) + 1u); // each pen its own colour
        s_spritePens.pens[i] = s_sky.pens[i];
    }
}

void console_init(void)
{
    uint8_t i;

    __asm__ volatile("sei");
    MEMORY_MAP = SEE_HARDWARE;
    SPRITE_BUS = 1;
    SPRITE_INIT = 0xF3;
    SPRITE_SYSTEM = NO_COLLIDE;
    SPRITE_CENTRE_X = 0x7F;
    SPRITE_CENTRE_Y = 0x7F;

    for (i = 0; i < 16u; i++) {
        setColour(i, lynxPalette[i]);
    }
    setUpSprites();
    console_setHairColour(8u);
    s_drawing = __screens;
    drawPicture();

    LINE_TIMER_RELOAD = 158; // 60 pictures a second
    LINE_TIMER_CONTROL = 0x18;
    FRAME_TIMER_RELOAD = 104;
    FRAME_TIMER_CONTROL = 0x9F; // counts lines, and interrupts
    SCREEN_BACKUP = 0x29;
    SCREEN_CONTROL = 0x0D;
    soundInit();
    INTERRUPT_VECTOR = (uint16_t)onFrame;
    INTERRUPT_CLEAR = 0xFF;
    __asm__ volatile("cli");
}

// ---------------------------------------------------------------- cartridge

#define CARTRIDGE_BLOCK 1024u
#define FIRST_ROOM_BLOCK 1u

// The number of the block goes in one bit at a time, highest first.
static void selectBlock(uint8_t block)
{
    uint8_t i;
    for (i = 0; i < 8u; i++) {
        PORT_DATA = (block & 0x80u) ? 0x0A : 0x08;
        CARTRIDGE_CLOCK = 3;
        CARTRIDGE_CLOCK = 2;
        block <<= 1;
    }
    PORT_DATA = 0x0B;
}

// The source is a place on the cartridge: see data_banks.h.
void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    uint8_t *out = destination;
    uint16_t place = (uint16_t)source;
    uint8_t block = FIRST_ROOM_BLOCK + (uint8_t)(place / CARTRIDGE_BLOCK);
    uint16_t skipped = place % CARTRIDGE_BLOCK;
    uint16_t left = CARTRIDGE_BLOCK - skipped;

    selectBlock(block);
    while (skipped != 0u) {
        (void)CARTRIDGE;
        skipped--;
    }
    while (size != 0u) {
        if (left == 0u) {
            block++;
            selectBlock(block);
            left = CARTRIDGE_BLOCK;
        }
        *out++ = CARTRIDGE;
        left--;
        size--;
    }
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t pad = PAD;
    uint8_t input = 0;
    if (pad & JOYPAD_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (pad & JOYPAD_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (pad & JOYPAD_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (pad & JOYPAD_UP) input |= PORT_INPUT_UP_MASK;
    if ((pad & BUTTON_OPTION1) || (SWITCHES & BUTTON_PAUSE)) input |= PORT_INPUT_START_MASK;
    if (pad & BUTTON_OUTER) input |= PORT_INPUT_B_MASK; // A jumps
    if (pad & BUTTON_INNER) input |= PORT_INPUT_Y_MASK; // B dashes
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

// ---------------------------------------------------------------- background

void console_updateCell(uint8_t cell)
{
    s_rowChanged[cell >> 4] = true;
}

void console_showRoom(bool title)
{
    uint8_t cell = 0;
    if (title) {
        s_cameraY = CAMERA_TITLE;
    }
    s_letterCount = 0;
    do {
        console_updateCell(cell);
        cell++;
    } while (cell != 0u);
}

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    int16_t x = (int16_t)(column << 2);
    int16_t y = (int16_t)(row << 3);
    Sprite *letter = s_letters;
    uint8_t i;
    for (i = 0; i < s_letterCount; i++) {
        if (letter->x == x && letter->y == y) {
            break;
        }
        letter++;
    }
    if (character == 0u) {
        if (i < s_letterCount) {
            s_letterCount--;
            *letter = s_letters[s_letterCount];
        }
        return;
    }
    if (i == MAX_LETTERS) {
        return;
    }
    if (i == s_letterCount) {
        s_letterCount++;
    }
    letter->picture = &lynxLetters[lynxLetterOffsets[(uint8_t)(character - ' ')]];
    letter->x = x;
    letter->y = y;
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    s_spriteCount = 0;
    s_overFrame = false;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    Sprite *item = &s_sprites[s_spriteCount];
    uint8_t control = SEE_THROUGH;
    int16_t left = (int8_t)x;
    int16_t top = (int8_t)y;
    if (s_spriteCount == MAX_SPRITES) {
        return;
    }
    if (left < 0 || left > (int16_t)(ROOM_SIZE - 8u)) {
        s_overFrame = true;
    }
    if (flip & SPRITE_FLIP_X) { // drawn from its other side
        control |= HFLIP;
        left += 7;
    }
    if (flip & SPRITE_FLIP_Y) {
        control |= VFLIP;
        top += 7;
    }
    item->control = control;
    item->picture = &lynxSprites[lynxSpriteOffsets[sprite]];
    item->x = left;
    item->y = top;
    s_spriteCount++;
}

// Text, then the other sprites, both over the room.
void console_endSprites(void)
{
    const void *next = (s_spriteCount == 0u) ? 0 : &s_sprites[0];
    uint8_t i;
    if (s_showNext != 0u) { // the last picture is not on the screen yet: no picture to draw on
        return;
    }
    if (s_spriteCount != 0u) {
        s_sprites[s_spriteCount - 1u].next = 0;
    }
    for (i = s_letterCount; i != 0u; i--) {
        s_letters[i - 1u].next = next;
        next = &s_letters[i - 1u];
    }
    s_overRoom = 0;
    if (next != 0) {
        s_spritePens.sprite.next = next;
        s_overRoom = &s_spritePens;
    }
    drawPicture();
    if (s_spriteCount != 0u && s_spriteCount != MAX_SPRITES) {
        s_sprites[s_spriteCount - 1u].next = &s_sprites[s_spriteCount];
    }
}

// ---------------------------------------------------------------- colours

// No other sprite or letter uses the hair's pen.
void console_setHairColour(uint8_t pico8Colour)
{
    uint8_t *pens = &s_spritePens.pens[lynxHairPen >> 1];
    if (lynxHairPen & 1u) {
        *pens = (uint8_t)(*pens & 0xF0u) | pico8Colour;
    } else {
        *pens = (uint8_t)(*pens & 0x0Fu) | (uint8_t)(pico8Colour << 4);
    }
}

void console_setTitleFlash(TitleFlash flash)
{
    uint8_t i;
    if (flash == s_flash) {
        return;
    }
    s_flash = flash;
    for (i = 2; i < 16u; i++) {
        setColour(i, lynxPalette[(flash == FLASH_OFF) ? i : TITLE_FLASH_COLOUR(flash)]);
    }
}

// ---------------------------------------------------------------- sound

typedef struct {
    int8_t volume;
    uint8_t feedback;
    int8_t output;
    uint8_t shifter;
    uint8_t reload;
    uint8_t control;
    uint8_t count;
    uint8_t other;
} SoundChannel;

#define SOUND_CHANNELS ((volatile SoundChannel *)0xFD20)
#define SOUND_STEREO REG8(0xFD50)
#define NOISE_CHANNEL 3u
#define FEEDBACK_SQUARE 0x01u
#define FEEDBACK_NOISE 0xE0u // with NOISE_CONTROL, the longest sequence there is
#define CHANNEL_RUNS 0x18u
#define NOISE_CONTROL 0x80u

// Half a wave of each note of the highest octave, in microseconds.
// Each octave down, the clock of the channel runs at half the speed.
static const uint8_t noteReloads[12] = {238, 225, 212, 200, 189, 178, 168, 159, 150, 141, 133, 126};

static const int8_t loudness[8] = {0, 14, 22, 30, 38, 46, 54, 62};

static void soundInit(void)
{
    uint8_t i;
    SOUND_STEREO = 0; // all channels to both ears
    for (i = 0; i <= NOISE_CHANNEL; i++) {
        volatile SoundChannel *channel = &SOUND_CHANNELS[i];
        channel->volume = 0;
        channel->control = 0;
        channel->output = 0;
        channel->shifter = 0;
        channel->other = 0;
        channel->feedback = (i == NOISE_CHANNEL) ? FEEDBACK_NOISE : FEEDBACK_SQUARE;
    }
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    volatile SoundChannel *out = &SOUND_CHANNELS[channel];
    uint8_t note = voice->pitch;
    uint8_t clock = 5; // 32 microseconds, for the lowest octave
    uint8_t reload;
    while (note >= 12u) {
        note -= 12u;
        clock--;
    }
    reload = noteReloads[note];
    if (voice->bend) {
        reload -= reload >> 6;
    }
    out->reload = reload;
    out->control = CHANNEL_RUNS | clock;
    out->volume = loudness[voice->volume];
}

void console_setNoise(const Voice *voice)
{
    volatile SoundChannel *out = &SOUND_CHANNELS[NOISE_CHANNEL];
    out->reload = (uint8_t)(255u - (uint8_t)(voice->pitch << 2)) >> 1;
    out->control = NOISE_CONTROL | CHANNEL_RUNS | 1u;
    out->volume = loudness[voice->volume] >> 1;
}
