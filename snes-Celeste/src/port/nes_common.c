// NES, with common.c. Celeste Classic has its own, larger, nes.c instead.
//
// The room is shown at double size, 256 x 256, and scrolls up and down. The
// video chip can only be written to while it is not drawing: a whole room
// with the screen off, and anything else by the frame interrupt, from a list.
//
// The program is in two banks: see nes_mmc3.ld. The sound, the graphics and
// the rooms have a bank each.

#include "common.h"
#include "pico8_sound.h"

#define REG(address) (*(volatile uint8_t *)(address))
#define PPU_CONTROL REG(0x2000)
#define PPU_MASK REG(0x2001)
#define PPU_STATUS REG(0x2002)
#define PPU_SPRITE_ADDRESS REG(0x2003)
#define PPU_SCROLL REG(0x2005)
#define PPU_ADDRESS REG(0x2006)
#define PPU_DATA REG(0x2007)
#define SPRITE_COPY REG(0x4014)
#define SOUND_CHANNELS REG(0x4015)
#define JOYPAD REG(0x4016)
#define MAPPER_SELECT REG(0x8000)
#define MAPPER_BANK REG(0x8001)

#define CONTROL_SHOWN 0xA8u // frame interrupt, sprites of 8 x 16, from the second half of the tiles
#define CONTROL_LOWER 0x02u // from the second tile map
#define MASK_SHOWN 0x1Eu

#define PAD_A 0x80u
#define PAD_B 0x40u
#define PAD_SELECT 0x20u
#define PAD_START 0x10u
#define PAD_UP 0x08u
#define PAD_DOWN 0x04u
#define PAD_LEFT 0x02u
#define PAD_RIGHT 0x01u

#define PROGRAM_BANK 0u
#define SOUND_BANK_NUMBER 1u
#define GRAPHICS_BANK 2u
#define ROOMS_BANK 3u
#define FIXED __attribute__((section(".fixed"), noinline)) // there whichever bank is
#define GRAPHICS_CODE __attribute__((section(".bank2.code"), noinline)) // with the graphics it reads

#define SCREEN_HEIGHT 240u
#define CAMERA_MAX 24u // televisions hide a few lines at the top and at the bottom
#define CAMERA_TITLE 16u
#define UPPER_MAP 0x2000u // two tile maps, the lower with the rows from 30
#define LOWER_MAP 0x2800u
#define MAP_COLUMNS 32u
#define MAP_ROWS 30u
#define ATTRIBUTES 0x03C0u // in each map
#define ATTRIBUTE_COUNT 72u // 64 and, for the last row of cells, 8 of the lower map
#define PALETTES 0x3F00u
#define PALETTE_COLOURS 32u
#define SPRITE_COLOURS 16u

#define TILE_NONE 0xFFu
#define NO_SPRITE 0xFFu
#define ROOM_TILE_LIST 48u // how many tiles a room can have, four of the screen's each
#define TITLE_ROOM_NUMBER 31u

#define HARDWARE_SPRITES 64u
#define SPRITE_HIDDEN 0xFFu
#define SPRITE_MIRROR_X 0x40u
#define SPRITE_MIRROR_Y 0x80u
#define CHANGES_MAX 32u // what the interrupt has time for

// Made by python/generateConsoleAssets.py. The first four are in the graphics' bank.
extern const uint8_t nesBackgroundTiles[]; // 64 bytes for each
extern const uint8_t nesSpriteTiles[];
extern const uint8_t nesFontTiles[];
extern const uint8_t nesRoomTiles[]; // which tiles each room needs
extern const uint8_t nesTileIndex[];
extern const uint8_t nesTilePalette[];
extern const uint8_t nesSpriteLeft[]; // the 8 x 16 tile of each half
extern const uint8_t nesSpriteRight[];
extern const uint8_t nesSpritePalette[];
extern const uint8_t nesFontIndex[];
extern const uint8_t nesPalettes[]; // as the video chip has them
extern const uint8_t nesPico8Colours[];
extern const uint8_t nesHairEntry;
extern const uint8_t nesTextPalette;
extern const uint8_t nesFirstFontTile;
extern const uint16_t nesFontSize;
extern const uint16_t nesSpriteSize;

