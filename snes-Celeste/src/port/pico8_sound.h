#ifndef PORT_PICO8_SOUND_H
#define PORT_PICO8_SOUND_H

// Plays the PICO-8 game's own music and sound effects.
// Each console's file turns the notes into register writes.

#include <stdint.h>
#include "console_settings.h"

#define PICO8_WAVE_NOISE 6u

// The music uses three voices; SOUND_VOICE_COUNT and SOUND_EFFECT_VOICE
// are in console_settings.h.

typedef struct {
    uint8_t pitch;  // semitones above C2 (65.4 Hz), 0 to 63
    uint8_t wave;   // PICO-8 instrument, 0 to 7
    uint8_t volume; // 0 is silent, 7 is loudest
    uint8_t bend;   // 1 while vibrato pushes the note slightly up
} Voice;

void sound_update(void); // once per 1/60 second, with the sound data readable

void console_setTone(uint8_t channel, const Voice *voice);
void console_setNoise(const Voice *voice);

#endif // PORT_PICO8_SOUND_H
