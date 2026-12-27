// femto-doom's platform on the ST018: turns the engine's calls into commands for the SNES.
//
// Copyright (C) 2026. GPL-2.0-or-later, as the engine is.
#include <string.h>

#include "i_platform.h"
#include "doomdef.h"
#include "d_player.h"
#include "globdata.h"
#include "g_game.h"
#include "m_random.h"
#include "w_wad.h"

#include "assets.h"
#include "protocol.h"

#define IO        ((volatile uint8_t*)0x40000000)
#define IO_TX     IO[0x00]
#define IO_RX     IO[0x10]
#define IO_STATUS IO[0x20]

// The engine sees the WAD here; nothing is mapped, only offsets from it reach the SNES.
#define WAD ((const uint8_t*)0x10000000)
#define OFFSET(p) ((uint32_t)(p) & 0xffffff)

#if !defined ZONE_SIZE
#define ZONE_SIZE 8128
#endif

void tx_burst(const uint8_t* p, uint32_t n);
void rx_burst(uint8_t* p, uint32_t n);
void fetch(uint32_t offset, uint8_t* dst, uint32_t n);
extern uint32_t __bss_end[];

static uint32_t zone[(ZONE_SIZE + 3) / 4];


static void put(uint32_t byte)
{
	while (IO_STATUS & 1)
		;
	IO_TX = byte;
}


static void send3(uint32_t cmd, uint32_t a, uint32_t b, uint32_t c)
{
	const uint8_t m[4] = {cmd, a, b, c};
	tx_burst(m, 4);
}


//
// System
//

uint8_t* I_ZoneBase(uint32_t* heapSize)
{
	*heapSize = sizeof(zone);
	return (uint8_t*)zone;
}


void W_Fetch(const void* src, void* dst, uint16_t len)
{
	uint32_t offset = OFFSET(src);
	uint8_t* d = dst;
	while (len > 32)
	{
		fetch(offset, d, 32);
		offset += 32;
		d      += 32;
		len    -= 32;
	}
	if (len)
		fetch(offset, d, len);
}


static uint32_t pad;
static int32_t  tics;

static void poll_system(void)
{
	uint8_t r[4];
	put(CMD_SYS);
	rx_burst(r, 4);
	tics += (uint16_t)((r[0] | r[1] << 8) - tics);
	pad   = r[2] | r[3] << 8;
}


static int32_t start_tics;

int32_t I_GetTime(void)
{
	poll_system();
	return tics - start_tics;
}


void I_StartTic(void)
{
	// JOY1, from bit 4: R L X A, right left down up, start select Y B
	static const uint8_t keys[12] = {
		KEYD_R, KEYD_L, KEYD_B, KEYD_A, KEYD_RIGHT, KEYD_LEFT, KEYD_DOWN, KEYD_UP,
		KEYD_START, KEYD_SELECT, KEYD_B, KEYD_A};
	static uint32_t held;

	poll_system();
	uint32_t now = 0;
	for (int i = 0; i < 12; i++)
		if (pad & (16 << i))
			now |= 1 << keys[i];

	uint32_t changed = now ^ held;
	held = now;
	for (int k = 0; changed; k++, changed >>= 1)
		if (changed & 1)
		{
			event_t ev;
			memset(&ev, 0, sizeof(ev));
			ev.type  = now & (1 << k) ? ev_keydown : ev_keyup;
			ev.data1 = k;
			D_PostEvent(&ev);
		}
}


static void send_text(uint32_t cmd, const char* text)
{
	uint32_t n = 0;
	while (text[n] && n < 120)
		n++;
	put(cmd);
	put(n);
	if (n)
		tx_burst((const uint8_t*)text, n);
}


void I_Log(const char* text)
{
	send_text(CMD_LOG, text);
}


void I_Fatal(const char* message)
{
	send_text(CMD_FATAL, message);
	for (;;)
		;
}


void I_Quit(void)
{
	I_Fatal("quit");
}


//
// Sound
//

void DMX_PlaySound(const uint8_t* sound, uint8_t volume)
{
	uint32_t offset = OFFSET(sound) - OFS_DPPISTOL;
	send3(CMD_SOUND, offset, offset >> 8, volume);
}


void DMX_PlaySong(const uint8_t* song, boolean looping)
{
	static const uint32_t songs[] = OFS_SONGS;
	uint32_t n = 255;
	if (song)
		for (n = 0; n < sizeof(songs) / sizeof(songs[0]) - 2 && songs[n] != OFFSET(song); n++)
			;
	const uint8_t m[3] = {CMD_SONG, n, looping};
	tx_burst(m, 3);
}


