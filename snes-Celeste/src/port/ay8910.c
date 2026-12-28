// The AY-3-8910 sound chip of the MSX: three tone channels, and noise, which
// takes the third channel while it plays.

#include <stdbool.h>
#include <stdint.h>

#include "ay8910.h"
#include "pico8_sound.h"

static volatile __sfr __at(0xA0) psgRegister;
static volatile __sfr __at(0xA1) psgWrite;
static volatile __sfr __at(0xA2) psgRead;

#define MIXER 7u
#define TONES 0xB8u      // a tone on each channel, and the joystick port read, the other written
#define NOISE_ON_C 0x9Cu // the same, but noise on the third channel for its tone
#define NOISE_PERIOD 6u
#define JOYSTICK 14u
#define JOYSTICK_SELECT 15u
#define SECOND_PORT 0x40u
#define VOLUME 8u        // + the channel

// 1789773 / 16 / frequency, for each PICO-8 pitch.
static const uint16_t tonePeriods[64] = {
    1710, 1614, 1524, 1438, 1357, 1281, 1209, 1141, 1077, 1017, 960, 906,
    855, 807, 762, 719, 679, 641, 605, 571, 539, 508, 480, 453,
    428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
    214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113,
    107, 101, 95, 90, 85, 80, 76, 71, 67, 64, 60, 57,
    53, 50, 48, 45
};

static const uint8_t volumes[8] = {0, 9, 10, 11, 12, 13, 14, 15};

static uint8_t s_thirdVolume; // of the third channel's tone, while the noise has it
static bool s_noise;

static void write(uint8_t number, uint8_t value)
{
    psgRegister = number;
    psgWrite = value;
}

void ay8910_silence(void)
{
    write(MIXER, TONES);
    write(VOLUME, 0);
    write(VOLUME + 1u, 0);
    write(VOLUME + 2u, 0);
}

uint8_t ay8910_readJoystick(void)
{
    psgRegister = JOYSTICK_SELECT;
    psgWrite = psgRead & (uint8_t)~SECOND_PORT;
    psgRegister = JOYSTICK;
    return psgRead;
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    uint16_t period = tonePeriods[voice->pitch];
    if (voice->bend) {
        period -= (uint8_t)(period >> 6);
    }
    write((uint8_t)(channel << 1), (uint8_t)period);
    write((uint8_t)(channel << 1) + 1u, (uint8_t)(period >> 8));
    if (channel == 2u) {
        s_thirdVolume = volumes[voice->volume];
        if (s_noise) {
            return;
        }
    }
    write(VOLUME + channel, volumes[voice->volume]);
}

void console_setNoise(const Voice *voice)
{
    if (voice->volume == 0u) {
        s_noise = false;
        write(MIXER, TONES);
        write(VOLUME + 2u, s_thirdVolume);
        return;
    }
    s_noise = true;
    write(NOISE_PERIOD, (voice->pitch >= 40u) ? 15u : ((voice->pitch >= 20u) ? 23u : 31u));
    write(MIXER, NOISE_ON_C);
    write(VOLUME + 2u, volumes[voice->volume]);
}
