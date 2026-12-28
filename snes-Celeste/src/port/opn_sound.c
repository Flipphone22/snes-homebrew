#include "opn_sound.h"
#include "pico8_sound.h"

// Each PICO-8 instrument is a sound for the FM chip, made of four operators.
// Operators that are heard ("carriers") carry the volume; the others shape the tone.
typedef struct {
    uint8_t algorithm; // feedback << 3 | how the operators are connected
    uint8_t carriers;  // bit n: operator n is heard
    uint8_t multiple[4];
    uint8_t level[4];  // attenuation, 0.75 dB steps
} Instrument;

// Operators in register order: 1, 3, 2, 4.
static const Instrument instruments[8] = {
    {0x07, 0x0F, {1, 3, 5, 1}, {18, 44, 60, 18}},  // triangle
    {0x2C, 0x0C, {1, 1, 1, 1}, {38, 40, 18, 22}},  // tilted saw
    {0x34, 0x0C, {1, 1, 1, 1}, {30, 32, 18, 20}},  // saw
    {0x04, 0x0C, {2, 2, 1, 1}, {30, 32, 20, 20}},  // square
    {0x24, 0x0C, {2, 3, 1, 1}, {26, 30, 20, 22}},  // pulse
    {0x07, 0x0F, {1, 2, 3, 1}, {20, 26, 40, 22}},  // organ
    {0x07, 0x0F, {1, 1, 1, 1}, {127, 127, 127, 127}}, // noise, which is on the other chip
    {0x04, 0x0C, {1, 2, 1, 2}, {34, 36, 18, 28}}   // phaser
};

static const uint8_t volumeAttenuation[8] = {127, 23, 15, 10, 7, 4, 2, 0};


typedef struct {
    uint8_t part;
    uint8_t channel;
    uint8_t key;
} FmChannel;

// The channels to use, and one octave of FM frequency numbers, from C.
#ifdef __NEOGEO__
static const FmChannel fmChannels[SOUND_VOICE_COUNT] = {{0, 1, 1}, {0, 2, 2}, {1, 1, 5}, {1, 2, 6}};
static const uint16_t frequencyNumbers[12] = {617, 654, 693, 734, 778, 824, 873, 925, 980, 1038, 1100, 1165};
#else
static const FmChannel fmChannels[SOUND_VOICE_COUNT] = {{0, 0, 0}, {0, 1, 1}, {0, 2, 2}, {1, 0, 4}};
static const uint16_t frequencyNumbers[12] = {644, 682, 723, 766, 811, 859, 910, 965, 1022, 1083, 1147, 1215};
#endif
static uint8_t s_instrument[SOUND_VOICE_COUNT];

static void setInstrument(const FmChannel *fm, const Instrument *instrument)
{
    uint8_t i;
    for (i = 0; i < 4u; i++) {
        opn_write(fm->part, 0x30u + i * 4u + fm->channel, instrument->multiple[i]);
        opn_write(fm->part, 0x40u + i * 4u + fm->channel, instrument->level[i]);
    }
    opn_write(fm->part, 0xB0u + fm->channel, instrument->algorithm);
}

void opn_init(void)
{
    uint8_t voice;
    uint8_t i;

    for (voice = 0; voice < SOUND_VOICE_COUNT; voice++) {
        const FmChannel *fm = &fmChannels[voice];
        s_instrument[voice] = PICO8_WAVE_NOISE;
        setInstrument(fm, &instruments[PICO8_WAVE_NOISE]);
        for (i = 0; i < 4u; i++) {
            uint8_t slot = i * 4u + fm->channel;
            opn_write(fm->part, 0x50u + slot, 31u); // attack at once
            opn_write(fm->part, 0x60u + slot, 0u);  // and hold
            opn_write(fm->part, 0x70u + slot, 0u);
            opn_write(fm->part, 0x80u + slot, 0x0Fu);
        }
        opn_write(fm->part, 0xB4u + fm->channel, 0xC0u); // left and right
        opn_write(0, 0x28u, 0xF0u | fm->key); // key down for good; the volume does the rest
    }
}

void console_setTone(uint8_t channel, const Voice *voice)
{
    const FmChannel *fm = &fmChannels[channel];
    const Instrument *instrument = &instruments[voice->wave];
    uint8_t note = voice->pitch;
    uint8_t octave = 0;
    uint16_t frequency;
    uint8_t i;

    if (s_instrument[channel] != voice->wave) {
        s_instrument[channel] = voice->wave;
        setInstrument(fm, instrument);
    }
    for (i = 0; i < 4u; i++) {
        if (instrument->carriers & (1u << i)) {
            uint8_t level = instrument->level[i] + volumeAttenuation[voice->volume];
            opn_write(fm->part, 0x40u + i * 4u + fm->channel, (level > 127u) ? 127u : level);
        }
    }
    while (note >= 12u) {
        note -= 12u;
        octave++;
    }
    frequency = frequencyNumbers[note];
    if (voice->bend) {
        frequency += frequency >> 6;
    }
    frequency |= (uint16_t)(octave + 2u) << 11;
    opn_write(fm->part, 0xA4u + fm->channel, frequency >> 8);
    opn_write(fm->part, 0xA0u + fm->channel, frequency & 0xFFu);
}
