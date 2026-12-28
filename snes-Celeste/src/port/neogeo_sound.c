// The Neo Geo's sound program. It runs on the Z80 and plays the PICO-8 music
// and sound effects with pico8_sound.c, on four FM channels and one of noise.

#include "neogeo_commands.h"
#include "opn_sound.h"
#include "pico8_sound.h"

__sfr __at(0x04) YM_ADDRESS_A; // reads as the status
__sfr __at(0x05) YM_DATA_A;
__sfr __at(0x06) YM_ADDRESS_B;
__sfr __at(0x07) YM_DATA_B;

#define STATUS_BUSY 0x80u
#define STATUS_TIMER_B 0x02u

// 58 steps of 0.288 ms: one 1/60 second.
#define TIMER_B_VALUE (256u - 58u)
#define REG_TIMER_B 0x26u
#define REG_TIMER_CONTROL 0x27u
#define TIMER_B_RESTART 0x2Au // clear the flag, set it again when time is up, keep running

// The plain sound chip that is part of the YM2610 makes the noise.
#define SSG_NOISE_PERIOD 0x06u
#define SSG_MIXER 0x07u
#define SSG_VOLUME_A 0x08u
#define SSG_NOISE_ON_A 0x37u

void port_audioPlayMusic(uint8_t pattern);
void port_audioPlaySfx(uint8_t sfxID);

void opn_write(uint8_t part, uint8_t reg, uint8_t value)
{
    while (YM_ADDRESS_A & STATUS_BUSY) {
    }
    if (part == 0u) {
        YM_ADDRESS_A = reg;
        while (YM_ADDRESS_A & STATUS_BUSY) {
        }
        YM_DATA_A = value;
    } else {
        YM_ADDRESS_B = reg;
        while (YM_ADDRESS_A & STATUS_BUSY) {
        }
        YM_DATA_B = value;
    }
}

void console_setNoise(const Voice *voice)
{
    static const uint8_t volumes[8] = {0, 6, 7, 8, 9, 10, 11, 12};
    opn_write(0, SSG_NOISE_PERIOD, (uint8_t)(63u - voice->pitch) >> 1);
    opn_write(0, SSG_VOLUME_A, volumes[voice->volume]);
}

// Called from the interrupt that a command from the game sets off.
void sound_handleCommand(uint8_t command)
{
    if (command >= COMMAND_MUSIC) {
        command &= COMMAND_MUSIC_MASK;
        port_audioPlayMusic((command == COMMAND_MUSIC_STOP) ? 0xFFu : command);
    } else if (command >= COMMAND_EFFECT) {
        port_audioPlaySfx(command & 0x3Fu);
    }
}

void main(void)
{
    opn_init();
    opn_write(0, SSG_VOLUME_A, 0);
    opn_write(0, SSG_MIXER, SSG_NOISE_ON_A);
    opn_write(0, REG_TIMER_B, TIMER_B_VALUE);
    opn_write(0, REG_TIMER_CONTROL, TIMER_B_RESTART);
    for (;;) {
        while ((YM_ADDRESS_A & STATUS_TIMER_B) == 0u) {
        }
        opn_write(0, REG_TIMER_CONTROL, TIMER_B_RESTART);
        sound_update();
    }
}
