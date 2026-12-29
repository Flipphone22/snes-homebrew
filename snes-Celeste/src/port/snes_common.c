// SNES, with common.c. Celeste Classic has its own, larger, snes.c instead.
//
// The room is shown at double size, 256 x 256, and scrolls up and down.
// Cloud strips drift behind it. The sound processor plays the sound by itself.

#include <string.h>

#include "common.h"

#define REG(address) (*(volatile uint8_t *)(address))
#define INIDISP REG(0x2100)
#define OBSEL REG(0x2101)
#define OAMADDL REG(0x2102)
#define OAMADDH REG(0x2103)
#define BGMODE REG(0x2105)
#define BG1SC REG(0x2107)
#define BG2SC REG(0x2108)
#define BG12NBA REG(0x210B)
#define BG1HOFS REG(0x210D)
#define BG1VOFS REG(0x210E)
#define BG2VOFS REG(0x2110)
#define VMAIN REG(0x2115)
#define VMADDL REG(0x2116)
#define VMADDH REG(0x2117)
#define CGADD REG(0x2121)
#define CGDATA REG(0x2122)
#define TM REG(0x212C)
#define APUIO0 REG(0x2140)
#define APUIO1 REG(0x2141)
#define APUIO2 REG(0x2142)
#define APUIO3 REG(0x2143)
#define WMDATA REG(0x2180)
#define WMADDL REG(0x2181)
#define WMADDM REG(0x2182)
#define WMADDH REG(0x2183)
#define NMITIMEN REG(0x4200)
#define MDMAEN REG(0x420B)
#define HDMAEN REG(0x420C)
#define HVBJOY REG(0x4212)
#define JOY1L REG(0x4218)
#define JOY1H REG(0x4219)

#define SCREEN_ON 0x0Fu
#define NMI_AND_JOYPAD 0x81u
#define JOYPAD_BUSY 0x01u

// Registers of the DMA channels, 0x10 apart. Copies use channel 0 and the clouds channel 1.
#define DMA_MODE REG(0x4300)
#define DMA_TARGET REG(0x4301)
#define DMA_ADDRESS (*(volatile uint16_t *)0x4302)
#define DMA_BANK REG(0x4304)
#define DMA_SIZE (*(volatile uint16_t *)0x4305)
#define HDMA_MODE REG(0x4310)
#define HDMA_TARGET REG(0x4311)
#define HDMA_ADDRESS (*(volatile uint16_t *)0x4312)
#define HDMA_BANK REG(0x4314)

#define TO_ONE_REGISTER 0x00u
#define TO_TWO_REGISTERS 0x01u
#define ONE_REGISTER_TWICE 0x02u
#define TARGET_OAM 0x04u
#define TARGET_BG2HOFS 0x0Fu
#define TARGET_VRAM 0x18u
#define TARGET_WRAM 0x80u

#define GRAPHICS_BANK 0xC1u // with the rooms
#define SOUND_DATA_BANK 0xC2u
#define MAP_BANK 0x7Eu

#define SCREEN_HEIGHT 224u
#define CAMERA_MAX 32u
#define CAMERA_TITLE 24u
#define MAP_COLUMNS 32u
#define MAP_SIZE 2048u // bytes
#define HARDWARE_SPRITES 128u
#define SPRITE_HIDDEN 240u // this far down, a sprite is under the screen

// Where the map is kept until it is copied to video memory: above what the processor sees at 0.
#define MAP_COPY 0x2000u

// Video memory, in 16-bit words. The map is at 0.
#define VRAM_CLOUD_MAP 0x0400u
#define VRAM_BACKGROUND 0x2000u
#define VRAM_FONT 0x4000u
#define VRAM_CLOUD_TILE 0x4FF0u
#define VRAM_SPRITES 0x6000u
#define TILE(address, palette) (((address) - VRAM_BACKGROUND) / 16u + ((palette) << 10))

#define PALETTE_ROOM 0u
#define PALETTE_TEXT 1u
#define PALETTE_CLOUDS 2u
#define PALETTE_SPRITES 8u
#define CLOUD_COLOUR 1u

#define SPRITE_IN_FRONT 0x30u
#define SPRITE_MIRROR_X 0x40u
#define SPRITE_MIRROR_Y 0x80u

#define CLOUD_COUNT 7u
#define CLOUD_HEIGHT 2u // in tiles
#define CLOUD_SPACING 4u

