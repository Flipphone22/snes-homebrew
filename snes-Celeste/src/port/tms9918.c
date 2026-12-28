// The TMS9918 video chip of the SG-1000, the ColecoVision and the MSX.
//
// Graphics II: each of the screen's cells has a tile of its own, and each
// line of a tile has two colours. The room is 16 x 16 cells in the middle.
// Madeline is four hardware sprites, one for each of her colours, as the
// chip shows only four on a line. Other sprites are drawn into the room's
// tiles: each picture makes the tiles they touch again, from the room and
// the sprites, and sends only those that changed to the chip.

#include <string.h>

#include "common.h"
#include "tms9918.h"

// Video memory: the patterns are at 0x0000, a third of the screen after another, 256 tiles each
#define NAMES 0x1800u
#define SPRITE_LIST 0x1B00u
#define COLOURS 0x2000u
#define SPRITE_PATTERNS 0x3800u
#define THIRD 0x0800u
#define WRITE 0x40u // in the high byte of an address, to write there

#define MODE_0 0x02u       // Graphics II
#define MODE_1 0xE2u       // 16 KB, screen on, frame interrupt, 16 x 16 sprites
#define MODE_1_BLANK 0xA2u // the same with the screen off
#define REGISTER 0x80u

#define COLUMNS 32u
#define ROWS 24u
#define ROOM_LEFT 8u // in cells
#define ROOM_TOP 4u
#define ROOM_SIZE 128u // in pixels
#define BLANK_TILE 255u // in each third, for the cells around the room
#define BLACK 1u
#define TEXT_COLOUR 0xF0u // white on see-through

#define END_OF_SPRITES 0xD0u
#define PLAYER_LAYERS 4u // the hair, then clothes, skin and white
#define LAYER_BYTES 32u  // four tiles each, as the sprites are 16 x 16
#define SMALL_FLAKE 16u  // the patterns of snow, after Madeline's
#define BIG_FLAKE 20u
#define WHITE 15u

#define NO_SPRITE 0xFFu
#define NOT_DRAWN 0xFFu // in tmsSpriteIndex
#define MAX_DRAWN 48u

extern const uint8_t tmsTiles[];      // eight lines, then their colours
extern const uint8_t tmsTileNumber[]; // for each PICO-8 tile
extern const uint8_t tmsLetters[];    // eight rows of four pixels, in the high bits
extern const uint8_t tmsSprites[];    // eight lines, then their colours
extern const uint8_t tmsSpriteIndex[];
extern const uint8_t tmsSpriteLines[]; // the first drawn line * 16 + how many
extern const uint8_t tmsPlayers[]; // eight lines of each layer, for each picture and flip
extern const uint8_t tmsForPico8[];

typedef struct {
    uint8_t sprite;
    uint8_t x;
    uint8_t y;
    uint8_t flip;
} Sprite;

typedef struct {
    uint8_t x;
    uint8_t y;
    bool big;
} HairCircle;

// The tiles that a picture's sprites are drawn into. (tms9918_draw.s knows
// where each part is.)
typedef struct {
    uint8_t count;
    uint8_t cells[MAX_DRAWN];
    uint8_t lines[MAX_DRAWN]; // a bit for each line with sprite pixels
    uint8_t tiles[MAX_DRAWN][16];
    uint8_t at[ROOM_CELLS]; // 1 + where each cell is in the lists, or 0
} Picture;

// A cell's tile as the room has it: its eight lines, then their colours.
void tms_makeBackground(uint8_t cell, uint8_t *tile);
void tms_sendTile(uint8_t cell, const uint8_t *tile, uint8_t lines);
void tms_upload(Picture *making, Picture *shown);
void tms_drawLines(Picture *picture, const uint8_t *lines, uint16_t place, uint8_t count);
bool tms_drawSnow(Picture *picture, uint16_t yx);
void tms_addToHair(uint8_t *tiles, const uint8_t *lines, uint16_t place);
uint16_t tms_addCircles(uint8_t *tiles, const HairCircle *circles, uint16_t yx, uint8_t count);
#define SNOW_BIG 0x80u // with x

static Picture s_pictures[2];
static Picture *s_making = &s_pictures[0];
static Picture *s_shown = &s_pictures[1];

static Sprite s_player;
static HairCircle s_circles[HAIR_DRAWN];
static uint8_t s_circleCount;
// Sprites: y, x, pattern and colour of each. Madeline's, then the snow's.
static uint8_t s_playerList[PLAYER_LAYERS * 4u];
static uint8_t s_flakeList[SNOW_COUNT * 4u + 1u];
static uint8_t s_flakeCount;
static uint8_t s_hairColour = 8u; // PICO-8's