//
// Frame
//

static boolean viewing; // the view's CMD_VIEW is out

void I_SetPalette(const uint8_t* palette)
{
	static const uint32_t palettes[] = OFS_PALETTES;
	uint32_t offset = OFFSET(palette);
	uint32_t g = 0;
	while (g < 5 && offset - palettes[g] >= 14 * 768)
		g++;
	const uint8_t m[2] = {CMD_PALETTE, g * 14 + (offset - palettes[g]) / 768};
	tx_burst(m, 2);
}


void I_FinishUpdate(void)
{
	put(CMD_FRAME);
	viewing = false;
}


void I_StartWipe(void)
{
}


void I_FinishWipe(void)
{
	I_FinishUpdate();
}


//
// The 3D view
//

static void view(void)
{
	if (!viewing)
	{
		viewing = true;
		put(CMD_VIEW);
	}
}


static void column(uint32_t cmd, const draw_column_vars_t* v, int32_t yl, int32_t yh, uint32_t light, uint32_t shift)
{
	int32_t count = yh - yl + 1;
	if (count <= 0)
		return;
	view();

	const uint32_t step   = v->fracstep;
	const uint32_t source = OFFSET(v->source);
	uint32_t frac = (uint32_t)(v->texturemid >> 7) + (uint32_t)(yh - CENTER_Y) * step;
	if (cmd == CMD_COLUMN)
	{
		const uint32_t at = VIEW_AT(v->x, yh), entry = COLUMN_ENTRY(light, count);
		const uint8_t m[8] = {cmd, at >> 8, at, entry, entry >> 8, source, source >> 8, (source >> 16) + 0xC1};
		tx_burst(m, 8);
	}
	else
	{
		const uint8_t m[8] = {cmd, v->x, yh, count, light, source, source >> 8, source >> 16};
		tx_burst(m, 8);
	}

	// The SNES takes a texel number every 128 clocks without asking whether there is one.
	if (cmd == CMD_COLUMN)
		do
		{
			put((frac & 0xffff) >> (9 + shift));
			frac -= step;
		} while (--count);
	else
	{
		static uint32_t noise = 0x5eed;
		do
		{
			put((frac & 0xffff) >> 9 | (noise & 0x80));
			frac -= step;
			noise = noise * 5 + 0x3619;
			noise ^= noise >> 7;
		} while (--count);
	}
}


static uint32_t light_of(const draw_column_vars_t* v)
{
	return (OFFSET(v->colormap) - OFS_COLORMAP) >> 8;
}


void R_DrawColumnWall(const draw_column_vars_t* v)
{
	column(CMD_COLUMN, v, v->yl, v->yh, light_of(v), TEXTURE_SHIFT);
}


void R_DrawColumnSprite(const draw_column_vars_t* v)
{
	column(CMD_COLUMN, v, v->yl, v->yh, light_of(v), 0);
}


void R_DrawFuzzColumn(const draw_column_vars_t* v)
{
	column(CMD_FUZZ, v, v->yl < 1 ? 1 : v->yl, v->yh > VIEW_WINDOW_HEIGHT - 2 ? VIEW_WINDOW_HEIGHT - 2 : v->yh, 6, 0);
}


void R_DrawColumnFlat(uint8_t color, const draw_column_vars_t* v)
{
	int32_t count = v->yh - v->yl + 1;
	if (count <= 0)
		return;
	view();
	const uint32_t at = VIEW_AT(v->x, v->yh);
	const uint8_t m[5] = {CMD_FLAT, at >> 8, at, 2 * count, color};
	tx_burst(m, 5);
}


void V_ClearViewWindow(void)
{
	view();
	put(CMD_CLEAR);
}


void V_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)
{
	int dx  = x1 < x0 ? x0 - x1 : x1 - x0, sx = x0 < x1 ? 1 : -1;
	int dy  = y1 < y0 ? y1 - y0 : y0 - y1, sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;
	int x = x0, y = y0;

	view();
	for (;;)
	{
		if ((uint32_t)x < VIEW_WINDOW_WIDTH && (uint32_t)y < VIEW_WINDOW_HEIGHT)
			send3(CMD_PIXEL, x, y, color);
		if (x == x1 && y == y1)
			break;
		int e2 = 2 * err;
		if (e2 >= dy) { err += dy; x += sx; }
		if (e2 <= dx) { err += dx; y += sy; }
	}
}


