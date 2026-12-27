// What the SA-1 and the SNES share, in I-RAM: snes/defs.inc. The SNES jumps through a table with
// the commands. A command has 8 bytes, the first being its number.
#pragma once
#include <stdint.h>
enum
{
	CMD_NOP     = 0x00,
	CMD_VIEW    = 0x02, // 0, where its list of columns starts in bank $41: a new 3D view starts
	CMD_PATCH   = 0x04, // id, x, y: into the screen
	CMD_SPRITE  = 0x06, // id, x, y: as sprites in front of it
	CMD_SCREEN  = 0x08, // number: a full screen picture, or the status bar
	CMD_RESTORE = 0x0A, // number, x, y, w, h: part of one again
	CMD_PALETTE = 0x0C, // number
	CMD_FRAME   = 0x0E, // high byte of the view's address in bank $41, LIST_N: show it
	CMD_SOUND   = 0x10, // offset 2 from the first sound, volume
	CMD_SONG    = 0x12, // number, looping; 255 for silence
	CMD_FATAL   = 0x14, // the red screen
	CMD_KEEP    = 0x16, // the sprites of the last frame again
	CMD_LETTERS = 0x18, // how many, their address: id, x and y of sprites, 3 bytes each
};
enum { SCREEN_TITLE, SCREEN_HELP, SCREEN_WIMAP, SCREEN_FLOOR, SCREEN_STBAR };

#define SHARED(at)   (*(volatile uint16_t*)(0x3100 + (at)))
#define Q_WRITE      SHARED(0)
#define Q_READ       SHARED(2)
#define TICS         SHARED(4)
#define PAD          SHARED(6)
#define FRAMES       SHARED(8)
#define VIEWS_SHOWN  SHARED(10)
#define LIST_N       SHARED(0x2d2) // the columns for the SNES to draw: segs.S
#define LIST_DONE    SHARED(0x2d4)
#define LIST_P       SHARED(0x2d6) // the last one put there, in bank $41, downwards
#define LIST_LAST    SHARED(22) // and where there is no more room
#define QUEUE        ((volatile uint8_t*)0x3200)

// Writes here go nowhere on the console; the test runner takes them. 0 and 1: a byte of the log
// or of a trace record, 2: the end of one.
#define DEBUG_PORT(n) (*(volatile uint8_t*)(0x22F0 + (n)))