extern const uint8_t snesBackgroundTiles[]; // four tiles for each PICO-8 tile
extern const uint8_t snesSpriteTiles[];
extern const uint8_t snesFontTiles[];
extern const uint8_t snesTileIndex[];
extern const uint8_t snesSpriteIndex[];
extern const uint8_t snesFontIndex[];
extern const uint16_t snesPalette[];
extern const uint16_t snesBackgroundSize;
extern const uint16_t snesSpriteSize;
extern const uint16_t snesFontSize;
extern const uint8_t snesHairColour;
extern const uint8_t snesSound[]; // start address, size, then what to load from 0x0200

static uint8_t s_sprites[HARDWARE_SPRITES * 4u + HARDWARE_SPRITES / 4u];
static uint8_t s_spriteCount;
static uint8_t s_cameraY;
static int8_t s_shakeX;
static uint8_t s_hair = 8u;
static TitleFlash s_flash;
static bool s_summitSky;
static bool s_mapChanged;
static bool s_coloursChanged;

// How far each strip of the screen has its clouds moved: number of lines, then the scroll.
static uint8_t s_cloudScroll[CLOUD_COUNT * 6u + 1u];
static uint16_t s_cloudPosition[CLOUD_COUNT]; // quarters of a pixel
static const uint8_t cloudWidth[CLOUD_COUNT] = {8, 5, 9, 6, 4, 7, 5}; // in tiles
static const uint8_t cloudSpeed[CLOUD_COUNT] = {9, 14, 7, 12, 17, 10, 15};

static void soundInit(void);

// ---------------------------------------------------------------- copies

static void startCopy(uint8_t mode, uint8_t target, uint8_t bank, uint16_t address, uint16_t size)
{
    DMA_MODE = mode;
    DMA_TARGET = target;
    DMA_ADDRESS = address;
    DMA_BANK = bank;
    DMA_SIZE = size;
    MDMAEN = 1;
}

static void copyToRam(void *destination, uint8_t bank, const void *source, uint16_t size)
{
    WMADDL = (uint8_t)(uint16_t)destination;
    WMADDM = (uint8_t)((uint16_t)destination >> 8);
    WMADDH = 0;
    startCopy(TO_ONE_REGISTER, TARGET_WRAM, bank, (uint16_t)source, size);
}

static void setVramAddress(uint16_t address)
{
    VMADDL = (uint8_t)address;
    VMADDH = (uint8_t)(address >> 8);
}

static void copyToVram(uint16_t destination, uint8_t bank, uint16_t source, uint16_t size)
{
    setVramAddress(destination);
    startCopy(TO_TWO_REGISTERS, TARGET_VRAM, bank, source, size);
}

void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    // The clouds' HDMA must not run meanwhile: the two together can stop the oldest consoles.
    HDMAEN = 0; // until the next console_waitFrame
    copyToRam(destination, GRAPHICS_BANK, source, size);
}

// ---------------------------------------------------------------- start-up and frame

static void setColour(uint8_t entry, uint16_t colour)
{
    CGADD = entry;
    CGDATA = (uint8_t)colour;
    CGDATA = (uint8_t)(colour >> 8);
}

// All that can change. Colour 0 is the sky: black, then purple once the orb is found.
static void setColours(void)
{
    uint8_t i;
    for (i = 1; i < 16u; i++) {
        uint16_t colour = snesPalette[(s_flash == FLASH_OFF) ? i : TITLE_FLASH_COLOUR(s_flash)];
        setColour(PALETTE_ROOM * 16u + i, colour);
        setColour(PALETTE_TEXT * 16u + i, colour);
    }
#if OLD_SITE
    setColour(PALETTE_ROOM * 16u + COLOUR_DREAM_BLACK, snesPalette[0]);
#endif
    setColour(0, snesPalette[s_summitSky ? 2 : 0]);
    setColour(PALETTE_CLOUDS * 16u + CLOUD_COLOUR, snesPalette[s_summitSky ? 14 : 1]);
    setColour(PALETTE_SPRITES * 16u + snesHairColour, snesPalette[s_hair]);
    s_coloursChanged = false;
}

static void writeWords(uint16_t word, uint16_t count)
{
    while (count != 0u) {
        REG(0x2118) = (uint8_t)word;
        REG(0x2119) = (uint8_t)(word >> 8);
        count--;
    }
}

