// Neo Geo, cartridge systems.
//
// The room is shown at double size, 256 x 256, in the middle of the 320 x 224
// screen, and scrolls up and down. The console only has sprites and a text
// layer, so the room is 16 sprites side by side, each 16 tiles high.
// The sound is played by the Z80: see neogeo_sound.c.

#include <ngdevkit/neogeo.h>
#include <string.h>

#include "common.h"
#include "neogeo_commands.h"

#define SCREEN_HEIGHT 224
#define CAMERA_MAX 32
#define ROOM_LEFT 32 // where the room starts on the screen
#define BORDER_COLUMNS 4u

// What the BIOS is told that the game is doing.
#define USER_MODE_TITLE 1u
#define USER_MODE_GAME 2u

#define PAL_TEXT 0u
#define PAL_ROOM 1u
#define PAL_SPRITES 2u
#define PAL_CLOUDS 3u
#define PALETTE(n) (MMAP_PALBANK1 + (n) * 16u)
#define BACKDROP (MMAP_PALBANK1 + 0xFFFu)
#define COLOUR_REFERENCE 0x8000u // what the first colour of all has to be

// Sprite tiles keep their PICO-8 numbers.
#define FIRST_TILE 256u
#define SOLID_TILE (FIRST_TILE + SPRITE_COUNT)
#define BORDER_TEXT_TILE 256u
#define FONT_TILES (BORDER_TEXT_TILE + 1u)

// Hardware sprites: the later ones are in front.
#define CLOUD_SPRITES 1u
#define ROOM_SPRITES 64u
#define OBJECT_SPRITES 96u
#define OBJECT_SPRITE_COUNT 96u
#define SPRITE_TOTAL 381u

#define ROOM_COLUMNS 16u
#define CLOUD_COUNT 7u
#define CLOUD_SPACING 32
#define CLOUD_WRAP 384u

#define TEXT_ROWS 32u
#define TEXT_FIRST_ROW 2u // the two above are off the screen
#define TEXT_FIRST_COLUMN 4u

extern const uint8_t neogeoFontIndex[];
extern const uint16_t neogeoPalette[];
extern const uint8_t neogeoHairColour;

typedef struct {
    uint16_t tile;
    uint16_t attributes;
    int16_t x;
    int16_t y;
} HardwareSprite;

static HardwareSprite s_sprites[OBJECT_SPRITE_COUNT];
static uint16_t s_spriteCount;
static int16_t s_cameraY;
static int16_t s_shakeX;
static uint8_t s_hair = 8u;
static TitleFlash s_flash;
static bool s_coloursChanged;
static uint16_t s_cloudPosition[CLOUD_COUNT]; // quarters of a pixel
static bool s_summitSky;

static const uint8_t cloudWidth[CLOUD_COUNT] = {4, 3, 5, 3, 2, 4, 3}; // in tiles
static const uint8_t cloudSpeed[CLOUD_COUNT] = {9, 14, 7, 12, 17, 10, 15};

// ---------------------------------------------------------------- video memory

static void setVramAddress(uint16_t address, uint16_t step)
{
    *REG_VRAMMOD = step;
    *REG_VRAMADDR = address;
}

static void writeVram(uint16_t value)
{
    *REG_VRAMRW = value;
    __asm__ volatile("nop"); // the chip needs 12 cycles between writes
}

static uint16_t verticalPosition(int16_t y, uint16_t height)
{
    return (uint16_t)((496 - y) << 7) | height;
}

static uint16_t horizontalPosition(int16_t x)
{
    return (uint16_t)(x << 7);
}

// ---------------------------------------------------------------- start-up

void rom_callback_VBlank(void)
{
    GLOBAL_FrameCount++;
}

static void setPalette(uint16_t palette)
{
    uint16_t i;
    for (i = 1; i < 16u; i++) {
        PALETTE(palette)[i] = neogeoPalette[i];
    }
}

// The hair, and the title's flash. Not while the picture is drawn, where it would show as dots.
static void setColours(void)
{
    uint16_t i;
    for (i = 1; i < 15u; i++) {
        uint16_t colour = neogeoPalette[(s_flash == FLASH_OFF) ? i : TITLE_FLASH_COLOUR(s_flash)];
        PALETTE(PAL_ROOM)[i] = colour;
        PALETTE(PAL_TEXT)[i] = colour;
    }
    PALETTE(PAL_SPRITES)[neogeoHairColour] = neogeoPalette[s_hair];
    s_coloursChanged = false;
}

// Dark blue clouds on black, then pink ones on purple once the orb is found.
static void setSky(bool summit)
{
    *BACKDROP = neogeoPalette[summit ? 2 : 0];
    PALETTE(PAL_CLOUDS)[1] = neogeoPalette[summit ? 14 : 1];
    s_summitSky = summit;
}

