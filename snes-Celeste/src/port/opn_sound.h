#ifndef PORT_OPN_SOUND_H
#define PORT_OPN_SOUND_H

// PICO-8 instruments on Yamaha's FM chips: the Genesis and the Neo Geo.
// opn_sound.c implements console_setTone with them.

#include <stdint.h>

void opn_init(void);

// Implemented by the console: write to one half of the chip.
void opn_write(uint8_t part, uint8_t reg, uint8_t value);

#endif // PORT_OPN_SOUND_H
