// The SN76489 sound chip of the Master System, the Game Gear, the SG-1000
// and the ColecoVision: three tone channels and a noise one.

#include <stdint.h>

#include "pico8_sound.h"
#include "sn76489.h"

#if defined(__COLECO__)
static volatile __sfr __at(0xFF) psg;
#else
static volatile __sfr __at(0x7F) psg;
#endif

// 3579545 / 32 / frequency, for each PICO-8 pitch.
// The lowest nine notes are out of reach and play an octave higher.
static const uint16_t tonePeriods[64] = {
    855, 807, 762, 719, 679, 641, 605, 571, 539, 1017, 960, 906,
    855, 807, 762, 719, 679, 641, 605, 571, 539, 508, 480, 453,
    428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
    214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113,
    107, 101, 95, 90, 85, 80, 76, 71, 67, 64, 60, 57,
    53, 50, 48, 45
};

static const uint8_t attenuation[8] = {15, 9, 7, 5, 4, 3, 2, 1};

void sn76489_silence(void)
{
    psg = 0x9F;
    psg = 0xBF;
    psg = 0xDF;
    psg = 0xFF;
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    uint8_t select = 0x80u | (uint8_t)(channel << 5);
    uint16_t period = tonePeriods[voice->pitch];
    if (voice->bend) {
        period -= (uint8_t)(period >> 6);
    }
    psg = select | (uint8_t)(period & 15u);
    psg = (uint8_t)(period >> 4);
    psg = select | 0x10u | attenuation[voice->volume];
}

void console_setNoise(const Voice *voice)
{
    psg = 0xE4u | ((voice->pitch >= 40u) ? 0u : ((voice->pitch >= 20u) ? 1u : 2u));
    psg = 0xF0u | attenuation[voice->volume];
}