typedef struct {
    uint8_t y; // of the line above it
    uint8_t tile;
    uint8_t attributes;
    uint8_t x;
} HardwareSprite;

__attribute__((section(".sprites"))) static HardwareSprite s_sprites[HARDWARE_SPRITES];
static uint8_t s_spriteCount;

static volatile uint8_t s_bank = PROGRAM_BANK;
static volatile bool s_screenOff = true; // the program writes to the video chip, not the interrupt
static volatile bool s_frameReady; // sprites, scroll and colours
static volatile bool s_changesReady;
static bool s_coloursChanged;
static volatile bool s_coloursReady; // s_colours, for the interrupt

// Bytes for the video chip.
static uint8_t s_colours[PALETTE_COLOURS];
static uint8_t s_changeHigh[CHANGES_MAX];
static uint8_t s_changeLow[CHANGES_MAX];
static uint8_t s_changeValue[CHANGES_MAX];
static volatile uint8_t s_changeCount;

static uint8_t s_loadedTile[128]; // where each PICO-8 tile is in video memory
static uint8_t s_attributes[ATTRIBUTE_COUNT];
static uint8_t s_cameraY;
static int8_t s_shakeX;
static uint8_t s_hair = 8u;
static TitleFlash s_flash;

static inline __attribute__((always_inline)) void selectBank(uint8_t bank)
{
    s_bank = bank; // first, for the interrupt, which puts this bank back
    MAPPER_SELECT = 6;
    MAPPER_BANK = (uint8_t)(bank << 1);
    MAPPER_SELECT = 7;
    MAPPER_BANK = (uint8_t)(bank << 1) | 1u;
}

// ---------------------------------------------------------------- the frame interrupt

static inline __attribute__((always_inline)) void setPpuAddress(uint16_t address)
{
    PPU_ADDRESS = (uint8_t)(address >> 8);
    PPU_ADDRESS = (uint8_t)address;
}

// In advance: it takes longer than the interrupt has.
static void prepareColours(void)
{
    uint8_t i;
    for (i = 0; i < PALETTE_COLOURS; i++) {
        uint8_t colour = nesPalettes[i];
        if (i == nesHairEntry) {
            colour = nesPico8Colours[s_hair];
        } else if (s_flash != FLASH_OFF && i < SPRITE_COLOURS && (i & 3u) != 0u) {
            colour = nesPico8Colours[TITLE_FLASH_COLOUR(s_flash)];
        }
        s_colours[i] = colour;
    }
}

__attribute__((section(".fixed"))) static void sendColours(void)
{
    uint8_t i;
    setPpuAddress(PALETTES);
    for (i = 0; i < PALETTE_COLOURS; i++) {
        PPU_DATA = s_colours[i];
    }
}

__attribute__((section(".fixed"))) static void sendChanges(void)
{
    uint8_t count = s_changeCount;
    uint8_t i;
    for (i = 0; i < count; i++) {
        PPU_ADDRESS = s_changeHigh[i];
        PPU_ADDRESS = s_changeLow[i];
        PPU_DATA = s_changeValue[i];
    }
    s_changeCount = 0;
    s_changesReady = false;
}

// From the start-up file, which stops it coming again before it has finished.
__attribute__((interrupt_norecurse, section(".fixed"), noinline)) void nes_frameInterrupt(void)
{
    uint8_t bank = s_bank;
    GLOBAL_FrameCount++;
    if (!s_screenOff) {
        static uint8_t shownX;
        static uint8_t shownY;
        (void)PPU_STATUS;
        if (s_frameReady) {
            PPU_SPRITE_ADDRESS = 0;
            SPRITE_COPY = (uint8_t)((uint16_t)s_sprites >> 8);
            shownX = (uint8_t)-s_shakeX;
            shownY = s_cameraY;
        }
        // There is no time for both.
        if (s_coloursReady && !s_changesReady) {
            s_coloursReady = false;
            sendColours();
        } else if (s_changesReady) {
            sendChanges();
        }
        PPU_CONTROL = CONTROL_SHOWN;
        PPU_SCROLL = shownX;
        PPU_SCROLL = shownY;
        PPU_MASK = MASK_SHOWN;
        s_frameReady = false;
    }
    selectBank(SOUND_BANK_NUMBER);
    [[clang::noinline]] sound_update(); // stays in its bank
    selectBank(bank);
}

