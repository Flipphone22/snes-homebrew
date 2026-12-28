// MSX, with 16 KB of RAM or more, on a 64 KB ASCII16 cartridge.
//
// The program is at 0x4000 to 0xBFFF. The rooms are copied from another bank
// at 0x8000 (msx_start.s), and the graphics and the sound are read from one
// there while drawing and in the interrupt, so what runs then is in the
// first half. The variables are in the RAM at 0xC000. The video chip is
// shared with the SG-1000 and the ColecoVision (tms9918.c).

#include "common.h"
#include "ay8910.h"
#include "pico8_sound.h"
#include "tms9918.h"

static volatile __sfr __at(0xA9) keyboardColumns;
static volatile __sfr __at(0xAA) keyboardRow; // in the low bits

#define PAGE_2_BANK (*(volatile uint8_t *)0x7000) // written to choose it
#define CODE_BANK 1u
#define GRAPHICS_BANK 3u
#define BIOS_ID (*(const uint8_t *)0x002B)
#define FIFTY_HERTZ 0x80u

// Active low
#define STICK_UP 0x01u
#define STICK_DOWN 0x02u
#define STICK_LEFT 0x04u
#define STICK_RIGHT 0x08u
#define TRIGGER_A 0x10u
#define TRIGGER_B 0x20u

// Keys, in their rows of the keyboard
#define ROW_LETTERS 5u // Z and X
#define KEY_Z 0x80u
#define KEY_X 0x20u
#define ROW_RETURN 7u
#define KEY_RETURN 0x80u
#define ROW_ARROWS 8u
#define KEY_SPACE 0x01u
#define KEY_LEFT 0x10u
#define KEY_UP 0x20u
#define KEY_DOWN 0x40u
#define KEY_RIGHT 0x80u

static volatile uint8_t s_page2Bank = CODE_BANK; // when the interrupt has finished with it
static bool s_pal; // 50 frames a second, not 60
static uint8_t s_palFrames;

void console_init(void)
{
    s_pal = (BIOS_ID & FIFTY_HERTZ) != 0u;
    ay8910_silence();
    tms_init();
}

// From the BIOS's interrupt, which has read the video chip's status.
void msx_frameInterrupt(void)
{
    PAGE_2_BANK = GRAPHICS_BANK;
    GLOBAL_FrameCount++;
    sound_update();
    if (s_pal && ++s_palFrames == 5u) { // as if a sixth frame had come
        s_palFrames = 0;
        GLOBAL_FrameCount++;
        sound_update();
    }
    PAGE_2_BANK = s_page2Bank;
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
    s_page2Bank = GRAPHICS_BANK;
    PAGE_2_BANK = GRAPHICS_BANK;
}

void machine_hideGraphics(void)
{
    s_page2Bank = CODE_BANK;
    PAGE_2_BANK = CODE_BANK;
}

static uint8_t readKeys(uint8_t row)
{
    keyboardRow = (keyboardRow & 0xF0u) | row;
    return (uint8_t)~keyboardColumns;
}

uint8_t port_getInputs(void)
{
    uint8_t stick;
    uint8_t letters;
    uint8_t enter;
    uint8_t arrows;
    uint8_t input = 0;

    // The interrupt uses the sound chip and the keyboard too.
    __asm__("di");
    stick = (uint8_t)~ay8910_readJoystick();
    letters = readKeys(ROW_LETTERS);
    enter = readKeys(ROW_RETURN);
    arrows = readKeys(ROW_ARROWS);
    __asm__("ei");

    if ((stick & STICK_RIGHT) || (arrows & KEY_RIGHT)) input |= PORT_INPUT_RIGHT_MASK;
    if ((stick & STICK_LEFT) || (arrows & KEY_LEFT)) input |= PORT_INPUT_LEFT_MASK;
    if ((stick & STICK_DOWN) || (arrows & KEY_DOWN)) input |= PORT_INPUT_DOWN_MASK;
    if ((stick & STICK_UP) || (arrows & KEY_UP)) input |= PORT_INPUT_UP_MASK;
    if ((stick & TRIGGER_A) || (arrows & KEY_SPACE) || (letters & KEY_Z)) input |= PORT_INPUT_B_MASK; // jump
    if ((stick & TRIGGER_B) || (letters & KEY_X)) input |= PORT_INPUT_Y_MASK;                         // dash
    if (enter & KEY_RETURN) input |= PORT_INPUT_START_MASK;
    return input;
}

