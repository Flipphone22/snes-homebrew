/* Sound, asked for by the game; snes/sound.s hands it to the sound chip */
#pragma once
#include "sounds.h"
#define SND_NONE 511
void sound_level(int n);                        /* its music */
void sound_step(void);                          /* after each step: what goes on and was not asked for again stops */
void sound_on(u16 effect, u8 loud);              /* 255: as loud as it gets */
void sound_at(u16 effect, s16 dx, s16 dz);       /* so far from Mario */
u8 sound_sides(void);                           /* 0 stereo, 1 mono, 2 headset: kept with the files */
void sound_sides_are(u8 n);
void jingle(u16 which);                          /* SND_JINGLE_...: the song waits for it */
void song(u8 n);                                /* SONG_...; 0: the level's own */

void song_softer(u8 who, u8 on);
void song_fades(int area);