//
// Pictures. build_assets.py put a number into the upper word of columnofs[0].
//

static void draw_patch(int32_t x, int32_t y, const patch_t* patch, boolean scaled)
{
	struct { int16_t w, h, left, top; uint16_t column, id; } p;
	W_Fetch(patch, &p, sizeof(p));
	x -= p.left;
	y -= p.top;
	int32_t w = p.w, h = p.h;
	if (scaled)
	{
		x = x * SCREEN_WIDTH / 320;
		y = y * SCREEN_HEIGHT / 200;
		w = w * SCREEN_WIDTH / 320;
		h = h * SCREEN_HEIGHT / 200;
	}
	if (!p.id || x < 0 || y < 0 || x + w > SCREEN_WIDTH || y + h > SCREEN_HEIGHT)
		return;

	// The menu and messages float in front as sprites; the finale's text is too long for that.
	boolean sprite = (p.id & 0x100) && _g_gamestate != GS_FINALE;
	send3(sprite ? CMD_SPRITE : CMD_PATCH, p.id, x, y);
}


void V_DrawPatchScaled(int16_t x, int16_t y, const patch_t* patch)
{
	draw_patch(x, y, patch, true);
}


void V_DrawPatchNotScaled(int16_t x, int16_t y, const patch_t* patch)
{
	draw_patch(x, y, patch, false);
}


static uint32_t screen_of(uint32_t offset)
{
	return offset - OFS_TITLEPIC < 38400 ? SCREEN_TITLE
	     : offset - OFS_HELP2    < 38400 ? SCREEN_HELP
	     : offset - OFS_WIMAP0   < 38400 ? SCREEN_WIMAP
	     : offset - OFS_STBAR    <  7680 ? SCREEN_STBAR : SCREEN_FLOOR;
}


static void screen(uint32_t n)
{
	const uint8_t m[2] = {CMD_SCREEN, n};
	tx_burst(m, 2);
}


void V_DrawBackground(const uint8_t* tile)
{
	(void)tile;
	screen(SCREEN_FLOOR);
}


void V_DrawRaw(uint32_t offset, const uint8_t* pixels, uint32_t length)
{
	(void)offset;
	(void)length;
	screen(screen_of(OFFSET(pixels)));
}


void V_DrawRawRect(const uint8_t* pixels, int16_t x, int16_t y, int16_t w, int16_t h)
{
	if (w <= 0 || h <= 0)
		return;
	const uint8_t m[6] = {CMD_RESTORE, screen_of(OFFSET(pixels)), x, y, w, h};
	tx_burst(m, 6);
}


//
// Tests: DEMO_TEST is the demo's name. A record per tic, as tests/headless traces.
//

#if defined DEMO_TEST
static void trace_tic(void)
{
	static int32_t last = -1;
	if (!_g_demoplayback || _g_gamestate != GS_LEVEL || !_g_player.mo || _g_gametic == last)
		return;
	last = _g_gametic;
	const mobj_t* mo = _g_player.mo;
	const uint32_t* s = __bss_end;
	while (*s == 0xA5A5A5A5)
		s++;
	int32_t r[10] = {_g_leveltime, mo->x, mo->y, mo->angle, _g_player.health, _g_player.killcount,
		_g_player.itemcount, _g_player.secretcount, P_RandomIndex(), 0xE0004000 - (uint32_t)s};
	put(CMD_DEBUG);
	put(sizeof(r));
	tx_burst((const uint8_t*)r, sizeof(r));
}
#endif


int main(void)
{
	poll_system();
	start_tics = tics;
	W_SetWad(WAD);
#if defined DEMO_TEST
	static const char* const argv[] = {"doom", "-timedemo", DEMO_TEST, DEMO_ARGS};
	D_DoomInit(sizeof(argv) / sizeof(argv[0]), argv);
#else
	static const char* const argv[] = {"doom"};
	D_DoomInit(1, argv);
#endif
#if defined WARP_TEST
	int32_t  steps = 0;
	boolean left = false;
#endif
	for (;;)
	{
		D_DoomStep();
#if defined DEMO_TEST
		trace_tic();
#endif
#if defined WARP_TEST
		if (++steps == 5)
			G_DeferedInitNew(sk_medium);
		if (!left && _g_gamestate == GS_LEVEL && _g_leveltime > 105)
		{
			left = true;
			_g_gamemap = WARP_TEST;
			G_ExitLevel();
		}
#endif
	}
}
