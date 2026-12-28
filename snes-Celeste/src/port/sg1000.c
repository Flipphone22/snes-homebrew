// Sega SG-1000, on a cartridge with Sega's mapper and 16 KB of RAM.
//
// The console has only 1 KB of RAM, which holds the stack. The program is
// in banks 0 and 1, the cartridge's RAM is at 0x8000, and the rooms are
// copied from bank 2 when they are needed (sg1000_start.s). The video chip
// is shared with the ColecoVision and the MSX (tms9918.c).

#include "common.h"
#include "pico8_sound.h"
#include "sn76489.h"
#include "tms9918.h"

static volatile __sfr __at(0xDC) pad;

// Active low
#define PAD_UP 0x01u
#define PAD_DOWN 0x02u
#define PAD_LEFT 0x04u
#define PAD_RIGHT 0x08u
#define PAD_BUTTON_1 0x10u
#define PAD_BUTTON_2 0x20u

void console_init(void)
{
    sn76489_silence();
    tms_init();
}

void sg1000_frameInterrupt(void)
{
    GLOBAL_FrameCount++;
    sound_update();
}

void machine_lockVideo(void)
{
    __asm__("di");
}

void machine_unlockVideo(void)
{
    __asm__("ei");
}

void machine_showGraphics(void)
{
}

void machine_hideGraphics(void)
{
}

uint8_t port_getInputs(void)
{
    uint8_t pressed = (uint8_t)~pad;
    uint8_t input = 0;
    if (pressed & PAD_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (pressed & PAD_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (pressed & PAD_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (pressed & PAD_UP) input |= PORT_INPUT_UP_MASK;
    if (pressed & PAD_BUTTON_2) input |= PORT_INPUT_B_MASK; // button 2 jumps
    if (pressed & PAD_BUTTON_1) input |= PORT_INPUT_Y_MASK; // button 1 dashes
    return input;
}

