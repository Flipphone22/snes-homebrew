// femto-doom's platform on the SA-1: draws the 3D view into BW-RAM and queues the rest for the SNES.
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

// The WAD, straight in the ROM
#define WAD       ((const uint8_t*)0xC10000)
#define OFFSET(p) ((uint32_t)((const uint8_t*)(p) - WAD))

#define ZONE_SIZE 20480
static uint8_t zone[ZONE_SIZE] __attribute__((section(".mos.dbr.noinit.zone"), aligned(4)));

// Three pictures of the 3D view: rows 0 to 127 by columns of 128 bytes, the top first, and from $1C00
// on the 16 rows below them, by columns of 32 bytes, of which the columns from 32 on have the second half
#define VIEW_BYTES 0x4000
#define VIEW_USED  0x2000
#define VIEW(n) ((uint8_t*)(0x410000 + (uint32_t)(n) * VIEW_BYTES))
#define VIEW_LIST(n) (uint16_t)(0xCC00 + (n) * 0xC00) // the list for the SNES, downwards
#define VIEWS   3 // link.ld leaves them free
uint8_t* view_at;

static int16_t sprites_n, letters_n, kept_n; // sprites since the view began, letters among them, and all if letters last time

static void queue(uint8_t cmd, uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint8_t e)
{
	uint8_t at = Q_WRITE;
	while ((uint8_t)(at + 8) == (uint8_t)Q_READ)
		;
	volatile uint8_t* q = QUEUE + at;
	q[0] = cmd;
	q[1] = a;
	q[2] = b;
	q[3] = c;
	q[4] = d;
	q[5] = e;
	Q_WRITE = (uint8_t)(at + 8);
}


//
// System
//

uint8_t* I_ZoneBase(uint32_t* heapSize)
{
	*heapSize = sizeof(zone);
	return zone;
}


// The SNES may be writing it just now.
static uint16_t shared(volatile uint16_t* p)
{
	uint16_t v = *p;
	for (;;)
	{
		uint16_t w = *p;
		if (w == v)
			return v;
		v = w;
	}
}


static int32_t tics;

static void poll_system(void)
{
	tics += (uint16_t)(shared(&TICS) - (uint16_t)tics);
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
	static uint16_t held;

	static uint16_t lastpad;
	uint16_t pad = shared(&PAD);
	if (pad == lastpad)
		return;
	lastpad = pad;
	uint16_t now = 0;
	for (int8_t i = 0; i < 12; i++)
		if (pad & (16 << i))
			now |= 1 << keys[i];

	uint16_t changed = now ^ held;
	held = now;
	for (int8_t k = 0; changed; k++, changed >>= 1)
		if (changed & 1)
		{
			event_t ev;
			memset(&ev, 0, sizeof(ev));
			ev.type  = now & (1 << k) ? ev_keydown : ev_keyup;
			ev.data1 = k;
			D_PostEvent(&ev);
		}
}


void I_Log(const char* text)
{
	while (*text)
		DEBUG_PORT(0) = *text++;
}


// I_Fatal is in crt0.S.
void fatal_report(const char* message)
{
	I_Log("FATAL ");
	I_Log(message);
	I_Log("\n");
	queue(CMD_FATAL, 0, 0, 0, 0, 0);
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
	queue(CMD_SOUND, offset, offset >> 8, volume, 0, 0);
}


void DMX_PlaySong(const uint8_t* song, boolean looping)
{
	static const uint32_t songs[] = OFS_SONGS;
	uint32_t n = 255;
	if (song)
		for (n = 0; n < sizeof(songs) / sizeof(songs[0]) - 2 && songs[n] != OFFSET(song); n++)
			;
	queue(CMD_SONG, n, looping, 0, 0, 0);
}


//
// Frame
//

boolean  viewing;    // this frame has a view
uint16_t views;      // finished ones

void I_SetPalette(const uint8_t* palette)
{
	static const uint32_t palettes[] = OFS_PALETTES;
	uint32_t offset = OFFSET(palette);
	uint32_t g = 0;
	while (g < 5 && offset - palettes[g] >= 14 * 768)
		g++;
	queue(CMD_PALETTE, g * 14 + (offset - palettes[g]) / 768, 0, 0, 0, 0);
}


// Until the SNES has drawn all columns
static void list_wait(void)
{
	while (shared(&LIST_DONE) != LIST_N)
		;
}


#define PIECE 128 // rows of a run at most: segs.S
static uint16_t place(int16_t x, int16_t y)
{
	return (uint16_t)(uint32_t)view_at + (uint16_t)x * VIEW_WINDOW_HEIGHT + y;
}


