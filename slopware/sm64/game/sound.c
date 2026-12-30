/* The decomp's play_sound (its numbers: a bank and a sound) and the objects' own. One mailbox: a ring of effects, the one that goes on, the song */
#include <PR/ultratypes.h>
#include "sound.h"
#include "mul.h"
#ifdef ON_PC
static volatile u16 sBox[128];                  /* nobody listens */
#undef SHARED
#define SHARED(n) sBox[(n) / 2]
#define SND_HEAD SHARED(96)
#define SND_RING(n) SHARED(98 + 2 * ((n) & 7))
#define SND_LOOP SHARED(114)
#define SND_SONG SHARED(116)
#else
#include "shared.h"
#endif
#include "sm64.h"
#include "game/level_update.h"
#include "render.h"
#include "game.h"
extern u32 gAudioRandom;
/* the option page's, behind the files: game/save.inc */
#ifdef ON_PC
static u16 sSides[2];
#else
#define sSides ((u16 *) 0x41BF70)
#endif
#define SIDES_OF(n) (0x5344 + (n))
u8 sound_sides(void) { u16 n = sSides[0] - SIDES_OF(0); return n < 3 && sSides[1] == (u16) ~sSides[0] ? n : 0; }
void sound_sides_are(u8 n) { sSides[0] = SIDES_OF(n); sSides[1] = ~SIDES_OF(n); SND_RING(SND_HEAD) = 510 | (n == 1) << 12; SND_HEAD = SND_HEAD + 1; }        /* 510: snes/sound.s */
static const u16 kNumbers[1024] = SOUND_NUMBERS;
static const u8 kLoops[] = SOUND_LOOPS;
static const u8 kSongs[] = SOUND_SONGS;
static u16 sLoop;     /* asked for in this step, + 1; 0 none */

static s8 sSide;                /* -3 left to 3 right: of the next one */
static u16 sLoopLoud;           /* and how loud */
/* the high byte of what the console hands on: four bits how loud, three from which side: snd/driver.s */
static u16 heard(u8 loud) {
    s8 side = sSide;
    if (sound_sides() == 2) side = side > 1 ? 1 : side < -1 ? -1 : 0;           /* gHeadsetPanVolume is that much weaker */
    return (loud & 0xF0) << 8 | (side & 7) << 9;
}
__attribute__((noinline)) void sound_on(u16 effect, u8 loud) {      /* one word: 9 bits, 7 bits */
    if (effect == SND_NONE || loud < 16) return;
#ifdef SOUND_LOG                /* test/sounds.sh */
    { int printf(const char *, ...); printf("SOUND %d %d\n", effect, loud); }
#endif
    if (kLoops[effect]) { if (!sLoop || (sLoopLoud >> 12) < loud >> 4) { sLoop = effect + 1; sLoopLoud = heard(loud); } return; }   /* one goes on at a time: the loudest */
    SND_RING(SND_HEAD) = effect | heard(loud);
    SND_HEAD = SND_HEAD + 1;
}
/* where he hears from: from the camera to Mario, and its directions; how far sounds carry here, and 230 of 256 by it (sLevelAcousticReaches, get_sound_volume, get_sound_pan) */
static s16 sEarX, sEarZ, sEarSin, sEarCos, sReach = 5000, sPer = 1507;
static const u8 kReach[] = { 150, 130, 170, 160, 250, 140, 200, 220, 200, 170, 200, 160, 200, 200, 200, 255, 160, 150, 150, 150, 150, 180, 200, 170, 170, 160, 255, 255, 255,
    200, 200, 180, 255, 200, 200, 170, 200, 220, 140, 200, 200, 150, 150, 150, 170 };     /* tools/levels.txt's order */
