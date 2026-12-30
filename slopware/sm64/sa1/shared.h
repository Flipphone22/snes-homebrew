// The two processors' mailbox in I-RAM; snes/defs.inc has the other half. 16 bits each, one writer each
#pragma once
#define SHARED(n) (*(volatile unsigned short *) (0x000100 + (n)))
#define VBLANKS SHARED(0)
#define PAD SHARED(2)
#define CLEARED SHARED(4)
#define SHOWN SHARED(6)
#define PALETTES SHARED(8)
#define BLOCK SHARED(10)
#define MARIO_DONE SHARED(12)
#define SND_DONE SHARED(14)
#define CLEAR_REQ SHARED(16)
#define CLEAR_AT SHARED(18)
#define CLEAR_FROM SHARED(20)
#define SHOW_REQ SHARED(22)
#define SHOW_AT(n) SHARED(24 + 2 * ((n) & 3))
#define PAL_REQ SHARED(32)
#define PAL_AT(n) SHARED(34 + 2 * (n))
#define SKY_REQ SHARED(38)
#define HUD_REQ SHARED(40)
#define BLOCK_REQ SHARED(42)
#define MARIO_REQ SHARED(44)
#define SKY_PIC SHARED(46)
#define PADS(n) ((volatile unsigned short *) 0x41BF80)[(n) & 15]        // behind the saves: what the pad was in blank n: a step reads its own time's
#define TEXT_REQ SHARED(122)
#define WIPE SHARED(126)
#define WIPES ((u8 *) 0x41AE00)     /* 461 bytes, behind the third picture */
#define METER_Y SHARED(124)      /* so many lines lower is the power meter */
#define SNOW(n) ((volatile unsigned short *) (0x000180 + 10 * ((n) & 3)))      /* game/snow.inc */
#define HUD_TEXT ((volatile unsigned char *) 0x000130)
#define SND_HEAD SHARED(96)     /* game/sound.c */
#define SND_RING(n) SHARED(98 + 2 * ((n) & 7))
#define SND_LOOP SHARED(114)
#define SND_SONG SHARED(116)