uint8_t tms_text[ROOM_CELLS * 2u]; // the character in each half of each cell, or 0 (read by tms9918_draw.s too)

// ---------------------------------------------------------------- the chip

static void setWriteAddress(uint16_t address)
{
    machine_lockVideo();
    tmsControl = (uint8_t)address;
    tmsControl = (uint8_t)(address >> 8) | WRITE;
    machine_unlockVideo();
}

static void writeRegister(uint8_t number, uint8_t value)
{
    machine_lockVideo();
    tmsControl = value;
    tmsControl = REGISTER | number;
    machine_unlockVideo();
}

// While the screen is drawn, the chip takes a byte at most every 29
// cycles, which this loop leaves it.
static void send(const uint8_t *from, uint8_t count)
{
    while (count != 0u) {
        tmsData = *from++;
        count--;
    }
}

static void sendTo(uint16_t address, const uint8_t *from, uint8_t count)
{
    setWriteAddress(address);
    send(from, count);
}

// ---------------------------------------------------------------- start-up

void tms_init(void)
{
    static const uint8_t registers[8] = {
        MODE_0, MODE_1_BLANK, NAMES >> 10, 0xFF, 0x03, SPRITE_LIST >> 7, SPRITE_PATTERNS >> 11, BLACK,
    };
    static const uint8_t black[8] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
    static const uint8_t flakes[2][2] = {{0x80, 0x00}, {0xC0, 0xC0}};
    uint16_t i;
    uint8_t row;
    uint8_t column;

    for (row = 0; row < 8u; row++) {
        writeRegister(row, registers[row]);
    }
    setWriteAddress(0);
    for (i = 0; i < 0x4000u; i++) {
        tmsData = 0;
    }
    // The room's cells have tiles of their own, the rest the blank one.
    setWriteAddress(NAMES);
    for (row = 0; row < ROWS; row++) {
        for (column = 0; column < COLUMNS; column++) {
            bool inRoom = (uint8_t)(row - ROOM_TOP) < 16u && (uint8_t)(column - ROOM_LEFT) < 16u;
            tmsData = inRoom ? (uint8_t)(((row & 7u) << 4) | (uint8_t)(column - ROOM_LEFT)) : BLANK_TILE;
        }
    }
    for (row = 0; row < 3u; row++) {
        sendTo(COLOURS + row * THIRD + BLANK_TILE * 8u, black, sizeof(black));
    }
    sendTo(SPRITE_PATTERNS + SMALL_FLAKE * 8u, flakes[0], 2);
    sendTo(SPRITE_PATTERNS + BIG_FLAKE * 8u, flakes[1], 2);
    s_player.sprite = NO_SPRITE;
    row = END_OF_SPRITES;
    sendTo(SPRITE_LIST, &row, 1);
    writeRegister(1, MODE_1);
}

void console_waitFrame(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

// ---------------------------------------------------------------- the room

// The whole room is on the screen.
void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    (void)player;
}

// Text over a cell's tile, for tms_makeBackground.
void tms_addText(uint8_t cell, uint8_t *tile)
{
    const uint8_t *text = &tms_text[(uint16_t)cell << 1];
    uint8_t half;
    for (half = 0; half < 2u; half++) {
        const uint8_t *letter;
        uint8_t line;
        if (text[half] == 0u) {
            continue;
        }
        letter = &tmsLetters[(uint16_t)(text[half] - ' ') << 3];
        for (line = 0; line < 8u; line++) {
            tile[line] = half ? (uint8_t)((tile[line] & 0xF0u) | (letter[line] >> 4))
                              : (uint8_t)((tile[line] & 0x0Fu) | letter[line]);
            tile[8u + line] = TEXT_COLOUR;
        }
    }
}

// The chip has the room's tile there now, without the sprites of the
// picture shown. (Objects change tiles while the next one is made, which
// then still has the old tile there, until the picture after it.)
static void forget(uint8_t cell)
{
    Picture *picture = s_shown;
    uint8_t at = picture->at[cell];
    if (at != 0u) {
        picture->lines[at - 1u] = 0;
        picture->at[cell] = 0;
    }
}

static void forgetAll(void)
{
    uint8_t i;
    for (i = 0; i < 2u; i++) {
        Picture *picture = &s_pictures[i];
        while (picture->count != 0u) {
            picture->count--;
            picture->at[picture->cells[picture->count]] = 0;
        }
    }
}