static void drawClouds(void)
{
    uint8_t i;
    setVramAddress(VRAM_CLOUD_TILE);
    writeWords(0x00FFu, 8u);
    writeWords(0, 8u);
    setVramAddress(VRAM_CLOUD_MAP);
    writeWords(TILE(VRAM_CLOUD_TILE + 16u, 0), MAP_SIZE / 2u); // an empty tile
    setVramAddress(VRAM_CLOUD_TILE + 16u);
    writeWords(0, 16u);
    for (i = 0; i < CLOUD_COUNT; i++) {
        uint16_t row = VRAM_CLOUD_MAP + (uint16_t)i * (CLOUD_SPACING * MAP_COLUMNS);
        uint8_t line;
        for (line = 0; line < CLOUD_HEIGHT; line++) {
            setVramAddress(row + (uint16_t)line * MAP_COLUMNS);
            writeWords(TILE(VRAM_CLOUD_TILE, PALETTE_CLOUDS), cloudWidth[i]);
        }
        s_cloudPosition[i] = i * 397u;
        s_cloudScroll[i * 6u] = CLOUD_HEIGHT * 8u;
        s_cloudScroll[i * 6u + 3u] = (CLOUD_SPACING - CLOUD_HEIGHT) * 8u;
    }
    HDMA_MODE = ONE_REGISTER_TWICE;
    HDMA_TARGET = TARGET_BG2HOFS;
    HDMA_ADDRESS = (uint16_t)s_cloudScroll;
    HDMA_BANK = 0;
}

static void scrollClouds(void)
{
    uint8_t i;
    for (i = 0; i < CLOUD_COUNT; i++) {
        uint16_t scroll;
        s_cloudPosition[i] += cloudSpeed[i];
        scroll = (uint16_t)-(s_cloudPosition[i] >> 2);
        s_cloudScroll[i * 6u + 1u] = (uint8_t)scroll;
        s_cloudScroll[i * 6u + 2u] = (uint8_t)(scroll >> 8);
    }
}

void console_init(void)
{
    uint8_t i;

    // Every video register starts unknown: all to 0, twice for those that take two bytes.
    for (i = 0x01u; i < 0x34u; i++) {
        REG(0x2100u + i) = 0;
        REG(0x2100u + i) = 0;
    }
    soundInit(); // while there is no interrupt

    VMAIN = 0x80u; // on to the next word after its upper byte
    BGMODE = 1u;
    OBSEL = 0x60u | (VRAM_SPRITES >> 13); // sprites of 16 x 16
    BG1SC = 0;
    BG2SC = VRAM_CLOUD_MAP >> 8;
    BG12NBA = (VRAM_BACKGROUND >> 12) | (VRAM_BACKGROUND >> 8);
    TM = 0x13u; // both backgrounds and the sprites
    BG2VOFS = 0xFFu; // the first line shown is line 1
    BG2VOFS = 0xFFu;

    copyToVram(VRAM_BACKGROUND, GRAPHICS_BANK, (uint16_t)snesBackgroundTiles, snesBackgroundSize);
    copyToVram(VRAM_FONT, GRAPHICS_BANK, (uint16_t)snesFontTiles, snesFontSize);
    copyToVram(VRAM_SPRITES, GRAPHICS_BANK, (uint16_t)snesSpriteTiles, snesSpriteSize);
    drawClouds();
    for (i = 0; i < 16u; i++) {
        setColour(PALETTE_SPRITES * 16u + i, snesPalette[i]);
    }
    setColours();
    console_beginSprites();
    console_endSprites();

    (void)REG(0x4210);
    NMITIMEN = NMI_AND_JOYPAD;
    // The first console_waitFrame shows the screen, with a map to show.
}

static void waitVblank(void)
{
    uint8_t frame = (uint8_t)GLOBAL_FrameCount;
    while ((uint8_t)GLOBAL_FrameCount == frame) {
    }
}

