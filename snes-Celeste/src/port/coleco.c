// ColecoVision, with the Super Game Module, on a 64 KB MegaCart.
//
// The console has only 1 KB of RAM. The module's 24 KB holds the rooms,
// the graphics and the sound, copied there at the start (coleco_start.s),
// and the variables. The video chip is shared with the SG-1000 and the MSX
// (tms9918.c), and the sound chip with the SG-1000 (sn76489.c).

#include "common.h"
#include "pico8_sound.h"
#include "sn76489.h"
#include "tms9918.h"

static volatile __sfr __at(0x80) keypadMode;   // what the controller is read for
static volatile __sfr __at(0xC0) joystickMode;
static volatile __sfr __at(0xFC) controller;

// Active low
#define STICK_UP 0x01u
#define STICK_RIGHT 0x02u
#define STICK_DOWN 0x04u
#define STICK_LEFT 0x08u
#define FIRE 0x40u // the left button with the stick, the right with the keypad
#define KEYS 0x0Fu // the key held, all set for none

void console_init(void)
{
    sn76489_silence();
    tms_init();
}

void coleco_frameInterrupt(void)
{
    GLOBAL_FrameCount++;
    sound_update();
}

void machine_showGraphics(void)
{
}

void machine_hideGraphics(void)
{
}

// The lines take a little while to change over.
static void waitForController(void) __naked
{
    __asm
        ex      (sp), hl
        ex      (sp), hl
        ret
    __endasm;
}

uint8_t port_getInputs(void)
{
    uint8_t stick;
    uint8_t keypad;
    uint8_t input = 0;

    joystickMode = 0;
    waitForController();
    stick = (uint8_t)~controller;
    keypadMode = 0;
    waitForController();
    keypad = controller;
    if (stick & STICK_RIGHT) input |= PORT_INPUT_RIGHT_MASK;
    if (stick & STICK_LEFT) input |= PORT_INPUT_LEFT_MASK;
    if (stick & STICK_DOWN) input |= PORT_INPUT_DOWN_MASK;
    if (stick & STICK_UP) input |= PORT_INPUT_UP_MASK;
    if (stick & FIRE) input |= PORT_INPUT_B_MASK;          // the left button jumps
    if (!(keypad & FIRE)) input |= PORT_INPUT_Y_MASK;      // the right dashes
    if ((keypad & KEYS) != KEYS) input |= PORT_INPUT_START_MASK; // and any key starts
    return input;
}

