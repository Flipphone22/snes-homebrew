#ifndef PORT_AY8910_H
#define PORT_AY8910_H

// The sound chip of the MSX (ay8910.c), which also gives console_setTone and
// console_setNoise.

#include <stdint.h>

void ay8910_silence(void);
uint8_t ay8910_readJoystick(void); // the first port, active low; with interrupts off

#endif // PORT_AY8910_H