void console_waitFrame(void)
{
    uint16_t scroll = (uint16_t)-s_shakeX;

    waitVblank();
    OAMADDL = 0;
    OAMADDH = 0;
    startCopy(TO_ONE_REGISTER, TARGET_OAM, 0, (uint16_t)s_sprites, sizeof(s_sprites));
    if (s_mapChanged) {
        copyToVram(0, MAP_BANK, MAP_COPY, MAP_SIZE);
        s_mapChanged = false;
    }
    if (GLOBAL_PlayerData.doubleDashUnlocked != s_summitSky) {
        s_summitSky = !s_summitSky;
        s_coloursChanged = true;
    }
    if (s_coloursChanged) {
        setColours();
    }
    BG1HOFS = (uint8_t)scroll;
    BG1HOFS = (uint8_t)(scroll >> 8);
    scroll = (uint16_t)s_cameraY - 1u; // the first line shown is line 1
    BG1VOFS = (uint8_t)scroll;
    BG1VOFS = (uint8_t)(scroll >> 8);
    HDMAEN = 2;
    INIDISP = SCREEN_ON;
    scrollClouds();
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t high;
    uint8_t low;
    uint8_t input = 0;
    while (HVBJOY & JOYPAD_BUSY) {
    }
    high = JOY1H;
    low = JOY1L;
    if (high & 0x01u) input |= PORT_INPUT_RIGHT_MASK;
    if (high & 0x02u) input |= PORT_INPUT_LEFT_MASK;
    if (high & 0x04u) input |= PORT_INPUT_DOWN_MASK;
    if (high & 0x08u) input |= PORT_INPUT_UP_MASK;
    if (high & 0x10u) input |= PORT_INPUT_START_MASK;
    if (high & 0x20u) input |= PORT_INPUT_SELECT_MASK;
    if ((high & 0x80u) || (low & 0x80u)) input |= PORT_INPUT_B_MASK; // B and A jump
    if ((high & 0x40u) || (low & 0x40u)) input |= PORT_INPUT_Y_MASK; // Y and X dash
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

static uint16_t roomTile(uint8_t cell, uint8_t part)
{
    return TILE(VRAM_BACKGROUND, PALETTE_ROOM) + ((uint16_t)snesTileIndex[roomCells[cell]] << 2) + part;
}

static void startMapWrite(uint8_t column, uint8_t row)
{
    uint16_t address = MAP_COPY + (((uint16_t)row * MAP_COLUMNS + column) << 1);
    WMADDL = (uint8_t)address;
    WMADDM = (uint8_t)(address >> 8);
    WMADDH = 0;
    s_mapChanged = true;
}

static void writeMapTile(uint16_t tile)
{
    WMDATA = (uint8_t)tile;
    WMDATA = (uint8_t)(tile >> 8);
}

void console_updateCell(uint8_t cell)
{
    uint8_t column = (uint8_t)(cell & 15u) << 1;
    uint8_t row = (uint8_t)(cell >> 4) << 1;
    uint16_t tile = roomTile(cell, 0);
    startMapWrite(column, row);
    writeMapTile(tile);
    writeMapTile(tile + 1u);
    startMapWrite(column, row + 1u);
    writeMapTile(tile + 2u);
    writeMapTile(tile + 3u);
}

void console_showRoom(bool title)
{
    uint8_t cell = 0;
    if (title) {
        s_cameraY = CAMERA_TITLE;
    }
    do {
        console_updateCell(cell);
        cell++;
    } while (cell != 0u);
}

void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint16_t upper;
    uint16_t lower;
    if (character == 0u) {
        uint8_t cell = (uint8_t)(row << 4) | (uint8_t)(column >> 1);
        upper = roomTile(cell, column & 1u);
        lower = upper + 2u;
    } else {
        const uint8_t *index = &snesFontIndex[(uint8_t)((character - ' ') << 1)];
        upper = TILE(VRAM_FONT, PALETTE_TEXT) + index[0];
        lower = TILE(VRAM_FONT, PALETTE_TEXT) + index[1];
    }
    startMapWrite(column, (uint8_t)(row << 1));
    writeMapTile(upper);
    startMapWrite(column, (uint8_t)(row << 1) + 1u);
    writeMapTile(lower);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    s_spriteCount = 0;
    memset(&s_sprites[HARDWARE_SPRITES * 4u], 0, HARDWARE_SPRITES / 4u);
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    uint8_t *item = &s_sprites[(uint16_t)s_spriteCount << 2];
    int16_t screenX = ((int16_t)(int8_t)x << 1) + s_shakeX;
    int16_t screenY = ((int16_t)(int8_t)y << 1) - s_cameraY;
    uint16_t picture = snesSpriteIndex[sprite];
    uint8_t attributes = SPRITE_IN_FRONT;

    if (s_spriteCount == HARDWARE_SPRITES || screenY <= -16 || screenY >= (int16_t)SCREEN_HEIGHT) {
        return;
    }
    if (flip & SPRITE_FLIP_X) attributes |= SPRITE_MIRROR_X;
    if (flip & SPRITE_FLIP_Y) attributes |= SPRITE_MIRROR_Y;
    // Pictures are 2 x 2 tiles, eight side by side in rows of 16 tiles.
    picture = ((picture & 7u) << 1) | ((picture & 0x78u) << 2);
    item[0] = (uint8_t)screenX;
    item[1] = (uint8_t)screenY;
    item[2] = (uint8_t)picture;
    item[3] = attributes | (uint8_t)(picture >> 8);
    if (screenX < 0) {
        s_sprites[HARDWARE_SPRITES * 4u + (s_spriteCount >> 2)] |= (uint8_t)(1u << ((s_spriteCount & 3u) << 1));
    }
    s_spriteCount++;
}

