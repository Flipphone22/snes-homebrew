#ifndef PORT_CLOUDS_H
#define PORT_CLOUDS_H

// The PICO-8's five clouds, which drift to the right behind the room, for
// the consoles that draw each one as a strip.

#include <stdint.h>

#define CLOUD_COUNT 5u

void clouds_reset(void);
// Moves cloud i on. left and right are where it now starts and ends across
// the room, from 0 to 128: the same when none of it is in the room.
void clouds_move(uint8_t i, uint8_t *left, uint8_t *right);

#endif // PORT_CLOUDS_H