static void waitVblank(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

static void sendAndWait(void)
{
    if (s_changeCount != 0u) {
        s_changesReady = true;
        while (s_changesReady) {
        }
    }
}

void console_waitFrame(void)
{
    if (s_changeCount != 0u) {
        s_changesReady = true;
    }
    if (s_coloursChanged && !s_coloursReady) {
        s_coloursChanged = false;
        prepareColours();
        s_coloursReady = true;
    }
    s_frameReady = true;
    if (s_screenOff) {
        waitVblank(); // so that it comes back at the start of a frame
        s_screenOff = false;
    }
    while (s_frameReady || s_changesReady) {
    }
}

// Sent at the next frame, or at once if the screen is off.
static void writeVideo(uint16_t address, uint8_t value)
{
    uint8_t i;
    if (s_screenOff) {
        setPpuAddress(address);
        PPU_DATA = value;
        return;
    }
    if (s_changeCount == CHANGES_MAX) {
        sendAndWait();
    }
    i = s_changeCount;
    s_changeHigh[i] = (uint8_t)(address >> 8);
    s_changeLow[i] = (uint8_t)address;
    s_changeValue[i] = value;
    s_changeCount = i + 1u;
}

static void turnScreenOff(void)
{
    if (!s_screenOff) {
        sendAndWait();
        waitVblank();
        s_screenOff = true;
        PPU_MASK = 0;
    }
}

// ---------------------------------------------------------------- start-up

static void copyToVideo(uint16_t address, const uint8_t *source, uint16_t size)
{
    setPpuAddress(address);
    while (size != 0u) {
        PPU_DATA = *source++;
        size--;
    }
}

GRAPHICS_CODE static void loadCommonTiles(void)
{
    uint16_t i;
    copyToVideo((uint16_t)nesFirstFontTile << 4, nesFontTiles, nesFontSize);
    copyToVideo(0x1000u, nesSpriteTiles, nesSpriteSize);
    setPpuAddress(UPPER_MAP);
    for (i = 0; i < 0x1000u; i++) {
        PPU_DATA = 0;
    }
}

FIXED static void loadGraphics(void)
{
    selectBank(GRAPHICS_BANK);
    loadCommonTiles();
    selectBank(PROGRAM_BANK);
}

void console_init(void)
{
    loadGraphics();
    prepareColours();
    sendColours();
    console_beginSprites();
    console_endSprites();
    SOUND_CHANNELS = 0x0F;
    REG(0x4001) = 0x08; // the pitch does not slide by itself
    REG(0x4005) = 0x08;
    (void)PPU_STATUS;
    PPU_CONTROL = CONTROL_SHOWN; // starts the frame interrupt
}

FIXED void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    uint8_t *out = destination;
    const volatile uint8_t *in = source;
    selectBank(ROOMS_BANK);
    while (size != 0u) {
        *out++ = *in++;
        size--;
    }
    selectBank(PROGRAM_BANK);
}

// ---------------------------------------------------------------- input and camera

static uint8_t readPad(void)
{
    uint8_t pad = 0;
    uint8_t i;
    JOYPAD = 1;
    JOYPAD = 0;
    for (i = 0; i < 8u; i++) {
        pad = (uint8_t)(pad << 1) | ((JOYPAD & 3u) != 0u);
    }
    return pad;
}