static void showCell(uint8_t cell)
{
    uint8_t tile[16];
    machine_showGraphics();
    tms_makeBackground(cell, tile);
    machine_hideGraphics();
    tms_sendTile(cell, tile, 0xFF);
    forget(cell);
}

void console_updateCell(uint8_t cell)
{
    showCell(cell);
}

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint8_t cell = (uint8_t)(row << 4) | (column >> 1);
    tms_text[((uint16_t)cell << 1) | (column & 1u)] = character;
    showCell(cell);
}

void console_showRoom(bool title)
{
    uint8_t tile[16];
    uint8_t cell = 0;
    (void)title;

    forgetAll();
    memset(tms_text, 0, sizeof(tms_text));
    writeRegister(1, MODE_1_BLANK);
    machine_showGraphics();
    do {
        tms_makeBackground(cell, tile);
        tms_sendTile(cell, tile, 0xFF);
    } while (++cell != 0u);
    machine_hideGraphics();
    writeRegister(1, MODE_1);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    Picture *picture = s_making;
    while (picture->count != 0u) {
        picture->count--;
        picture->at[picture->cells[picture->count]] = 0;
    }
    s_player.sprite = NO_SPRITE;
    s_circleCount = 0;
    s_flakeCount = 0;
}

// In the rows of cells it is in, and the columns.
static void drawIntoRoom(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    uint8_t index = NOT_DRAWN;
    uint8_t first;

    if (flip & SPRITE_FLIP_X) {
        index = tmsSpriteIndex[(uint8_t)(sprite + SPRITE_COUNT)];
    }
    if (index == NOT_DRAWN) {
        index = tmsSpriteIndex[sprite];
    }
    if (index == NOT_DRAWN) {
        return;
    }
    first = tmsSpriteLines[index] >> 4;
    tms_drawLines(s_making, &tmsSprites[((uint16_t)index << 4) + first], (uint16_t)(uint8_t)(y + first) << 8 | x,
                  tmsSpriteLines[index] & 15u);
}

// Snow is shown with sprites, but on Madeline's lines, which have as many
// as the chip shows; there it is drawn into the room.
static void drawFlake(uint8_t sprite, uint8_t x, uint8_t y)
{
    bool onHerLines = (s_player.sprite != NO_SPRITE && (uint8_t)(y - s_player.y + 9u) < 17u);
    if (!onHerLines && x < ROOM_SIZE - 1u && y < ROOM_SIZE - 1u && s_flakeCount < SNOW_COUNT) {
        uint8_t *entry = &s_flakeList[s_flakeCount++ << 2];
        entry[0] = y + (uint8_t)(ROOM_TOP * 8u - 1u);
        entry[1] = x + (uint8_t)(ROOM_LEFT * 8u);
        entry[2] = (sprite == SPRITE_SNOW_BIG) ? BIG_FLAKE : SMALL_FLAKE;
        entry[3] = WHITE;
        return;
    }
    machine_showGraphics();
    if ((uint8_t)(x | y) >= ROOM_SIZE
        || !tms_drawSnow(s_making, (uint16_t)y << 8 | x | (sprite == SPRITE_SNOW_BIG ? SNOW_BIG : 0u))) {
        drawIntoRoom(sprite, x, y, 0);
    }
    machine_hideGraphics();
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    if (IS_PLAYER_SPRITE(sprite)) {
        s_player.sprite = sprite;
        s_player.x = x;
        s_player.y = y;
        s_player.flip = flip;
    } else if (sprite == SPRITE_HAIR_BIG || sprite == SPRITE_HAIR_SMALL) {
        if (s_circleCount < HAIR_DRAWN) {
            HairCircle *circle = &s_circles[s_circleCount++];
            circle->x = x;
            circle->y = y;
            circle->big = (sprite == SPRITE_HAIR_BIG);
        }
    } else if (sprite == SPRITE_SNOW_SMALL || sprite == SPRITE_SNOW_BIG) {
        drawFlake(sprite, x, y);
    } else {
        machine_showGraphics();
        drawIntoRoom(sprite, x, y, flip);
        machine_hideGraphics();
    }
}

// The pixels of a line of Madeline's that are in the room.
static uint8_t inRoom(int16_t left)
{
    if (left < 0) {
        return (uint8_t)(0xFFu >> (uint8_t)-left);
    }
    if (left > (int16_t)(ROOM_SIZE - 8u)) {
        return (uint8_t)(0xFFu << (uint8_t)(left - (ROOM_SIZE - 8u)));
    }
    return 0xFF;
}

