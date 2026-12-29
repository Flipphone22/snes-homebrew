// Atari 7800.
//
// The graphics chip draws each line from lists of what is on it, one list for
// each zone of 8 lines. The room is 16 zones; each lists the runs of tiles in
// its row that share a palette, read from a map of characters (160A, three
// colours a run), then that row's text, then the sprites (160B, twelve colours).
// A sprite that crosses into the next zone is in both lists; the chip reads
// zeros for its lines that are not in a zone ("holey DMA").
//
// There are two sets of lists: one is shown while the other is made.

#include "clouds.h"
#include "common.h"
#include "pico8_sound.h"
#include "pokey.h"

extern const uint8_t a7800Tiles[];   // 0xF000, see a7800.ld
extern const uint8_t a7800Sprites[]; // 0xE000
extern const uint8_t a7800TileChar[];
extern const uint8_t a7800TilePalette[];
extern const uint8_t a7800LetterChar[];
extern const uint8_t a7800CloudChar;
extern const uint8_t a7800SpriteIndex[];
extern const uint8_t a7800SpriteLines[]; // first drawn line * 16 + last drawn line
extern const uint8_t a7800Colours[];     // three for each of the eight palettes
extern const uint8_t a7800Pico8Colours[];

// ---------------------------------------------------------------- hardware

#define REG8(address) (*(volatile uint8_t *)(address))

#define BUTTON_RIGHT REG8(0x08) // high while pressed
#define BUTTON_LEFT REG8(0x09)
#define BACKGROUND REG8(0x20)
#define COLOUR(palette, number) REG8(0x20 + ((palette) << 2) + (number))
#define LIST_LIST_HIGH REG8(0x2C)
#define LIST_LIST_LOW REG8(0x30)
#define CHARACTERS REG8(0x34)
#define MARIA_CONTROL REG8(0x3C)
#define MARIA_STATUS REG8(0x28)
#define IN_VBLANK 0x80u
#define JOYSTICKS REG8(0x280) // low while pressed
#define SWITCHES REG8(0x282)
#define SWITCH_DIRECTIONS REG8(0x283)
#define BANK_SELECT REG8(0x8000)

#define DRAW_160 0x40u // the chip reads its lists; characters one byte wide
#define JOYSTICK_RIGHT 0x80u
#define JOYSTICK_LEFT 0x40u
#define JOYSTICK_DOWN 0x20u
#define JOYSTICK_UP 0x10u
#define SWITCH_PAUSE 0x08u
#define SWITCH_TWO_BUTTONS 0x04u

#define ROOMS_BANK 0
#define CODE_BANK 2

// Kinds of list entry. All have five bytes: address low, kind, address high,
// palette and width, position.
#define ENTRY_DIRECT 0x40u   // 160A: four pixels a byte, colours 1 to 3 of one palette
#define ENTRY_INDIRECT 0x60u // the bytes are characters
#define ENTRY_160B 0xC0u     // two pixels a byte, each with its own palette
#define ENTRY_SIZE 5u
#define ENTRY_END_SIZE 2u
#define PALETTE_WIDTH(palette, width) (uint8_t)(((palette) << 5) | ((uint8_t)(32u - (width)) & 31u))

#define PAGE(address) (uint8_t)((uint16_t)(address) >> 8)
#define SPRITE_BYTES 4u
#define TEXT_PALETTE 3u
#define SPRITE_PALETTES 4u // 4 to 7
#define HAIR_PALETTE 6u
#define CLOUD_PALETTE 3u
#define CLOUD_COLOUR 2u

// ---------------------------------------------------------------- the lists

#define ROOM_LEFT 16u
#define ROOM_SIZE 128u
#define ZONES 16u
#define ROW_TILES 16u
#define ZONE_BYTES 88u