uint8_t port_getInputs(void)
{
    uint8_t pad = readPad();
    uint8_t input = 0;
    if (pad & PAD_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (pad & PAD_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (pad & PAD_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (pad & PAD_UP) input |= PORT_INPUT_UP_MASK;
    if (pad & PAD_START) input |= PORT_INPUT_START_MASK;
    if (pad & PAD_SELECT) input |= PORT_INPUT_SELECT_MASK;
    if (pad & PAD_A) input |= PORT_INPUT_B_MASK; // A jumps
    if (pad & PAD_B) input |= PORT_INPUT_Y_MASK; // and B dashes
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

GRAPHICS_CODE static void loadRoomTiles(uint8_t room)
{
    const uint8_t *list = &nesRoomTiles[(uint16_t)room * ROOM_TILE_LIST];
    uint8_t i;
    for (i = 0; i < 128u; i++) {
        s_loadedTile[i] = 0; // the empty one, which is the first of every room
    }
    for (i = 0; i < ROOM_TILE_LIST && list[i] != TILE_NONE; i++) {
        uint8_t tile = list[i];
        s_loadedTile[tile] = (uint8_t)(i << 2);
        copyToVideo((uint16_t)i << 6, &nesBackgroundTiles[(uint16_t)nesTileIndex[tile] << 6], 64u);
    }
}

FIXED static void loadTilesFor(uint8_t room)
{
    selectBank(GRAPHICS_BANK);
    loadRoomTiles(room);
    selectBank(PROGRAM_BANK);
}

static uint16_t mapAddress(uint8_t column, uint8_t row)
{
    uint16_t map = UPPER_MAP;
    if (row >= MAP_ROWS) {
        map = LOWER_MAP;
        row -= MAP_ROWS;
    }
    return map + (uint16_t)row * MAP_COLUMNS + column;
}

// Each cell has a palette, in two bits of a byte for four cells.
static void setCellPalette(uint8_t cell, uint8_t palette)
{
    uint8_t row = cell >> 4;
    uint8_t column = cell & 15u;
    uint8_t index = (uint8_t)((row >> 1) << 3) + (column >> 1);
    uint8_t shift = (uint8_t)((column & 1u) << 1);
    uint8_t value;
    if (row == 15u) {
        index = 64u + (column >> 1); // the top of the lower map
    } else if (row & 1u) {
        shift += 4u;
    }
    value = (uint8_t)(s_attributes[index] & ~(3u << shift)) | (uint8_t)(palette << shift);
    if (value != s_attributes[index]) {
        s_attributes[index] = value;
        writeVideo((index < 64u) ? UPPER_MAP + ATTRIBUTES + index : LOWER_MAP + ATTRIBUTES - 64u + index, value);
    }
}

void console_updateCell(uint8_t cell)
{
    uint8_t tile = roomCells[cell];
    uint8_t number = s_loadedTile[tile];
    uint8_t column = (uint8_t)(cell & 15u) << 1;
    uint8_t row = (uint8_t)(cell >> 4) << 1;
    uint16_t address = mapAddress(column, row);
    writeVideo(address, number);
    writeVideo(address + 1u, number + 1u);
    writeVideo(address + MAP_COLUMNS, number + 2u);
    writeVideo(address + MAP_COLUMNS + 1u, number + 3u);
    setCellPalette(cell, nesTilePalette[tile]);
}

// The screen stays off until the next frame is shown.
void console_showRoom(bool title)
{
    uint8_t cell = 0;
    turnScreenOff();
    if (title) {
        s_cameraY = CAMERA_TITLE;
    }
    loadTilesFor(title ? TITLE_ROOM_NUMBER : (uint8_t)(GLOBAL_ActiveLevel.currentRoomID - 1u));
    do {
        console_updateCell(cell);
        cell++;
    } while (cell != 0u);
}

// A letter is half a cell wide, and turns the whole cell to the text's colours.
void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint8_t cell = (uint8_t)(row << 4) | (uint8_t)(column >> 1);
    uint16_t address = mapAddress(column, (uint8_t)(row << 1));
    uint8_t upper;
    uint8_t lower;
    if (character == 0u) {
        upper = s_loadedTile[roomCells[cell]] + (column & 1u);
        lower = upper + 2u;
        setCellPalette(cell, nesTilePalette[roomCells[cell]]);
    } else {
        const uint8_t *index = &nesFontIndex[(uint8_t)((character - ' ') << 1)];
        upper = nesFirstFontTile + index[0];
        lower = nesFirstFontTile + index[1];
        setCellPalette(cell, nesTextPalette);
    }
    writeVideo(address, upper);
    writeVideo(address + MAP_COLUMNS, lower);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    s_spriteCount = 0;
}

static void addSprite(uint8_t tile, int16_t x, uint8_t y, uint8_t attributes)
{
    HardwareSprite *sprite;
    if (tile == NO_SPRITE || s_spriteCount == HARDWARE_SPRITES || x < 0 || x > 255) {
        return;
    }
    sprite = &s_sprites[s_spriteCount++];
    sprite->y = y;
    sprite->tile = tile;
    sprite->attributes = attributes;
    sprite->x = (uint8_t)x;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    int16_t screenX = ((int16_t)(int8_t)x << 1) + s_shakeX;
    int16_t screenY = ((int16_t)(int8_t)y << 1) - s_cameraY - 1;
    uint8_t attributes = nesSpritePalette[sprite];
    uint8_t left = nesSpriteLeft[sprite];
    uint8_t right = nesSpriteRight[sprite];

    if (screenY < 0 || screenY >= (int16_t)SCREEN_HEIGHT - 1) {
        return; // the video chip has no place for those partly above the screen
    }
    if (flip & SPRITE_FLIP_Y) attributes |= SPRITE_MIRROR_Y;
    if (flip & SPRITE_FLIP_X) {
        uint8_t swapped = left;
        left = right;
        right = swapped;
        attributes |= SPRITE_MIRROR_X;
    }
    addSprite(left, screenX, (uint8_t)screenY, attributes);
    addSprite(right, screenX + 8, (uint8_t)screenY, attributes);
}

void console_endSprites(void)
{
    uint8_t i;
    for (i = s_spriteCount; i < HARDWARE_SPRITES; i++) {
        s_sprites[i].y = SPRITE_HIDDEN;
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

#define TRIANGLE_CHANNEL 2u

// The frequency is 1.79 MHz / (16 * (period + 1)), or half of that for the triangle.
static const uint16_t notePeriods[64] = {
    1709, 1613, 1523, 1437, 1356, 1280, 1208, 1140, 1076, 1016, 959, 905,
    854, 806, 761, 718, 678, 640, 604, 570, 538, 507, 479, 452,
    427, 403, 380, 359, 338, 319, 301, 284, 268, 253, 239, 225,
    213, 201, 189, 179, 169, 159, 150, 142, 134, 126, 119, 112,
    106, 100, 94, 89, 84, 79, 75, 70, 66, 63, 59, 56,
    52, 49, 47, 44
};

// Half, a quarter or an eighth of each wave high, for each PICO-8 instrument.
static const uint8_t waveDuty[8] = {0x80, 0x40, 0x40, 0x80, 0x40, 0x80, 0x80, 0x00};
static const uint8_t channelVolume[8] = {0, 2, 4, 5, 7, 9, 10, 12};

void console_setTone(uint8_t channel, const Voice *voice)
{
    static uint8_t shownHigh[TRIANGLE_CHANNEL];
    uint16_t period = notePeriods[voice->pitch];
    uint8_t offset = (uint8_t)(channel << 2);

    if (voice->bend) {
        period -= period >> 7;
    }
    if (channel == TRIANGLE_CHANNEL) { // which has only one volume
        if (voice->volume == 0u) {
            REG(0x4008) = 0x80;
            return;
        }
        period >>= 1;
        REG(0x4008) = 0xFF;
        REG(0x400A) = (uint8_t)period;
        REG(0x400B) = (uint8_t)(period >> 8);
        return;
    }
    REG(0x4000 + offset) = waveDuty[voice->wave] | 0x30u | channelVolume[voice->volume];
    if (voice->volume == 0u) {
        return;
    }
    REG(0x4002 + offset) = (uint8_t)period;
    // This starts the wave again, with a click, so only when it is needed.
    if (shownHigh[channel] != (uint8_t)(period >> 8) + 1u) {
        shownHigh[channel] = (uint8_t)(period >> 8) + 1u;
        REG(0x4003 + offset) = (uint8_t)(period >> 8);
    }
}

void console_setNoise(const Voice *voice)
{
    uint8_t period = (voice->pitch < 60u) ? (uint8_t)(14u - (voice->pitch >> 2)) : 0u;
    REG(0x400C) = 0x30u | channelVolume[voice->volume];
    REG(0x400E) = (period > 14u) ? 0u : period;
    REG(0x400F) = 0;
}