void console_endSprites(void)
{
    uint8_t i;
    for (i = s_spriteCount; i < HARDWARE_SPRITES; i++) {
        s_sprites[((uint16_t)i << 2) + 1u] = SPRITE_HIDDEN;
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

// Commands of the program in spc700/main.c, which plays the PICO-8's music and effects.
#define COMMAND_EFFECT_A 0x01u
#define COMMAND_STOP_ALL 0x03u
#define COMMAND_MUSIC 0x06u
#define COMMAND_EFFECT_B 0x04u
#define SOUND_READY 0x99u
#define SOUND_LOAD_ADDRESS 0x0200u
#define SOUND_CHUNK 256u // bytes, copied to the RAM in turn

static bool s_soundReady;
static bool s_effectToggle;
static uint8_t s_stopNumber;

// Waits for the sound processor to answer, but not for ever.
static bool waitForAnswer(volatile uint8_t *port, uint8_t answer)
{
    uint16_t tries;
    for (tries = 0xFFFFu; tries != 0u; tries--) {
        if (*port == answer) {
            return true;
        }
    }
    return false;
}

// Sends the program and its sounds the way the processor's start-up ROM takes them.
static void soundInit(void)
{
    uint8_t *chunk = s_sprites; // not used yet
    const uint8_t *source = snesSound;
    uint16_t start;
    uint16_t left;
    uint16_t i;
    uint8_t number = 0;

    copyToRam(chunk, SOUND_DATA_BANK, source, 4u);
    start = chunk[0] | ((uint16_t)chunk[1] << 8);
    left = chunk[2] | ((uint16_t)chunk[3] << 8);
    source += 4u;

    if (!waitForAnswer(&APUIO0, 0xAAu) || !waitForAnswer(&APUIO1, 0xBBu)) {
        return;
    }
    APUIO2 = (uint8_t)SOUND_LOAD_ADDRESS;
    APUIO3 = (uint8_t)(SOUND_LOAD_ADDRESS >> 8);
    APUIO1 = 1u;
    APUIO0 = 0xCCu;
    if (!waitForAnswer(&APUIO0, 0xCCu)) {
        return;
    }
    while (left != 0u) {
        uint16_t size = (left < SOUND_CHUNK) ? left : SOUND_CHUNK;
        copyToRam(chunk, SOUND_DATA_BANK, source, size);
        for (i = 0; i < size; i++) {
            APUIO1 = chunk[i];
            APUIO0 = number;
            if (!waitForAnswer(&APUIO0, number)) {
                return;
            }
            number++;
        }
        source += size;
        left -= size;
    }
    APUIO2 = (uint8_t)start;
    APUIO3 = (uint8_t)(start >> 8);
    APUIO1 = 0;
    number++; // two more than the last byte's
    if (number == 0u) {
        number = 1u;
    }
    APUIO0 = number;
    s_soundReady = waitForAnswer(&APUIO3, SOUND_READY) || waitForAnswer(&APUIO3, SOUND_READY);
}

static void sendCommand(uint8_t command, uint8_t number)
{
    if (s_soundReady) {
        APUIO1 = command;
        APUIO0 = number;
        (void)waitForAnswer(&APUIO0, number);
    }
}

void port_audioPlayMusic(uint8_t pattern)
{
    sendCommand(COMMAND_MUSIC, pattern);
}

// The same command twice counts as one, so there are two for effects.
void port_audioPlaySfx(uint8_t sfxID)
{
    s_effectToggle = !s_effectToggle;
    sendCommand(s_effectToggle ? COMMAND_EFFECT_A : COMMAND_EFFECT_B, sfxID);
}

void port_audioStopAll(void)
{
    s_stopNumber++;
    sendCommand(COMMAND_STOP_ALL, s_stopNumber | 0x80u);
}

void port_audioUpdate(void)
{
}