// Her hair and the circles behind her, in a sprite placed to hold as many
// of them as fit, and her other colours in a sprite each. Returns how many
// bytes of the list they take.
static uint8_t showPlayer(void)
{
    static const uint8_t colours[PLAYER_LAYERS - 1u] = {3, 15, 7}; // PICO-8's
    uint8_t *list = s_playerList;
    uint16_t placed;
    uint8_t tiles[LAYER_BYTES];
    const uint8_t *layers;
    int8_t x = (int8_t)s_player.x;
    int8_t y = (int8_t)s_player.y;
    int8_t left = x;
    int8_t top = y;
    uint8_t mask = inRoom(x);
    uint8_t keepLeft;
    uint8_t keepRight;
    uint8_t i;
    uint8_t n;

    if (s_player.sprite == NO_SPRITE) {
        return 0;
    }
    layers = &tmsPlayers[(uint16_t)((uint8_t)((s_player.sprite - 1u) << 1) | (s_player.flip & SPRITE_FLIP_X)) << 5];

    for (n = 1; n < PLAYER_LAYERS; n++) {
        const uint8_t *from = layers + (uint8_t)(n << 3);
        if (mask == 0xFFu && (uint8_t)y <= ROOM_SIZE - 8u) {
            sendTo(SPRITE_PATTERNS + n * LAYER_BYTES, from, 8);
            continue;
        }
        for (i = 0; i < 8u; i++) {
            tiles[i] = ((uint8_t)(y + i) < ROOM_SIZE) ? (uint8_t)(from[i] & mask) : 0u;
        }
        sendTo(SPRITE_PATTERNS + n * LAYER_BYTES, tiles, 8);
    }

    memset(tiles, 0, sizeof(tiles));
    placed = tms_addCircles(tiles, s_circles, (uint16_t)(uint8_t)y << 8 | (uint8_t)x, s_circleCount);
    left = (int8_t)placed;
    top = (int8_t)(placed >> 8);
    tms_addToHair(tiles, layers, (uint16_t)(uint8_t)(y - top) << 8 | 8u << 4 | (uint8_t)(x - left));
    keepLeft = inRoom(left);
    keepRight = inRoom(left + 8);
    if ((keepLeft & keepRight) != 0xFFu || (uint8_t)top > ROOM_SIZE - 16u) {
        for (i = 0; i < 16u; i++) {
            if ((uint8_t)(top + i) < ROOM_SIZE) {
                tiles[i] &= keepLeft;
                tiles[16u + i] &= keepRight;
            } else {
                tiles[i] = 0;
                tiles[16u + i] = 0;
            }
        }
    }
    sendTo(SPRITE_PATTERNS, tiles, LAYER_BYTES);

    *list++ = (uint8_t)top + (uint8_t)(ROOM_TOP * 8u - 1u);
    *list++ = (uint8_t)left + (uint8_t)(ROOM_LEFT * 8u);
    *list++ = 0;
    *list++ = tmsForPico8[s_hairColour];
    for (n = 0; n < PLAYER_LAYERS - 1u; n++) {
        *list++ = (uint8_t)y + (uint8_t)(ROOM_TOP * 8u - 1u);
        *list++ = (uint8_t)x + (uint8_t)(ROOM_LEFT * 8u);
        *list++ = (uint8_t)((n + 1u) << 2);
        *list++ = tmsForPico8[colours[n]];
    }
    return sizeof(s_playerList);
}

void console_endSprites(void)
{
    Picture *shown = s_shown;
    Picture *making = s_making;

    uint8_t used;

    machine_showGraphics();
    tms_upload(making, shown);
    used = showPlayer();
    machine_hideGraphics();
    if (used != 0u) {
        sendTo(SPRITE_LIST, s_playerList, used);
    }
    s_flakeList[s_flakeCount << 2] = END_OF_SPRITES;
    sendTo(SPRITE_LIST + used, s_flakeList, (uint8_t)((s_flakeCount << 2) + 1u));
    s_shown = making;
    s_making = shown;
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    s_hairColour = pico8Colour;
}

void console_setTitleFlash(TitleFlash flash)
{
    uint8_t colour;
    machine_showGraphics();
    colour = tmsForPico8[TITLE_FLASH_COLOUR(flash)];
    machine_hideGraphics();
    writeRegister(7, colour);
}