static void clearScreen(void)
{
    uint16_t i;
    setVramAddress(ADDR_SCB2, 1);
    for (i = 0; i < SPRITE_TOTAL; i++) {
        writeVram(0x0FFFu); // full size
    }
    setVramAddress(ADDR_SCB3, 1);
    for (i = 0; i < SPRITE_TOTAL; i++) {
        writeVram(0);
    }
    setVramAddress(ADDR_FIXMAP, 1);
    for (i = 0; i < 40u * TEXT_ROWS; i++) {
        uint16_t column = i / TEXT_ROWS;
        bool border = column < BORDER_COLUMNS || column >= 40u - BORDER_COLUMNS;
        writeVram(border ? BORDER_TEXT_TILE : 0xFFu);
    }
}

static void createRoomSprites(void)
{
    uint16_t i;
    for (i = 0; i < ROOM_COLUMNS; i++) {
        setVramAddress(ADDR_SCB4 + ROOM_SPRITES + i, 1);
        writeVram(horizontalPosition(ROOM_LEFT + (int16_t)i * 16));
    }
}

static uint16_t firstCloudSprite(uint16_t cloud)
{
    return CLOUD_SPRITES + cloud * 8u;
}

static void createClouds(void)
{
    uint16_t cloud;
    uint16_t i;
    for (cloud = 0; cloud < CLOUD_COUNT; cloud++) {
        s_cloudPosition[cloud] = cloud * 397u;
        for (i = 0; i < cloudWidth[cloud]; i++) {
            uint16_t sprite = firstCloudSprite(cloud) + i;
            setVramAddress(ADDR_SCB1 + sprite * 64u, 1);
            writeVram(SOLID_TILE);
            writeVram(PAL_CLOUDS << 8);
            setVramAddress(ADDR_SCB3 + sprite, 1);
            writeVram(verticalPosition((int16_t)cloud * CLOUD_SPACING, 1));
        }
    }
}

void console_init(void)
{
    *REG_PALBANK1 = 0;
    *REG_NOSHADOW = 0;
    clearScreen();
    setPalette(PAL_TEXT);
    PALETTE(PAL_TEXT)[0] = COLOUR_REFERENCE;
    PALETTE(PAL_TEXT)[15] = neogeoPalette[0];
    setPalette(PAL_ROOM);
#if OLD_SITE
    PALETTE(PAL_ROOM)[COLOUR_DREAM_BLACK] = neogeoPalette[0];
#endif
    setPalette(PAL_SPRITES);
    setColours();
    setSky(false);
    createRoomSprites();
    createClouds();
}

// ---------------------------------------------------------------- every frame

static void moveClouds(void)
{
    uint16_t cloud;
    uint16_t i;
    for (cloud = 0; cloud < CLOUD_COUNT; cloud++) {
        int16_t x;
        s_cloudPosition[cloud] += cloudSpeed[cloud];
        if (s_cloudPosition[cloud] >= CLOUD_WRAP * 4u) {
            s_cloudPosition[cloud] -= CLOUD_WRAP * 4u;
        }
        x = (int16_t)(s_cloudPosition[cloud] >> 2) - 64;
        setVramAddress(ADDR_SCB4 + firstCloudSprite(cloud), 1);
        for (i = 0; i < cloudWidth[cloud]; i++) {
            writeVram(horizontalPosition(x));
            x += 16;
        }
    }
}

static void moveRoom(void)
{
    static int16_t shownShake = 0;
    uint16_t position = verticalPosition(-s_cameraY, 16);
    uint16_t i;
    setVramAddress(ADDR_SCB3 + ROOM_SPRITES, 1);
    for (i = 0; i < ROOM_COLUMNS; i++) {
        writeVram(position);
    }
    if (s_shakeX != shownShake) {
        shownShake = s_shakeX;
        setVramAddress(ADDR_SCB4 + ROOM_SPRITES, 1);
        for (i = 0; i < ROOM_COLUMNS; i++) {
            writeVram(horizontalPosition(ROOM_LEFT + s_shakeX + (int16_t)i * 16));
        }
    }
}

static void showSprites(void)
{
    static uint16_t lastCount = 0;
    uint16_t i;
    for (i = 0; i < s_spriteCount; i++) {
        const HardwareSprite *item = &s_sprites[i];
        // The first sprite of the game is in front of the later ones.
        uint16_t sprite = OBJECT_SPRITES + OBJECT_SPRITE_COUNT - 1u - i;
        setVramAddress(ADDR_SCB1 + sprite * 64u, 1);
        writeVram(item->tile);
        writeVram(item->attributes);
        setVramAddress(ADDR_SCB3 + sprite, ADDR_SCB4 - ADDR_SCB3);
        writeVram(verticalPosition(item->y, 1));
        writeVram(horizontalPosition(item->x));
    }
    for (; i < lastCount; i++) {
        setVramAddress(ADDR_SCB3 + OBJECT_SPRITES + OBJECT_SPRITE_COUNT - 1u - i, 1);
        writeVram(0);
    }
    lastCount = s_spriteCount;
}

