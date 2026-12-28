#include <sms/sms.h>

#include "common.h"
#include "pico8_sound.h"
#include "sega_8bit.h"
#include "sn76489.h"

#define ROOM_BANK 2u // rooms and sound
#define HARDWARE_SPRITES 64u
#define CRAM_WRITE 0xC0u    // and this in the high byte of addresses of colours
#define COLOURS 32u         // the background's, then the sprites'

// The chip shows a colour as soon as it changes, so they are written at the
// next vertical blank.
static palette_color_t s_colours[COLOURS];
static bool s_colourChanged[COLOURS];
static volatile bool s_coloursChanged;

static uint8_t s_spriteCount;
static volatile uint8_t *s_nextSprite; // where the next x and tile go in shadow_OAM

// ---------------------------------------------------------------- banked data

void sega_copyFromBank(uint8_t bank, void *destination, const void *source, uint16_t size)
{
    uint8_t *to = destination;
    const uint8_t *from = source;
    uint8_t oldBank = MAP_FRAME2;
    SWITCH_ROM2(bank);
    while (size != 0u) {
        *to++ = *from++;
        size--;
    }
    SWITCH_ROM2(oldBank);
}

void console_copyRoomData(void *destination, const void *source, uint16_t size)
{
    sega_copyFromBank(ROOM_BANK, destination, source, size);
}

// While the screen is drawn, the video chip takes a byte at most every 29
// cycles, slower than GBDK's copies, which are for when it is not.
void sega_copyToVram(uint16_t address, const uint8_t *source, uint16_t size)
{
    _shadow_OAM_OFF++; // keeps the frame interrupt away from the video chip
    __asm__("di");
    VDP_CMD = (uint8_t)address;
    VDP_CMD = (uint8_t)(address >> 8) | (uint8_t)(VRAM_WRITE >> 8);
    __asm__("ei");
    while (size != 0u) {
        VDP_DATA = *source++;
        size--;
    }
    _shadow_OAM_OFF--;
}

void sega_loadTiles(uint16_t first, uint8_t count, uint8_t bank, const uint8_t *source)
{
    uint8_t oldBank = MAP_FRAME2;
    SWITCH_ROM2(bank);
    sega_copyToVram(first << 5, source, (uint16_t)count << 5);
    SWITCH_ROM2(oldBank);
}

// ---------------------------------------------------------------- frame interrupt

void sega_setColour(uint8_t palette, uint8_t entry, palette_color_t colour)
{
    uint8_t i = (uint8_t)(palette << 4) | entry;
    s_colours[i] = colour;
    s_colourChanged[i] = true;
    s_coloursChanged = true;
}

static void writeColours(void)
{
    uint8_t i;
    s_coloursChanged = false;
    for (i = 0; i < COLOURS; i++) {
        if (s_colourChanged[i]) {
            s_colourChanged[i] = false;
#ifdef __GAMEGEAR__
            VDP_CMD = (uint8_t)(i << 1); // two bytes each
            VDP_CMD = CRAM_WRITE;
            VDP_DATA = (uint8_t)s_colours[i];
            VDP_DATA = (uint8_t)(s_colours[i] >> 8);
#else
            VDP_CMD = i;
            VDP_CMD = CRAM_WRITE;
            VDP_DATA = s_colours[i];
#endif
        }
    }
}

static void frameInterrupt(void)
{
    uint8_t oldBank = MAP_FRAME2;
    // Not while the program is writing to the chip; then at the next one.
    if (s_coloursChanged && !_shadow_OAM_OFF) {
        writeColours();
    }
    GLOBAL_FrameCount++;
    SWITCH_ROM2(ROOM_BANK);
    sound_update();
    SWITCH_ROM2(oldBank);
}

void sega_startFrameInterrupt(void)
{
    sn76489_silence();
    CRITICAL {
        add_VBL(frameInterrupt);
    }
}

// ---------------------------------------------------------------- input

uint8_t port_getInputs(void)
{
    uint8_t pad = joypad();
    uint8_t input = 0;
    if (pad & J_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (pad & J_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (pad & J_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (pad & J_UP) input |= PORT_INPUT_UP_MASK;
    if (pad & J_A) input |= PORT_INPUT_B_MASK; // button 2 jumps
    if (pad & J_B) input |= PORT_INPUT_Y_MASK; // button 1 dashes
#ifdef __GAMEGEAR__
    if (pad & J_START) input |= PORT_INPUT_START_MASK;
#endif
    return input;
}

// ---------------------------------------------------------------- sprites

void console_beginSprites(void)
{
    DISABLE_VBL_TRANSFER; // never show a half-built sprite list
    s_spriteCount = 0;
    s_nextSprite = &shadow_OAM[0x40];
}

void sega_addSprite(uint8_t tile, uint8_t x, uint8_t y)
{
    if (tile != SEGA_NO_SPRITE && s_spriteCount != HARDWARE_SPRITES) {
        shadow_OAM[s_spriteCount] = y;
        *s_nextSprite++ = x;
        *s_nextSprite++ = tile;
        s_spriteCount++;
    }
}

void console_endSprites(void)
{
    if (s_spriteCount < HARDWARE_SPRITES) {
        shadow_OAM[s_spriteCount] = VDP_SAT_TERM;
    }
    ENABLE_VBL_TRANSFER;
}