// The lines above and below the room, in zones of up to 16 lines; the
// interrupt comes at the end of the room.
#define TOP_ZONES 4u
#define BOTTOM_ZONES 4u
#define EXTRA_ZONES 4u // a PAL console draws 50 more lines
#define ALL_ZONES (TOP_ZONES + ZONES + BOTTOM_ZONES + EXTRA_ZONES)
#define ZONE_LINES(lines) (uint8_t)((lines) - 1u)
#define HOLEY 0x20u
#define INTERRUPT 0x80u
static const uint8_t topLines[TOP_ZONES] = {16, 16, 16, 9};
static const uint8_t bottomLines[BOTTOM_ZONES] = {16, 16, 16, 10};
static const uint8_t noEntries[ENTRY_END_SIZE] = {0, 0};

typedef struct {
    uint8_t zones[ZONES][ZONE_BYTES];
    uint8_t staticEnd[ZONES]; // where the sprites go
    uint8_t end[ZONES];
    uint8_t listList[ALL_ZONES * 3u];
    int8_t shakeX; // how far the room in these lists is moved
} Lists;

static Lists s_listsA __attribute__((section(".lists_a"))); // in the console's own RAM
static Lists s_listsB __attribute__((section(".lists_b")));
static uint8_t s_roomChars[ZONES][ROW_TILES * 2u];
static uint8_t s_textChars[ZONES][ROW_TILES * 2u];

static uint8_t s_changedRows[ZONES]; // one bit for each set of lists
static Lists *s_drawing;             // not shown
static uint8_t s_drawingBit;
static volatile uint8_t s_showNext;      // the bit of the lists to show, 0 once they are shown
static bool s_skipping;                  // this picture is left out
static int8_t s_shakeX;
static bool s_summit;

static const uint8_t cloudZones[CLOUD_COUNT] = {1, 4, 7, 10, 13};

static uint8_t s_hairColour = 8;
static TitleFlash s_flash;

volatile uint8_t a7800Bank; // what is at 0x8000

// ---------------------------------------------------------------- the frame interrupt

// Bank 2 may not be at 0x8000 when this comes, so it is in bank 3.
__attribute__((interrupt, section(".fixed"), noinline)) void a7800_frameInterrupt(void)
{
    uint8_t bank = a7800Bank;
    BANK_SELECT = CODE_BANK;
    if (s_showNext != 0) {
        const Lists *lists = (s_showNext == 1u) ? &s_listsA : &s_listsB;
        LIST_LIST_HIGH = (uint8_t)((uint16_t)lists->listList >> 8);
        LIST_LIST_LOW = (uint8_t)(uint16_t)lists->listList;
        s_showNext = 0;
    }
    GLOBAL_FrameCount++;
    sound_update();
    BANK_SELECT = bank;
}