__attribute__((noinline)) void sound_at(u16 effect, s16 dx, s16 dz) {
    s16 x, z, a, b, i;
    u16 v;
    if (dx > 12000 || dx < -12000 || dz > 12000 || dz < -12000) return;
    dx += sEarX; dz += sEarZ;
    x = mul_q15(dx, sEarCos) - mul_q15(dz, sEarSin); z = mul_q15(dx, sEarSin) + mul_q15(dz, sEarCos);
    a = x < 0 ? -x : x; b = z < 0 ? -z : z;
    if (a > b) { v = a + (b >> 2) + (b >> 3); i = 3; } else { v = b + (a >> 2) + (a >> 3); i = a >= b - (b >> 2) ? 3 : a >= b >> 1 ? 2 : a >= b >> 3 ? 1 : 0; }
    if (v >= sReach) return;
    sSide = x < 0 ? -i : i;
    i = 255 - mul_q15(v, sPer);
    v = ((u16) i * i >> 8) * 270u >> 8;
    v += 30;
    sound_on(effect, v > 240 ? 240 : v);
    sSide = 0;
}
static u8 sLevelSong, sSong, sFade, sLow;
static u16 sVol = 256;  /* the music's loudness */
static void ears(void) {
    sEarX = (s16) (gMarioState->pos[0]) - gView.x; sEarZ = (s16) (gMarioState->pos[2]) - gView.z;
    sEarSin = sine(gView.yaw); sEarCos = cosine(gView.yaw);
}
void sound_step(void) {
    u16 now = sLoop ? (u16) (sLoop - 1) | sLoopLoud : 0xFFFF, to = sFade ? 0 : sLow ? 128 : 256;
    sLoop = 0; ears();
    gAudioRandom = gAudioRandom * 5 + 0x3619;
    if (now != SND_LOOP) SND_LOOP = now;
    if (sVol != to) {
        if (sVol > to) { sVol -= sFade ? sFade : 16; if ((s16) sVol < (s16) to) sVol = to; } else { sVol += 16; if (sVol > to) sVol = to; }
        SND_SONG = sSong | (sVol > 255 ? 0 : sVol ? sVol : 1) << 8;
    }
}
void song(u8 n) {       /* another one, SONG_...; 0: the level's */
#ifndef NOSONG
    sSong = n ? n : sLevelSong;
    SND_SONG = sSong | (sVol > 255 ? 0 : sVol ? sVol : 1) << 8;
#endif
}
void song_softer(u8 who, u8 on) { if (on) sLow |= who; else sLow &= ~who; }     /* 1: the pause page, 2: a boss talks, 4: he sleeps or looks round */
void song_fades(int area) { if (kSongs[area] != sSong) sFade = 8; }        /* he goes there: fadeout_music, unless it is the same */
void sound_level(int n) { sReach = kReach[n] * 31; sPer = 7536512L / (kReach[n] * 33); sLoop = 0; sFade = sLow = 0; sVol = 256; sound_step(); sLevelSong = gDemo ? SONG_TITLE : kSongs[n]; song(0); }

void play_sound(s32 bits, f32 *pos) { if (bits >= 0) sound_on(kNumbers[(u16) (bits >> 21) & 0x380 | (u16) (bits >> 16) & 0x7F], 230); }
void stop_sound(u32 bits, f32 *pos) { if (sLoop && kNumbers[(u16) (bits >> 21) & 0x380 | (u16) (bits >> 16) & 0x7F] == (u16) (sLoop - 1)) sLoop = 0; }

/* The music calls of the decomp that are jingles over the song */
void jingle(u16 which) { SND_RING(SND_HEAD) = which | 192 << 8; SND_HEAD = SND_HEAD + 1; }
void play_music(u8 player, u16 seq, u16 fade) {
    switch ((u8) seq) { case 1: jingle(SND_JINGLE_STAR); break; case 21: jingle(SND_JINGLE_APPEARS); break; case 23: jingle(SND_JINGLE_KEY); break; case 27: jingle(SND_JINGLE_PUZZLE); break; }
}
void play_course_clear(void) { jingle(SND_JINGLE_STAR); }
/* a cap's own */
void play_cap_music(u16 seq) { song((u8) seq == 15 ? SONG_METAL : SONG_POWERUP); }
void stop_cap_music(void) { song(0); }
void play_shell_music(void) { song(SONG_POWERUP); }
void stop_shell_music(void) { song(0); }