void console_waitFrame(void)
{
    uint16_t frame = GLOBAL_FrameCount;
    while (GLOBAL_FrameCount == frame) {
    }
    if (s_coloursChanged) {
        setColours();
    }
    showSprites();
    moveRoom();
    moveClouds();
    if (GLOBAL_PlayerData.doubleDashUnlocked != s_summitSky) {
        setSky(!s_summitSky);
    }
}

// ---------------------------------------------------------------- input and camera

uint8_t port_getInputs(void)
{
    uint8_t pad = (uint8_t)~*REG_P1CNT; // a pressed button reads as 0
    uint8_t input = 0;
    if (pad & CNT_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (pad & CNT_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (pad & CNT_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (pad & CNT_UP) input |= PORT_INPUT_UP_MASK;
    if (pad & (CNT_A | CNT_C)) input |= PORT_INPUT_B_MASK; // jump
    if (pad & (CNT_B | CNT_D)) input |= PORT_INPUT_Y_MASK; // dash
    if ((*REG_STATUS_B & 1u) == 0u) input |= PORT_INPUT_START_MASK;
    return input;
}

static int16_t cameraFor(int16_t playerY)
{
    int16_t camera = (playerY << 1) - (SCREEN_HEIGHT / 2 - 8);
    if (camera < 0) return 0;
    if (camera > CAMERA_MAX) return CAMERA_MAX;
    return camera;
}

void port_syncCameraFromPlayer(const struct sPlayerData *player)
{
    s_cameraY = cameraFor(player->objData.pos.y);
    s_shakeX = SHAKE_OFFSET() * 2;
}

// ---------------------------------------------------------------- background and text

void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    memcpy(destination, source, size);
}

void console_updateCell(uint8_t cell)
{
    uint16_t sprite = ROOM_SPRITES + (cell & 15u);
    setVramAddress(ADDR_SCB1 + sprite * 64u + (cell >> 4) * 2u, 1);
    writeVram(FIRST_TILE + roomCells[cell]);
    writeVram(PAL_ROOM << 8);
}

void console_showRoom(bool title)
{
    uint16_t cell;
    uint8_t column;
    uint8_t row;
    for (cell = 0; cell < ROOM_CELLS; cell++) {
        console_updateCell((uint8_t)cell);
    }
    for (row = 0; row < SCREEN_HEIGHT / 16; row++) {
        for (column = 0; column < 32u; column++) {
            console_drawChar(column, row, 0);
        }
    }
    bios_user_mode = title ? USER_MODE_TITLE : USER_MODE_GAME; // or a coin could restart the game
    if (title) {
        s_cameraY = 0;
    }
}

// The text layer does not scroll with the room.
void console_drawChar(uint8_t column, uint8_t row, uint8_t character)
{
    uint16_t upper = 0xFFu;
    uint16_t lower = 0xFFu;
    if (character != 0u) {
        const uint8_t *index = &neogeoFontIndex[(character - ' ') * 2u];
        upper = FONT_TILES + index[0];
        lower = FONT_TILES + index[1];
    }
    setVramAddress(ADDR_FIXMAP + (TEXT_FIRST_COLUMN + column) * TEXT_ROWS + TEXT_FIRST_ROW + row * 2u, 1);
    writeVram(upper);
    writeVram(lower);
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    s_spriteCount = 0;
}

void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip)
{
    HardwareSprite *item = &s_sprites[s_spriteCount];
    if (s_spriteCount == OBJECT_SPRITE_COUNT) {
        return;
    }
    item->tile = FIRST_TILE + sprite;
    item->attributes = (PAL_SPRITES << 8) | flip;
    item->x = (int16_t)(int8_t)x * 2 + ROOM_LEFT + s_shakeX;
    item->y = (int16_t)(int8_t)y * 2 - s_cameraY;
    s_spriteCount++;
}

void console_endSprites(void)
{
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

// The Z80 answers a command with the command | 0x80 once it has taken it.
// Until then a new command would overwrite it, so wait for that answer,
// though not for ever: the BIOS may have the Z80 busy.
static void sendCommand(uint8_t command)
{
    static uint8_t lastCommand; // 0 before the first
    uint16_t wait;
    for (wait = 0; lastCommand != 0u && wait < 4000u && *REG_SOUND != (lastCommand | 0x80u); wait++) {
    }
    *REG_SOUND = command;
    lastCommand = command;
}

void port_audioPlayMusic(uint8_t pattern)
{
    sendCommand(COMMAND_MUSIC | (pattern & COMMAND_MUSIC_MASK));
}

void port_audioPlaySfx(uint8_t sfxID)
{
    sendCommand(COMMAND_EFFECT | sfxID);
}

void port_audioStopAll(void)
{
    sendCommand(COMMAND_MUSIC | COMMAND_MUSIC_STOP);
}

void port_audioUpdate(void)
{
}
