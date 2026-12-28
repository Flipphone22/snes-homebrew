// The POKEY sound chip of the Atari 7800 (on the cartridge), 5200 and 400/800/XL/XE.
//
// Four channels: three play notes as pure tones, the fourth noise. The
// 64 kHz clock reaches down to B2, so the octave below that is played an
// octave up.

#include "pico8_sound.h"

#if defined(__ATARI7800__)
#define POKEY ((volatile uint8_t *)0x0450)
#elif defined(__ATARI5200__)
#define POKEY ((volatile uint8_t *)0xE800)
#else
#define POKEY ((volatile uint8_t *)0xD200)
#endif

#define FREQUENCY(channel) POKEY[(channel) << 1]
#define CONTROL(channel) POKEY[((channel) << 1) + 1]
#define AUDIO_CONTROL POKEY[8]
#define SERIAL_CONTROL POKEY[15]
#define NOISE_CHANNEL 3u
#define PURE_TONE 0xA0u
#define NOISE 0x80u

// 63921 Hz / (2 * (n + 1)) for C3 to B3; each octave up halves them.
static const uint8_t noteDividers[12] = {243, 229, 216, 204, 193, 182, 171, 162, 153, 144, 136, 128};

void pokey_init(void)
{
    uint8_t i;
    SERIAL_CONTROL = 0;
    AUDIO_CONTROL = 0; // 64 kHz clock, channels apart
    SERIAL_CONTROL = 3; // runs
    for (i = 0; i <= NOISE_CHANNEL; i++) {
        CONTROL(i) = 0;
    }
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    uint8_t note = voice->pitch;
    uint8_t octave = 0;
    uint8_t divider;
    if (note < 12u) {
        note += 12u;
    }
    note -= 12u;
    while (note >= 12u) {
        note -= 12u;
        octave++;
    }
    divider = (uint8_t)(((uint16_t)noteDividers[note] + 1u) >> octave) - 1u;
    if (voice->bend) {
        divider -= (uint8_t)(divider >> 5) + 1u;
    }
    FREQUENCY(channel) = divider;
    CONTROL(channel) = PURE_TONE | (uint8_t)(voice->volume << 1);
}

void console_setNoise(const Voice *voice)
{
    FREQUENCY(NOISE_CHANNEL) = (uint8_t)(63u - voice->pitch) << 2;
    CONTROL(NOISE_CHANNEL) = NOISE | voice->volume;
}