// Tests: a checksum of every view to the log
static void view_sum(void)
{
#if defined VIEW_SUM
	list_wait();
	uint16_t sum = 0;
	for (int16_t x = 0; x < VIEW_WINDOW_WIDTH; x++)
		for (int16_t y = 0; y < VIEW_WINDOW_HEIGHT; y += 2)
			sum = (sum << 1 | sum >> 15) + *(const uint16_t*)((const uint8_t*)0x410000 + place(x, y));
	static const char digits[] = "0123456789abcdef";
	DEBUG_PORT(0) = 'V';
	DEBUG_PORT(0) = digits[sum >> 12];
	DEBUG_PORT(0) = digits[sum >> 8 & 15];
	DEBUG_PORT(0) = digits[sum >> 4 & 15];
	DEBUG_PORT(0) = digits[sum & 15];
	DEBUG_PORT(0) = '\n';
#endif
}


void I_FinishUpdate(void)
{
	if (viewing)
		view_sum();
	const uint16_t n = LIST_N;
	kept_n = sprites_n == letters_n ? letters_n : 0;
	queue(CMD_FRAME, (uint32_t)view_at >> 8, n, n >> 8, 0, 0);
	if (viewing)
		views++;
	viewing = false;
	DEBUG_PORT(3) = 0;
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

uint16_t viewbuffer; // wall.S

static void view(void)
{
	if (viewing)
		return;
	viewing = true;
	// Three buffers: one is shown or on its way, one may wait behind it, one is drawn to.
	while ((uint16_t)(views - shared(&VIEWS_SHOWN)) >= VIEWS)
		;
	viewbuffer = viewbuffer == VIEWS - 1 ? 0 : viewbuffer + 1;
	view_at = VIEW(viewbuffer);
	LIST_P = VIEW_LIST(viewbuffer);
	LIST_LAST = VIEW_LIST(viewbuffer) - 0xC00;
	sprites_n = letters_n = 0;
	queue(CMD_VIEW, 0, 0, VIEW_LIST(viewbuffer) >> 8, 0, 0);
	LIST_N = (LIST_N + 7) & ~7; // as the SNES does now: so its list wraps where it looks at the queue anyway
#if defined VIEW_SUM
	memset(view_at, 0xEE, VIEW_USED); // shows what nothing is drawn to
#endif
}


// draw.S: to is where the lowest pixel goes in bank $41, or a shadow's highest
void sa1_column(uint16_t frac, uint16_t step, uint16_t count, const uint8_t* source, const uint8_t* colormap, uint16_t to);

#define BLOCK (uint16_t)(8 + viewbuffer * 2)


void sa1_view(void)
{
	view();
	SEGLOOP.block = BLOCK;
}


void R_DrawColumnWall(const draw_column_vars_t* v)
{
	int16_t count = v->yh - v->yl + 1;
	if (count <= 0)
		return;
	view();
	const uint16_t step = v->fracstep;
	int16_t yh = v->yh;
	uint16_t frac = (uint16_t)(v->texturemid >> 7) + (uint16_t)((uint16_t)(yh - CENTER_Y) * step);
	const int16_t n = count - PIECE;
	if (n > 0)
	{
		sa1_column(frac, -step, n, v->source, v->colormap, place(v->x, yh));
		count -= n;
		((volatile uint16_t*)0x000500)[v->x] = LIST_N;
		yh   -= n;
		frac -= (uint16_t)n * step;
	}
	sa1_column(frac, -step, count, v->source, v->colormap, place(v->x, yh));
	((volatile uint16_t*)0x000500)[v->x] = LIST_N; // LASTOF: segs.S
}


void R_DrawColumnSprite(const draw_column_vars_t* v)
{
	R_DrawColumnWall(v);
}


void R_DrawFuzzColumn(const draw_column_vars_t* v)
{
	int16_t yl = v->yl < 1 ? 1 : v->yl;
	const int16_t yh = v->yh > VIEW_WINDOW_HEIGHT - 2 ? VIEW_WINDOW_HEIGHT - 2 : v->yh;
	view();
	while (yl <= yh)
	{
		const int16_t last = yh - yl >= PIECE ? yl + PIECE - 1 : yh;
		sa1_column(0, 0, last - yl + 1, 0, 0, place(v->x, yl));
		yl = last + 1;
		((volatile uint16_t*)0x000500)[v->x] = LIST_N;
	}
}


void R_DrawColumnFlat(uint8_t color, const draw_column_vars_t* v)
{
	view();
	for (int16_t y = v->yl; y <= v->yh; y++)
		((uint8_t*)0x410000)[place(v->x, y)] = color;
}


void V_ClearViewWindow(void)
{
	view();
	memset(view_at, 0, VIEW_USED);
}


void V_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)
{
	int16_t dx  = x1 < x0 ? x0 - x1 : x1 - x0, sx = x0 < x1 ? 1 : -1;
	int16_t dy  = y1 < y0 ? y1 - y0 : y0 - y1, sy = y0 < y1 ? 1 : -1;
	int16_t err = dx + dy;
	int16_t x = x0, y = y0;

	view();
	for (;;)
	{
		if ((uint16_t)x < MAP_WIDTH && (uint16_t)y < VIEW_WINDOW_HEIGHT)
			((uint8_t*)0x410000)[place(x >> 1, y)] = color; // the map has 108 columns
		if (x == x1 && y == y1)
			break;
		int16_t e2 = 2 * err;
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
	memcpy(&p, patch, sizeof(p));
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
	sprites_n += sprite;
	queue(sprite ? CMD_SPRITE : CMD_PATCH, p.id, x, y, 0, 0);
}


void V_DrawPatchScaled(int16_t x, int16_t y, const patch_t* patch)
{
	draw_patch(x, y, patch, true);
}


void V_DrawPatchNotScaled(int16_t x, int16_t y, const patch_t* patch)
{
	draw_patch(x, y, patch, false);
}


// The HUD's message (hu_stuff.c): where a letter goes, once; then drawing it. Only within a level.
typedef struct { uint16_t id; int16_t x, y; } placed_t;

boolean V_PlacePatch(int16_t x, int16_t y, const patch_t* patch, placed_t* to)
{
	struct { int16_t w, h, left, top; uint16_t column, id; } p;
	memcpy(&p, patch, sizeof(p));
	x -= p.left;
	y -= p.top;
	to->id = p.id;
	to->x  = x;
	to->y  = y;
	return p.id && x >= 0 && y >= 0 && x + p.w <= SCREEN_WIDTH && y + p.h <= SCREEN_HEIGHT;
}


void V_DrawPlaced(const placed_t* p)
{
	sprites_n += 100;	// not to be kept
	queue(p->id & 0x100 ? CMD_SPRITE : CMD_PATCH, p->id, p->x, p->y, 0, 0);
}


// All of a message's letters. The SNES still has them if they were the last frame's only sprites.
// Otherwise it finds them in a list that stays as long as the view's buffer; a command for each
// would fill the queue.
#define LETTERS 64
static uint8_t letters[VIEWS][LETTERS * 3];

static boolean list_letters(const placed_t* p, int16_t n)
{
	if (!viewing || letters_n || n > LETTERS)
		return false;
	uint8_t* const list = letters[viewbuffer];
	uint8_t* to = list;
	for (int16_t i = 0; i < n; i++, p++, to += 3)
	{
		if (!(p->id & 0x100))
			return false;
		to[0] = p->id;
		to[1] = p->x;
		to[2] = p->y;
	}
	const uint32_t at = (uint32_t)list;
	queue(CMD_LETTERS, n, at, at >> 8, at >> 16, 0);
	return true;
}

void V_DrawLetters(const placed_t* p, int16_t n)
{
	if (!n)
		return;
	if (viewing && !sprites_n && kept_n == n)
		queue(CMD_KEEP, 0, 0, 0, 0, 0);
	else if (!list_letters(p, n))
		for (int16_t i = 0; i < n; i++, p++)
		{
			if (!(p->id & 0x100))
				sprites_n += 100;
			queue(p->id & 0x100 ? CMD_SPRITE : CMD_PATCH, p->id, p->x, p->y, 0, 0);
		}
	sprites_n += n;
	letters_n += n;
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
	kept_n = 0;
	sprites_n += 100;
	queue(CMD_SCREEN, n, 0, 0, 0, 0);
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
	queue(CMD_RESTORE, screen_of(OFFSET(pixels)), x, y, w, h);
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
	int32_t r[10] = {_g_leveltime, mo->x, mo->y, mo->angle, _g_player.health, _g_player.killcount,
		_g_player.itemcount, _g_player.secretcount, P_RandomIndex(), 0};
	for (uint8_t i = 0; i < sizeof(r); i++)
		DEBUG_PORT(1) = ((const uint8_t*)r)[i];
	DEBUG_PORT(2) = 0;
}
#endif


int main(void)
{
	memset(VIEW(0), 0, VIEW_BYTES);
	memset(VIEW(1), 0, VIEW_BYTES);
	memset(VIEW(2), 0, VIEW_BYTES);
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