void console_waitFrame(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

static uint8_t *addEntry(uint8_t *out, const void *address, uint8_t kind, uint8_t paletteWidth, uint8_t x)
{
    out[0] = (uint8_t)(uint16_t)address;
    out[1] = kind;
    out[2] = (uint8_t)((uint16_t)address >> 8);
    out[3] = paletteWidth;
    out[4] = x;
    return out + ENTRY_SIZE;
}

// The runs of tiles of one palette, then the text. Space for a cloud first.
static void makeRow(uint8_t row)
{
    uint8_t *zone = s_drawing->zones[row];
    uint8_t *out = zone + ENTRY_SIZE;
    const uint8_t *cells = &roomCells[row << 4];
    const uint8_t *text = s_textChars[row];
    uint8_t x = ROOM_LEFT + (uint8_t)s_shakeX;
    uint8_t column = 0;
    uint8_t first;
    uint8_t last;

    while (column < ROW_TILES) {
        uint8_t tile = cells[column];
        uint8_t start = column;
        uint8_t palette;
        if (tile == 0u) {
            column++;
            continue;
        }
        palette = a7800TilePalette[tile];
        do {
            column++;
        } while (column < ROW_TILES && cells[column] != 0u && a7800TilePalette[cells[column]] == palette);
        out = addEntry(out, &s_roomChars[row][start << 1], ENTRY_INDIRECT,
                       PALETTE_WIDTH(palette, (uint8_t)(column - start) << 1), (uint8_t)(x + (start << 3)));
    }

    for (first = 0; first < ROW_TILES * 2u && text[first] == 0u; first++) {
    }
    if (first != ROW_TILES * 2u) {
        for (last = ROW_TILES * 2u - 1u; text[last] == 0u; last--) {
        }
        out = addEntry(out, &text[first], ENTRY_INDIRECT, PALETTE_WIDTH(TEXT_PALETTE, (uint8_t)(last - first + 1u)),
                       (uint8_t)(x + (first << 2)));
    }
    s_drawing->staticEnd[row] = (uint8_t)(out - zone);
}

// Only the part in the room is drawn, four pixels at a time.
static void moveClouds(void)
{
    uint8_t i;
    for (i = 0; i < CLOUD_COUNT; i++) {
        uint8_t *entry = s_drawing->zones[cloudZones[i]];
        uint8_t left;
        uint8_t right;
        clouds_move(i, &left, &right);
        uint8_t *list = &s_drawing->listList[(TOP_ZONES + cloudZones[i]) * 3u + 1u];
        if (right - left < 4) {
            entry += ENTRY_SIZE; // the list starts after it
        } else {
            addEntry(entry, &a7800Tiles[a7800CloudChar], ENTRY_DIRECT,
                     PALETTE_WIDTH(CLOUD_PALETTE, (uint8_t)(right - left) >> 2), (uint8_t)(ROOM_LEFT + left));
        }
        list[0] = (uint8_t)((uint16_t)entry >> 8);
        list[1] = (uint8_t)(uint16_t)entry;
    }
}

// The blank lines above and below the room, and the room's zones without clouds.
static void makeListList(Lists *lists)
{
    uint8_t *out = lists->listList;
    uint8_t zone;

    for (zone = 0; zone < TOP_ZONES; zone++) {
        out[0] = ZONE_LINES(topLines[zone]);
        out[1] = (uint8_t)((uint16_t)noEntries >> 8);
        out[2] = (uint8_t)(uint16_t)noEntries;
        out += 3;
    }
    for (zone = 0; zone < ZONES; zone++) {
        const uint8_t *list = lists->zones[zone] + ENTRY_SIZE;
        out[0] = HOLEY | ZONE_LINES(8u);
        out[1] = (uint8_t)((uint16_t)list >> 8);
        out[2] = (uint8_t)(uint16_t)list;
        out += 3;
    }
    for (zone = 0; zone < BOTTOM_ZONES + EXTRA_ZONES; zone++) {
        out[0] = ((zone == 0u) ? INTERRUPT : 0u) | ZONE_LINES((zone < BOTTOM_ZONES) ? bottomLines[zone] : 16u);
        out[1] = (uint8_t)((uint16_t)noEntries >> 8);
        out[2] = (uint8_t)(uint16_t)noEntries;
        out += 3;
    }
}

static void showLists(void)
{
    uint8_t zone;
    for (zone = 0; zone < ZONES; zone++) {
        uint8_t *end = &s_drawing->zones[zone][s_drawing->end[zone]];
        end[0] = 0;
        end[1] = 0;
    }
    s_showNext = s_drawingBit;
    s_drawing = (s_drawing == &s_listsA) ? &s_listsB : &s_listsA;
    s_drawingBit ^= 3u;
}

// ---------------------------------------------------------------- start-up

static void setColours(void)
{
    bool summit = s_summit;
    uint8_t palette;
    uint8_t i;
    for (palette = 0; palette < 8u; palette++) {
        for (i = 0; i < 3u; i++) {
            uint8_t colour = a7800Colours[palette * 3u + i];
            if (s_flash != FLASH_OFF && !(palette == TEXT_PALETTE && i == 0u)) {
                colour = a7800Pico8Colours[TITLE_FLASH_COLOUR(s_flash)];
            }
            COLOUR(palette, i + 1u) = colour;
        }
    }
    if (s_flash == FLASH_OFF) {
        COLOUR(HAIR_PALETTE, 1u) = a7800Pico8Colours[s_hairColour];
        COLOUR(CLOUD_PALETTE, CLOUD_COLOUR) = a7800Pico8Colours[summit ? 14u : 1u];
    }
    BACKGROUND = a7800Pico8Colours[summit ? 2u : 0u];
}

void console_init(void)
{
    uint8_t i;
    a7800Bank = CODE_BANK;
    SWITCH_DIRECTIONS = SWITCH_TWO_BUTTONS;
    SWITCHES = 0; // both buttons of the joystick apart
    CHARACTERS = PAGE(a7800Tiles);
    setColours();
    pokey_init();
    clouds_reset();
    for (i = 0; i < ZONES; i++) {
        s_changedRows[i] = 3;
    }
    makeListList(&s_listsA);
    makeListList(&s_listsB);
    s_drawing = &s_listsA;
    s_drawingBit = 1;
    console_beginSprites();
    console_endSprites();
    LIST_LIST_HIGH = (uint8_t)((uint16_t)s_listsA.listList >> 8);
    LIST_LIST_LOW = (uint8_t)(uint16_t)s_listsA.listList;
    s_showNext = 0;
    while (MARIA_STATUS & IN_VBLANK) { // a whole vertical blank, so as not to start half way down
    }
    while (!(MARIA_STATUS & IN_VBLANK)) {
    }
    MARIA_CONTROL = DRAW_160;
}

// ---------------------------------------------------------------- cartridge

// The rooms are in bank 0, at the addresses they have there (see a7800.ld).
// Bank 2 is not at 0x8000 meanwhile, so this is in bank 3.
__attribute__((section(".fixed"), noinline)) void console_copyRoomData(void *destination, const void *source,
                                                                         uint16_t size)
{
    uint8_t *out = destination;
    const volatile uint8_t *in = source;
    a7800Bank = ROOMS_BANK;
    BANK_SELECT = ROOMS_BANK;
    while (size != 0u) {
        *out++ = *in++;
        size--;
    }
    a7800Bank = CODE_BANK;
    BANK_SELECT = CODE_BANK;
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t joysticks = (uint8_t)~JOYSTICKS;
    uint8_t input = 0;
    if (joysticks & JOYSTICK_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (joysticks & JOYSTICK_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (joysticks & JOYSTICK_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (joysticks & JOYSTICK_UP) input |= PORT_INPUT_UP_MASK;
    if ((SWITCHES & SWITCH_PAUSE) == 0u) input |= PORT_INPUT_START_MASK;
    if (BUTTON_LEFT & 0x80u) input |= PORT_INPUT_B_MASK; // jumps
    if (BUTTON_RIGHT & 0x80u) input |= PORT_INPUT_Y_MASK; // dashes
    return input;
}

// The whole room fits on the screen: only the shaking moves it.
void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    (void)player;
    s_shakeX = SHAKE_OFFSET();
}

// ---------------------------------------------------------------- background

void console_updateCell(uint8_t cell)
{
    uint8_t tile = roomCells[cell];
    uint8_t *chars = &s_roomChars[cell >> 4][(cell & 15u) << 1];
    chars[0] = a7800TileChar[tile];
    chars[1] = (uint8_t)(a7800TileChar[tile] + 1u);
    s_changedRows[cell >> 4] = 3;
}

void console_showRoom(bool title)
{
    uint8_t cell = 0;
    uint8_t row;
    (void)title;
    for (row = 0; row < ZONES; row++) {
        uint8_t column;
        for (column = 0; column < ROW_TILES * 2u; column++) {
            s_textChars[row][column] = 0;
        }
    }
    do {
        console_updateCell(cell);
        cell++;
    } while (cell != 0u);
}

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    if (column >= ROW_TILES * 2u || row >= ZONES) {
        return;
    }
    s_textChars[row][column] = (character == 0u) ? 0u : a7800LetterChar[(uint8_t)(character - ' ')];
    s_changedRows[row] = 3;
}

// ---------------------------------------------------------------- sprites

// Quicker than making the rows again.
static void shakeRows(void)
{
    uint8_t move = (uint8_t)(s_shakeX - s_drawing->shakeX);
    uint8_t row;
    s_drawing->shakeX = s_shakeX;
    for (row = 0; row < ZONES; row++) {
        uint8_t *zone = s_drawing->zones[row];
        uint8_t x;
        for (x = ENTRY_SIZE + 4u; x < s_drawing->staticEnd[row]; x += ENTRY_SIZE) {
            zone[x] += move;
        }
    }
}

void console_beginSprites(void)
{
    uint8_t row;
    s_skipping = (s_showNext != 0); // the other lists are not on the screen yet
    if (s_skipping) {
        return;
    }
    if (s_drawing->shakeX != s_shakeX) {
        shakeRows();
    }
    for (row = 0; row < ZONES; row++) {
        if (s_changedRows[row] & s_drawingBit) {
            s_changedRows[row] &= (uint8_t)~s_drawingBit;
            makeRow(row);
        }
        s_drawing->end[row] = s_drawing->staticEnd[row];
    }
}

static void addSprite(uint8_t zone, uint8_t picture, uint8_t page, uint8_t x)
{
    uint8_t end = s_drawing->end[zone];
    if (end > ZONE_BYTES - ENTRY_SIZE - ENTRY_END_SIZE) {
        return;
    }
    addEntry(&s_drawing->zones[zone][end], (const void *)(((uint16_t)page << 8) | picture), ENTRY_160B,
             PALETTE_WIDTH(SPRITE_PALETTES, SPRITE_BYTES), x);
    s_drawing->end[zone] = (uint8_t)(end + ENTRY_SIZE);
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    uint8_t picture = a7800SpriteIndex[sprite];
    uint8_t lines = a7800SpriteLines[sprite];
    int8_t top = (int8_t)y;
    uint8_t below = (uint8_t)top & 7u; // lines of the first zone above the sprite
    int8_t zone = (int8_t)(top >> 3);
    uint8_t screenX = (uint8_t)(ROOM_LEFT + (uint8_t)s_shakeX + x);

    if (s_skipping) {
        return;
    }
    if ((flip & SPRITE_FLIP_X) && a7800SpriteIndex[SPRITE_COUNT + sprite] != 0xFFu) {
        picture = a7800SpriteIndex[SPRITE_COUNT + sprite];
    }
    if (zone >= 0 && zone < (int8_t)ZONES && (lines >> 4) <= 7u - below) {
        addSprite((uint8_t)zone, picture, (uint8_t)(PAGE(a7800Sprites) + below), screenX);
    }
    zone++;
    if (below != 0u && zone >= 0 && zone < (int8_t)ZONES && (lines & 15u) >= 8u - below) {
        addSprite((uint8_t)zone, picture, (uint8_t)(PAGE(a7800Sprites) + below - 8u), screenX);
    }
}

void console_endSprites(void)
{
    if (s_skipping) {
        return;
    }
    moveClouds();
    if (s_summit != GLOBAL_PlayerData.doubleDashUnlocked) {
        s_summit = GLOBAL_PlayerData.doubleDashUnlocked;
        setColours();
    }
    showLists();
}

// ---------------------------------------------------------------- colours

void console_setHairColour(uint8_t pico8Colour)
{
    s_hairColour = pico8Colour;
    if (s_flash == FLASH_OFF) {
        COLOUR(HAIR_PALETTE, 1u) = a7800Pico8Colours[pico8Colour];
    }
}

void console_setTitleFlash(TitleFlash flash)
{
    s_flash = flash;
    setColours();
}
