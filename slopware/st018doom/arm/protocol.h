// ARM to SNES commands. Even numbers: the SNES jumps through a table with them.
// The arguments follow as one burst, which the SNES reads without polling.
#pragma once
enum
{
	CMD_NOP     = 0x00,
	CMD_FETCH   = 0x02, // offset 3, length up to 255; answers with the bytes
	CMD_SYS     = 0x04, // answers tics 2, pad 2
	CMD_COLUMN  = 0x06, // VIEW_AT high, low, COLUMN_ENTRY low, high, SNES address 3; then count texel numbers,
	                    // bottom up
	CMD_FLAT    = 0x08, // VIEW_AT high, low, 2 * count, colour
	CMD_FUZZ    = 0x0A, // as COLUMN; bit 7 of a texel number leaves the pixel alone
	CMD_VIEW    = 0x0C, // a new 3D view starts; waits until the last one is in VRAM
	CMD_CLEAR   = 0x0E, // clears the view
	CMD_PIXEL   = 0x10, // x, y, colour in the view
	CMD_PATCH   = 0x12, // id, x, y: into the screen
	CMD_SPRITE  = 0x14, // id, x, y: as sprites in front of it
	CMD_SCREEN  = 0x16, // number: a full screen picture, or the status bar
	CMD_RESTORE = 0x18, // number, x, y, w, h: part of one again
	CMD_PALETTE = 0x1A, // number
	CMD_FRAME   = 0x1C, // show it
	CMD_SOUND   = 0x1E, // offset 2 from the first sound, volume
	CMD_SONG    = 0x20, // number, looping; 255 for silence
	CMD_LOG     = 0x22, // length, text
	CMD_FATAL   = 0x24, // length, text
	CMD_TRAP    = 0x26,
	CMD_DEBUG   = 0x28, // length, bytes: for test scripts
	CMD_FETCHN  = 0x30, // + 2 n, n = 1 to 36: SNES bank, high, low byte of the address less 36 - n;
	                    // answers with n bytes
};
// Addresses on the SNES: a pixel of the view buffer, and the loop for a light and a count
#define VIEW_AT(x, y)              (0x0A00 + (x) * 64 + (y))
#define COLUMN_ENTRY(light, count) ((light) * (64 * 11 + 3) + (64 - (count)) * 11)

enum { SCREEN_TITLE, SCREEN_HELP, SCREEN_WIMAP, SCREEN_FLOOR, SCREEN_STBAR };
