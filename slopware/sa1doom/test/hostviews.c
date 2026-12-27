// The reference for the picture: the engine's own C on a PC, with the 3D view in SaDoom's layout and
// the same checksum of every view as platform.c prints with -DVIEW_SUM. Nothing of sa1/ is in here.
#define R_DrawColumnWall   host_wall
#define R_DrawColumnSprite host_sprite
#define R_DrawColumnFlat   host_flat
#define R_DrawFuzzColumn   host_fuzz
#define V_ClearViewWindow  host_clear
#define V_DrawLine         host_line
#include "../../ext/femto-doom/examples/host/screen.c"
#undef R_DrawColumnWall
#undef R_DrawColumnSprite
#undef R_DrawColumnFlat
#undef R_DrawFuzzColumn
#undef V_ClearViewWindow
#undef V_DrawLine
#include "globdata.h"
#include <stdio.h>
#include <stdlib.h>

static uint8_t view[54][144];
static int viewing, views;

static void put(int x, int y, uint8_t color)
{
	if (!viewing)
		memset(view, 0xEE, sizeof(view)); // what nothing is drawn to
	viewing = 1;
	if (0 <= x && x < 54 && 0 <= y && y < 144)
		view[x][y] = color;
}

void R_DrawColumnWall(const draw_column_vars_t* v)
{
	for (int y = v->yl; y <= v->yh; y++)
		put(v->x, y, v->colormap[v->source[(uint16_t)((v->texturemid >> 7) + (y - CENTER_Y) * v->fracstep) >> 9]]);
}

void R_DrawColumnSprite(const draw_column_vars_t* v)
{
	R_DrawColumnWall(v);
}

void R_DrawColumnFlat(uint8_t color, const draw_column_vars_t* v)
{
	for (int y = v->yl; y <= v->yh; y++)
		put(v->x, y, color);
}

// SaDoom's and StDoom's own noise
void R_DrawFuzzColumn(const draw_column_vars_t* v)
{
	static uint16_t noise = 0x5eed;
	int yl = v->yl < 1 ? 1 : v->yl, yh = v->yh > 142 ? 142 : v->yh;
	for (int y = yl; y <= yh; y++)
	{
		if (noise & 0x80)
			put(v->x, y, fullcolormap[6 * 256 + view[v->x][y]]);
		noise = noise * 5 + 0x3619;
		noise ^= noise >> 7;
	}
}

void V_ClearViewWindow(void)
{
	for (int x = 0; x < 54; x++)
		for (int y = 0; y < 144; y++)
			put(x, y, 0);
}

void V_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)
{
}

void I_FinishUpdate(void)
{
	if (!viewing)
		return;
	uint16_t sum = 0;
	for (int x = 0; x < 54; x++)
		for (int y = 0; y < 144; y += 2)
			sum = (uint16_t)(sum << 1 | sum >> 15) + (uint16_t)(view[x][y] | view[x][y + 1] << 8);
	const char* dir = getenv("VIEWS");
	if (dir)
	{
		char name[300];
		snprintf(name, sizeof(name), "%s/%05d.raw", dir, views);
		FILE* f = fopen(name, "wb");
		fwrite(view, 1, sizeof(view), f);
		for (int i = 0; i < _g_numsectors; i++)  // after the picture: floor, ceiling, light of each sector
		{
			int16_t r[3] = {_g_sectors[i].floorheight, _g_sectors[i].ceilingheight, _g_sectors[i].lightlevel};
			fwrite(r, 1, sizeof(r), f);
		}
		fclose(f);
	}
	fprintf(stderr, "V%04x\n", sum);
	views++;
	viewing = 0;
}
