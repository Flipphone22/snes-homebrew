/* The picture: the levels' polygons in the order that tools/build_world.c worked out for the camera's
 * cell, flat. This is the reference on the PC; render.S does the same, to the pixel, on the SA-1.
 *
 * World units; 16 bit factors and the upper halves of products throughout. The camera's x and y are
 * scaled so that the screen is |x| <= z / 2, |y| <= z * 46 / 128: a focal length of 128 pixels.
 * On the screen: 1/16 pixels; edges: 1/256 pixels a line. */
#include "render.h"
#include "rom.h"
#include "items.h"
#include "mariomodel.h"
#include "mariohead.h"
#define SHADOW 255

#define NEAR 64
#define OC_LEFT 1
#define OC_RIGHT 2
#define OC_TOP 4
#define OC_BOTTOM 8
#define OC_NEAR 16
#define OC_WIDE 32      /* too far outside to be projected */
#define OC_FAR 0x3C0     /* the four sides again: outside by an eighth of the screen or so */
#define MAXPTS 16
#define VERTS 2336      /* as in sa1/render.S, tools/lists.c and tools/objects.py */
#define POLYS 2080      /* sa1/render.S: render_skip */
#define SEEN (VERTS + STAMPS + SLOTS)
#define OC_BEFORE 0x400 /* not further away than all that moves */
#define HIDDEN 0x7000   /* in render_skip: never its turn; flat pictures: always so, + 1 gone, + 2 in another room */
#define LONGEST 767     /* list: tools/lists.c */
#define STAMPS 15       /* the stamps are 4 bits: every one is cleared in time */
#define SKIP 4          /* a polygon that far outside is looked at every so many pictures; 2 while turning */

struct Poly { u8 n, color; s16 nx, ny, nz; u16 v[4]; s16 d; u16 map; }; /* d: normal * a corner; map: 0 or 1 + where, in the level's maps */
struct Vert { s16 x, y, z, zero; };
struct Seen { s16 sx, sy, z; u16 oc; }; /* outcode + stamp * 4096 */

#define render_verts ((const struct Vert *) ROM(0x43B700)) /* the end of that bank: tools/squeeze.c puts them there */
static const struct Vert *sVerts;
static const struct Poly *sPolys;
static const s16 *sCells;
static const u8 *sLists;
#ifdef ON_PC
static struct Seen sSeen[SEEN];
static u16 render_skip[POLYS + 1];
static s16 sSpace[SLOTS][3];    /* the camera's x, y, z of a mesh's corners */
#else /* sa1/render.S draws; its variables are in I-RAM */
extern struct Seen render_seen[SEEN];
extern u16 render_skip[POLYS + 1];        /* polygons: the picture in which it is their turn again */
void render_list(void);
#define sSeen render_seen
extern void texture_tail(void);
#define RV(n) (*(volatile s16 *) (0x000200 + (n)))
#endif
static u16 sStamp, sFrame, sNow, sNext;
static int sCorners;        /* the level's */
#ifndef ON_PC
static u16 sPart;           /* a 15th of them */
#endif
static u16 sCell, sSector;  /* what sDraw is for: the list's place, 0: nothing; the sixth of the horizon */
#ifdef ON_PC
static u16 sDraw[LONGEST + 1];
#endif
/* sDraw: 2 * polygon, in their order; FFFF at the end */
static struct View V;
static int sSame;           /* the camera has not moved */
static s16 M[3][3];
static u8 *sPicture;

/* Textures: one step for a whole polygon, as on the PlayStation. A texture's period is 65536 as a coordinate; two in a word: v, 1/128
 * each, and u, 1/256 each. The highest 5, 4, 3 or 2 bits of them say which texel of 32, 16, 8 or 4 in a row, whichever suits the size on the
 * screen (game/items.c, load_textures()). The places of the texels of a line are the same for all lines but for the one it begins
 * with, so sa1/texture.h writes code for a polygon that only loads and stores them; here it is a table */
#include "depths.h"
struct Map { s16 g[2][3]; u16 at[2], slot, low; };   /* tools/build_world.c */
#ifdef TEXTURE_DEPTH
#undef DEPTHS
#define DEPTHS { TEXTURE_DEPTH, [1 ... 44] = TEXTURE_DEPTH }
#undef GROUNDS
#define GROUNDS DEPTHS
#else
#define TEXTURE_DEPTH 4000  /* twice the depth up to which polygons have textures */
#endif
int texture_depth = TEXTURE_DEPTH;
#ifndef ON_PC
extern u16 render_ground;
#endif
static s16 sThingsFar; static u16 sThings;             /* and for what moves: it has few faces, and is what one looks at */
int texture_ground;             /* the same for what lies flat, further: it is most of what is seen (0: texture_depth) */
#ifdef ON_PC
static const u8 *sMaps;
int fine_from = 1536;     /* 1/65536 periods for a pixel: from here on 16 texels in a row (and so on, twice that each time) */
#endif
static s16 R[3][3];         /* the camera's axes, Q14, by which a direction on the screen becomes one in the world */
/* R's rows by M's, Q15: only the ratio of the three counts. For the shapes with textures of their own: draw_mesh */
#ifdef ON_PC
static s16 render_rows[3];
#else
extern s16 render_rows[5];          /* and how far their textures reach */
#endif
#ifndef TEXTURES
#define TEXTURES 1
#endif
u8 render_textures = TEXTURES;

static const s16 *kZ, *kDY, *kSteep, *kSines;

#include "mul.h"
#define hi mul_hi
#define q15 mul_q15
s16 sine(u16 a) { return kSines[a >> 4]; }

static s16 sRock, sRocked;
static struct { u16 at; u8 look; } sLooked[2] __attribute__((section(".mos.far.noinit")));        /* render_looks */
static void rock_new(void);
static s16 sWater, sPolyCount;
#ifdef ON_PC
static u16 sWet[24], sWetAt[96];
#else
#define sWetAt ((u16 *) 0x413C00)       /* behind his rows, too */
#define sWet ((u16 *) 0x413CC0)
#endif
static u8 sWets, sFlows, sFlowed;     /* the water that has moved: 2 * its polygons' numbers */
static u8 sOver;
static u16 sLastMap;     /* whose sums T has */
static s16 sFarthest;           /* 65536 * 2048 / (8 * the depth at which cut() ends textures) */
#ifdef ON_PC
int gMock[3];    /* test/pc_view.c, FINE=from,walls,ground */
#endif

static void render_heads_none(void);
static u8 sSpecksMost = SPECKS;
#ifndef ON_PC
static u16 sSpecksAt;           /* from 413F00, behind Mario's rows (sa1/actors.h: SPECK; game/objects.c: KEPT), or that far on */
#endif
void render_level(int n) {
    static const u16 counts[] = ROM_POLY_COUNTS;
    static const u32 pvs[] = ROM_PVS_ALL;
    static const u16 corners[] = ROM_VERT_COUNTS;
    int i;
    sSpecksMost = CROWDED(n) ? SPECKS_MANY : SPECKS;
#ifndef ON_PC
    sSpecksAt = CROWDED(n) ? SPECKS_THERE - 0x413F00 : 0;
#endif
    { static const u16 depths[] = DEPTHS; texture_depth = depths[n]; }
    { static const u16 grounds[] = GROUNDS; texture_ground = grounds[n]; }
#ifdef ON_PC
    if (gMock[0]) { fine_from = gMock[0]; texture_depth = gMock[1]; texture_ground = gMock[2]; }
#endif
    sThings = 4000; sThingsFar = 33554432 / 4000;
    sFarthest = texture_ground < 1025 ? 32767 : 33554432 / texture_ground;      /* walls are never cut: they are near or not */
#ifndef ON_PC
    RV(0x3D4) = sFarthest;
#endif
    sVerts = render_verts; sPolys = (const struct Poly *) gItems[ITEM_POLYS]; sCells = (const s16 *) gItems[ITEM_CELLS]; sCell = 0; sCorners = corners[n]; sLists = ROM(pvs[n]);
#ifdef ON_PC
    sMaps = gItems[ITEM_MAPS];
#endif
    kZ = ROM(ROM_ZTABLE); kDY = ROM(ROM_DYTABLE); kSteep = ROM(ROM_STEEP); kSines = ROM(ROM_SINES);
    for (i = 0; i < VERTS; i++) sSeen[i].oc = 0;
    for (i = 0; i < POLYS; i++) render_skip[i] = 0;
    sStamp = 0; render_spin = 32767;
    sLooked[0].look = sLooked[1].look = 255; render_heads_none();
    sRock = sRocked = 0; if (n == 6) rock_new();
    sOver = 0; sWater = 32767; sWets = sFlows = sFlowed = 0;
    for (i = 0; i < counts[n]; i++) if (sPolys[i].n & 16) sWater = ((const struct Vert *) ((const u8 *) sVerts + sPolys[i].v[0]))->y;
    sPolyCount = i;
    render_marks(0, POLYS, 0); render_actors_begin();
    sFrame = 16;
#ifndef ON_PC
    sPart = sCorners / STAMPS + 1;
    RV(0x3C0) = (u32) render_slots; RV(0x3C2) = (u32) render_slots >> 16;
    RV(0x370) = (u32) gItems[ITEM_MAPS]; RV(0x372) = (u32) gItems[ITEM_MAPS] >> 16; RV(0x330) = 0x42;
    for (i = 0; i < 64; i++) {                  /* texture.h: lda 0, y; pha; pha, 64 times; jml texture_tail */
        volatile u8 *to = (volatile u8 *) (0x0005DC + 5 * i);
        to[0] = 0xB9; to[3] = to[4] = 0x48;
    }
    *(volatile u32 *) 0x00071C = 0x4C | (u32) texture_tail << 8;
    {
        static const u8 fields[14] = { 0, 2, 4, 6, 8, 10, 12, 14, 0, 0, 0, 0, 16, 12 };
        for (i = 0; i < 14; i++) {
            u32 a = (u32) sPolys + fields[i];
            RV(0x1E + 3 * i) = a;
            *(volatile u8 *) (0x000200 + 0x20 + 3 * i) = a >> 16;
        }
    }
#endif
}

#ifndef ON_PC
extern u16 render_old[2];
void render_forget(void);       /* sSeen's outcodes between these places, and up to 7 more */
#endif
static void new_stamp(void) {
#ifdef ON_PC
    struct Seen *s;
    int i;
#endif
    if (++sStamp > STAMPS) sStamp = 1;
    /* each part once in STAMPS pictures: before its stamps come again */
#ifdef ON_PC
    s = &sSeen[(sStamp - 1) * (sCorners / STAMPS + 1)];
    for (i = 0; i < sCorners / STAMPS + 1; i++, s++) s->oc = 0;
#else
    render_old[0] = (sStamp - 1) * sPart * 8;
    render_old[1] = render_old[0] + sPart * 8;
    render_forget();
#endif
}

#define CORNER(p, k) ((const struct Vert *) ((const u8 *) sVerts + (p)->v[k]))
static u8 is_wet(u16 i) { u8 k; for (k = 0; k < sWets; k++) if (sWet[k] == i << 1) return 1; return 0; }

/* From above the water nothing of what is below it is seen: tools/lists.c's 32. If it is no longer where it was, that is looked at here, and from below
 * nothing of what is above it. HIDDEN + 4: because of this */
s16 render_wet_from;            /* only the sheets from this x on */
/* Water that is seen through from above, every other point of it is left out: while Mario swims, else it is opaque and what is below it costs nothing */
u8 render_clear, render_fancy, render_solid;    /* fancy: always; solid: never */
u8 render_veil;                 /* what is below it has no textures then: half of its points are covered */
void render_water_clear(u8 clear) { clear = (clear | render_fancy) && !render_solid; if (clear != render_clear) { render_clear = clear; sFlows = 1; } }
static void water_side(void) {
    int i; u8 over = V.y > sWater;
    { u8 veil = over && render_clear && !render_fancy; if (veil != render_veil) { render_veil = veil; sSector = 255; } }
    if (over == sOver && !sFlows) return;
    sOver = over; sFlows = 0;
    if (sWets) sSector = 255;   /* water_first again */
    for (i = 0; i < sPolyCount; i++) {
        const struct Poly *p = &sPolys[i];
        u8 hide;
        if (over && render_clear && !is_wet(i)) hide = 0;
        else if (!sWets) hide = over && p->n & 32;
        else if (is_wet(i)) hide = sWater == -32767;
        else {
            u8 k, n = p->n & 15;
            for (k = 0; k < n && (CORNER(p, k)->y <= sWater) == over; k++) {}
            hide = k == n;
        }
        if (hide) { if (render_skip[i] < HIDDEN) render_skip[i] = HIDDEN + 4; }
        else if (render_skip[i] == HIDDEN + 4) render_skip[i] = 0;
    }
}

/* The water that was at `was` when the level began is at y now, -32767: it is gone. rest: without its waves. most: look again at what it hides. The level's polygons are in RAM then,
 * and these have corners of their own: tools/lists.c, tools/squeeze.c */
static u8 sWetCorners; static s16 sWaterAt;  /* their corners; it has moved, to there */
void render_water(s16 was, s16 y, s16 rest, u8 most) {
    int i; u8 k, j;
    if (!sWets) {
        for (sSector = 255, sWetCorners = 0, i = 0; i < sPolyCount && sWets < 24; i++) if (sPolys[i].n & 64 && sPolys[i].ny == 16384 && CORNER(&sPolys[i], 0)->y == was && CORNER(&sPolys[i], 0)->x >= render_wet_from) {
            sWet[sWets++] = i << 1;
            for (k = 0; k < (sPolys[i].n & 15); k++) { for (j = 0; j < sWetCorners && sWetAt[j] != sPolys[i].v[k]; j++) {} if (j == sWetCorners) sWetAt[sWetCorners++] = sPolys[i].v[k]; }
        }
        sWaterAt = -32767;
    }
    if (y != -32767 && y != sWaterAt) { sWaterAt = y; sFlowed = 1; }
    sWater = y == -32767 ? y : rest;
    if (most) sFlows = 1;
}
static __attribute__((noinline)) void water_moves(void) { /* once a picture, however many steps the game made: only these corners are new, not the level's */
    u8 i;
    sFlowed = 0;
    for (i = 0; i < sWetCorners; i++) { u16 at = sWetAt[i]; ((struct Vert *) ((u8 *) render_verts + at))->y = sWaterAt; ((struct Seen *) ((u8 *) sSeen + at))->oc = 0; }
    for (i = 0; i < sWets; i++) ((struct Poly *) &sPolys[sWet[i] >> 1])->d = (sWaterAt >> 2) - 1;
}
/* the ship in Jolly Roger Bay rocks: its corners turn round 820, 2375; where they were at rest is kept in what tools/squeeze.c leaves free */
#ifdef ON_PC
static s16 sRest[ROM_SHIP_CORNERS][2];
#else
#define sRest ((s16 (*)[2]) ((const u32 []) ROM_HOLE_ALL)[6])
#endif
void render_rock(s16 pitch) { sRock = pitch; }
static void rock_new(void) {
    struct Vert *v = (struct Vert *) render_verts + ROM_SHIP_FROM; s16 (*b)[2] = sRest; u8 i;
    for (i = 0; i < ROM_SHIP_CORNERS; i++, v++, b++) { b[0][0] = v->y - 820; b[0][1] = v->z - 2375; }
}
#ifdef ON_PC
static __attribute__((noinline)) void rock(void) {
    struct Vert *v = (struct Vert *) render_verts + ROM_SHIP_FROM; struct Seen *w = (struct Seen *) sSeen + ROM_SHIP_FROM; s16 (*b)[2] = sRest, s = sine(sRock), c = cosine(sRock); u8 i;
    sRocked = sRock;
    for (i = 0; i < ROM_SHIP_CORNERS; i++, v++, w++, b++) { v->y = 820 + q15(b[0][0], c) - q15(b[0][1], s); v->z = 2375 + q15(b[0][0], s) + q15(b[0][1], c); w->oc = 0; }
}
#else
extern void rock_go(void);      /* sa1/scan.S */
static __attribute__((noinline)) void rock(void) {
    volatile s16 *a = (volatile s16 *) 0x0000A0;
    sRocked = sRock; a[0] = sine(sRock); a[1] = cosine(sRock); a[2] = (s16) (u16) (u32) sRest;
    rock_go();
}
#endif
/* a piece of the puzzle in the volcano's land is there: eight corners, one after the other (tools/pack.py looks that they are) */
void render_piece(u8 n, s16 x, s16 y, s16 z) {
    static const s8 k[4][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
    struct Vert *v = (struct Vert *) render_verts + ROM_PUZZLE_FROM + 8 * (n - 1); struct Seen *w = (struct Seen *) sSeen + ROM_PUZZLE_FROM + 8 * (n - 1);
    u8 i;
    if (v->x == (s16) (x - 245) && v->z == (s16) (z + 246) && v->y == y) return;
    for (i = 0; i < 8; i++, v++, w++) { v->x = k[i & 3][0] ? x + 246 : x - 245; v->z = k[i & 3][1] ? z + 246 : z - 245; v->y = i < 4 ? y : y - 45; w->oc = 0; }
}
/* the settings' page: textures reach so many quarters of the usual */
void render_texture_reach(int level, u8 quarters) {
    static const u16 depths[] = DEPTHS, grounds[] = GROUNDS;
    u32 a = (u32) depths[level] * quarters >> 2, b = (u32) grounds[level] * quarters >> 2;
    texture_depth = a > 8000 ? 8000 : a; texture_ground = b > 8000 ? 8000 : b;
    if (quarters == 255) texture_depth = texture_ground = 30000;        /* everywhere */
    sFarthest = texture_ground < 1025 ? 32767 : 33554432 / texture_ground;
    sThings = quarters == 255 ? 30000 : 1000 * quarters; sThingsFar = sThings < 1025 ? 32767 : 33554432 / sThings;
#ifndef ON_PC
    RV(0x3D4) = sFarthest;
#endif
}
/* the sheet of a pond that is not the largest: it is not seen any more */
void render_dry(s16 was) { int i; for (i = 0; i < sPolyCount; i++) if (sPolys[i].n & 64 && CORNER(&sPolys[i], 0)->y == was) render_skip[i] = HIDDEN; }


s16 render_zoom = 256;          /* so much nearer all looks */
void render_view(const struct View *v) {
    static u16 sYaw, sPitch;
    static s16 sZoom;
    s16 dyaw, dpitch;
    s16 sy = sine(v->yaw), cy = cosine(v->yaw), sp = sine(v->pitch), cp = cosine(v->pitch);
    int i, same = sStamp && V.x == v->x && V.y == v->y && V.z == v->z && V.yaw == v->yaw && V.pitch == v->pitch && sZoom == render_zoom;
    V = *v;
    if (sFlowed) water_moves();
    if (sRock != sRocked) { s16 a = v->x - 4880, b = v->z - 2375, d = sRock - sRocked; if (((render_fancy || d > 40 || d < -40) && a < 2600 && a > -2600 && b < 2600 && b > -2600) || d > 64 || d < -64 || ((d > 20 || d < -20) && a < 5000 && a > -5000 && b < 5000 && b > -5000)) rock(); }     /* 20: a third of a point */
    water_side();
    sLastMap = 0;
    M[0][0] = q15(cy, 27307); M[0][1] = 0; M[0][2] = q15(-sy, 27307);                        /* 5 / 6 */
    M[1][0] = q15(q15(-sy, sp), 31208); M[1][1] = q15(cp, 31208); M[1][2] = q15(q15(-cy, sp), 31208); /* 20 / 21 */
    R[0][0] = q15(cy, 19661); R[0][1] = 0; R[0][2] = q15(-sy, 19661);                        /* 6 / 5 */
    R[1][0] = q15(q15(-sy, sp), 17203); R[1][1] = q15(cp, 17203); R[1][2] = q15(q15(-cy, sp), 17203); /* 21 / 20 */
    M[2][0] = q15(-sy, cp); M[2][1] = -sp; M[2][2] = q15(-cy, cp);
    R[2][0] = M[2][0] >> 1; R[2][1] = M[2][1] >> 1; R[2][2] = M[2][2] >> 1;
    sZoom = render_zoom;
    if (sZoom != 256) for (i = 0; i < 3; i++) { M[2][i] = ((s32) M[2][i] << 8) / sZoom; R[2][i] = (s32) R[2][i] * sZoom >> (sZoom > 500 ? 9 : 8); if (sZoom > 500) { R[0][i] >>= 1; R[1][i] >>= 1; } }    /* texture() needs only their ratio */
    render_rows[0] = 23593; render_rows[1] = 18063; render_rows[2] = 16384;
    if (sZoom != 256) {
        u32 z = (u32) sZoom * (u16) sZoom >> 2;         /* 16384 for 256 */
        if (sZoom > 500) z >>= 1, render_rows[0] >>= 1, render_rows[1] >>= 1;
        while (z > 32767) z >>= 1, render_rows[0] >>= 1, render_rows[1] >>= 1;
        render_rows[2] = z;
    }
#ifdef CLEAR_ALL        /* to test the rest: all corners are new in every picture */
    { int i; for (i = 0; i < VERTS; i++) sSeen[i].oc = 0; sStamp = 1; }
#else
    if (!same) {        /* a camera at rest: the corners stay where they are */
        new_stamp();
    }
    sSame = same;
#endif
    /* somewhere else: look at all */
    sFrame = (sFrame + 1) & 0x3FFF;
    if (sFrame == 0) { /* every 16384 pictures: or what was outside in the old count would not be seen for thousands */
        for (i = 0; i < sPolyCount; i++) if (render_skip[i] < HIDDEN) render_skip[i] = 0;
        sFrame = 1;
    }
    dyaw = v->yaw - sYaw; dpitch = v->pitch - sPitch;
    sYaw = v->yaw; sPitch = v->pitch;
    sNow = dyaw > 0x600 || dyaw < -0x600 || dpitch > 0x600 || dpitch < -0x600 ? sFrame + 0x1000 : sFrame;
    sNext = sFrame + (dyaw > 0x200 || dyaw < -0x200 || dpitch > 0x200 || dpitch < -0x200 ? 2 : SKIP);
#ifndef ON_PC
    render_rows[3] = render_textures ? sThings : 0; render_rows[4] = sThingsFar;
    for (i = 0; i < 9; i++) RV(0x300 + 2 * i) = R[i / 3][i % 3];     /* texture.S */
    RV(0x376) = render_textures ? texture_depth : 0; render_ground = render_textures ? texture_ground : 0; RV(0x36E) = 0;
    RV(0x06) = sStamp << 12;
    RV(0x2CC) = sNow;
    RV(0x2CE) = sNext;
    RV(0x08) = V.x; RV(0x0A) = V.y; RV(0x0C) = V.z;
    RV(0x0E) = M[0][0]; RV(0x10) = M[0][2];
    RV(0x12) = M[1][0]; RV(0x14) = M[1][1]; RV(0x16) = M[1][2];
    RV(0x18) = M[2][0]; RV(0x1A) = M[2][1]; RV(0x1C) = M[2][2];
#endif
}

int render_horizon(void) {
    s32 h = 46 - ((s32) 122 * render_zoom >> 8) * sine(V.pitch) / cosine(V.pitch);
    return h < 0 ? 0 : h > HEIGHT ? HEIGHT : (int) h;
}

struct MarioPose gPose;

/* ---------- Mario: a turned, scaled picture of the frame's corners around their middle ---------- */
struct MarioDraw {
    s16 on;                     /* 0: no, 1: all of him on the screen, 2: perhaps not */
    s16 x, y, z;                /* his middle in the world */
    s16 cx, cy;                 /* on the screen */
    s16 k[9];
    s16 x0, x1, y0, y1;         /* his box */
    u32 corners, shades;        /* the record */
    s16 shift;                  /* of the shades: the sun's direction */
    s16 shadow;                 /* 0: none, 1: on the screen, 2: perhaps not */
    s16 sx[8], sy[8];
    u16 set;                    /* where in bank 41 his corners and order are */
    s16 dx, dy;                 /* what to add to them: whole pixels */
    u16 made;                   /* MARIO_DONE when they are there */
};
#ifdef ON_PC
static struct MarioDraw render_mario_vars;
#else
extern struct MarioDraw render_mario_vars;
_Static_assert(__builtin_offsetof(struct MarioDraw, corners) == 38 && __builtin_offsetof(struct MarioDraw, sx) == 50 && __builtin_offsetof(struct MarioDraw, set) == 82, "sa1/render.S");
#endif
#define sMario render_mario_vars
/* His corners on the screen, which triangles are seen, and their order: the SNES's own processor makes them (snes/main.s) for the next
 * picture, while this one is drawn; each time for two pictures */
struct MarioJob { struct { u8 lo, hi, op[2]; } k[9]; struct { u16 from; u8 op[2]; } end[3]; u32 corners, table; u16 to; };
struct MarioSet { u8 x[MARIO_VERTS + 2], y[MARIO_VERTS + 2], order[MARIO_TRIS + 2]; };

/* ---------- what moves ---------- */
struct Actor { s16 kind, x, y, z, x0, x1, y0, y1, depth, cx, cy, w, h, shape, off, mesh; }; /* kind: 0 Mario, 2 flat, 4 a mesh; its middle; its box on the screen; 32 bytes: sa1/objects.h */
struct MeshDraw { s16 k[9], t[3], c[3]; u16 verts, faces, own /* its faces have maps of their own, behind them: tools/skins.py */; u32 at_verts, at_faces; };   /* its axes in the camera's space, its origin there, the camera in its own */
struct Size { s16 w, h; u8 flags; s8 low; u16 rows; };      /* low: a quarter of where its lowest point is, from where the thing is */      /* flags: 1 it turns, 2 it is drawn mirrored; 4 * the part its rows are in; where their places are */
#define kSizes ((const struct Size *) ROM(ROM_SHAPES)) /* tools/cutouts.py */
#ifdef ON_PC
static struct Actor render_actors[ACTORS + 1];
static u16 render_order[ACTORS + 1], render_count, render_zfar;
static struct MeshDraw render_meshes[MESHES];
static const u16 *sMarks;
static u16 sFirstMark;

static void render_place(void);
#else
extern struct Actor render_actors[ACTORS + 1];
extern u16 render_order[ACTORS + 1], render_count, render_zfar, render_first_mark;  /* order: 32 * actor, the farthest first */
extern u32 render_mark_table;
extern struct MeshDraw render_meshes[MESHES];
extern struct { s16 d[3]; u16 turn, to, rot; const struct Mesh *mesh; u16 far; } render_mesh_in;
void render_mesh_middle(void);  /* the actor render_count's x, y, z, w, h, kind */
void render_mesh_matrix(void);  /* and the rest: the turn's address in bank 40 */
void render_place(void);        /* the actor render_count from its x, y, z and its w, h in the world: where it is on the screen; kind -1: nowhere */
#endif
u16 render_spin, render_flames[2] = { SHAPE_FLAME, SHAPE_BLUEFLAME };
static int sMeshes;
static u16 sFar;                /* what moves is not beyond this; render_zfar: what this picture's corners were looked at with */

void render_marks(const u16 *marks, int first, int n) {
    int i;
#ifdef ON_PC
    sMarks = marks; sFirstMark = first;
#else
    render_mark_table = (u32) marks; render_first_mark = first * 2;
#endif
    for (i = 0; i < n; i++) render_skip[first + i] = HIDDEN;
}

#ifndef ON_PC
struct Seek { s16 x, y, z; u16 left, at; }; /* as in objects.h */
#define SEEK ((volatile struct Seek *) 0x0000C0)
struct Rows { u16 count, rows, bank; };
#define ROWS ((volatile struct Rows *) 0x0000CA)
extern void rooms_show(void);
#endif
void render_rooms(const u16 *list, int on, int reason) {
    int n = *list++;
#ifndef ON_PC
    if (!n) return;
    SEEK->x = on ? ~reason : 0xFFFF; SEEK->y = on ? 0 : reason; SEEK->z = on ? 0 : HIDDEN; SEEK->left = n; SEEK->at = render_first_mark;
    ROWS->count = (u16) (u32) list; ROWS->rows = (u32) list >> 16;
    rooms_show();
#else
    int first = sFirstMark;
    for (; n--; list++) {
        u16 *s = &render_skip[*list];
        if (*list >= first) { if (on) *s &= ~reason; else *s |= reason; }
        else *s = on ? 0 : HIDDEN;
    }
#endif
}

int render_hidden(u16 mark) { return mark != 0xFFFF && render_skip[mark] & 2; }  /* a picture, in another room */
struct Speck { s16 cx, cy, w, h, shape; };
#ifdef ON_PC
static struct Speck sSpecks[SPECKS_MANY];
#define speck_at(i) (&sSpecks[i])
#define speck_offset(i) ((i) * sizeof(struct Speck))
#else
#define speck_at(i) ((struct Speck *) (0x413F00ul + sSpecksAt + (u16) ((i) * (u16) sizeof(struct Speck))))
#define speck_offset(i) (sSpecksAt + (i) * sizeof(struct Speck))
#endif
static u8 sUnder, sStop = 255;   /* 1 + the actor that he stands on; which none is put behind */
static u8 sSpeck, sHeap;        /* how many; the first of this heap */
s16 render_heap[4];     /* the box round this heap: left, right, top, bottom */
static void heap_new(void) { render_heap[0] = render_heap[2] = 4096; render_heap[1] = render_heap[3] = 0; }
#ifndef ON_PC
struct SpeckIn { s16 x, y, z; u16 shape; s16 scale; u16 to; s16 low; u16 fade; };
#define SPECK_IN ((volatile struct SpeckIn *) 0x0000A0)
extern u16 speck_place(void);       /* sa1/actors.h: into the list at `to`; 0: it is not on the screen */
#endif
#ifdef ON_PC
static int sSmall;              /* points: what fits into a smaller box has its plain colour, which is the mean */
static void plain_below(int n) { sSmall = n; }
#else
static void plain_below(u16 n) { RV(0x3BC) = n; }
#endif
void render_actors_begin(void) {
    plain_below(96);
    render_count = 0; sMeshes = 0; sUnder = 0; sFar = 0; sSpeck = sHeap = 0; heap_new();
}

static s16 sAlike;              /* not 0: all are as far away as that: the parts of one thing, in the order in which they come */
void render_ridden(void) { sUnder = render_count; }        /* the last one is what he stands on, seen from above */
static struct Actor *placed(void) { /* sorted in */
    struct Actor *a = &render_actors[render_count];
    int i;
    if (a->kind < 0) return 0;
    if (sAlike) a->depth = sAlike;
    for (i = render_count; i > 0 && render_actors[render_order[i - 1] >> 5].depth < a->depth && render_order[i - 1] >> 5 != sStop; i--) render_order[i] = render_order[i - 1];
    render_order[i] = render_count++ << 5;
    return a;
}

static void behind_too(s16 depth) { if (depth > (s16) sFar) sFar = depth; }

s16 render_thin = 256, render_low = 256;      /* and so much of its width and height, of 256 */
u16 render_fade;        /* what is drawn next is seen through: 0x8000 half of its lines, 0x4000 a quarter */
void render_actor_flat(s16 x, s16 y, s16 z, int shape, int scale, s16 off) {
    struct Actor *a = &render_actors[render_count];
    if (render_count >= ACTORS - 1) return;
    { s16 low = kSizes[shape].low; if (low) y += mul_8(low << 2, scale); }      /* where its lowest point is: that is drawn at a->y */
    a->kind = 2; a->x = x; a->y = y; a->z = z; a->shape = shape | render_fade;
    a->w = mul_8(kSizes[shape].w, scale);
    a->h = mul_8(kSizes[shape].h, scale);
    if (kSizes[shape].flags & 1) a->w = mul_q15(a->w, render_spin);
    if (render_thin != 256) a->w = mul_8(a->w, render_thin);
    if (render_low != 256) a->h = mul_8(a->h, render_low);
    if (off >= a->h) return;
    a->off = off > 0 ? (s16) (((s32) off << 15) / a->h) : 0;    /* so much of it is hidden, of 32768 */
    y += a->h >> 1;
    render_place();
    if (!(a = placed())) return;
    a->y = y;
    behind_too(a->depth + 60);
}

void render_speck(s16 x, s16 y, s16 z, int shape, int scale) {
#ifdef ON_PC
    struct Actor *a = &render_actors[render_count];
    struct Speck *s = speck_at(sSpeck);
    if (render_count >= ACTORS - 1 || sSpeck >= sSpecksMost) return;
    a->kind = 2; a->x = x; a->z = z;
    a->w = mul_8(kSizes[shape].w, scale); a->h = mul_8(kSizes[shape].h, scale);
    if (render_low != 256) a->h = mul_8(a->h, render_low);
    a->y = y;
    render_place();
    if (a->kind < 0) return;
    if (a->x0 < render_heap[0]) render_heap[0] = a->x0;
    if (a->x1 > render_heap[1]) render_heap[1] = a->x1;
    if (a->y0 < render_heap[2]) render_heap[2] = a->y0;
    if (a->y1 > render_heap[3]) render_heap[3] = a->y1;
    s->cx = a->cx; s->cy = a->cy; s->w = a->w; s->h = a->h; s->shape = shape | render_fade;
#else
    if (render_count >= ACTORS - 1 || sSpeck >= sSpecksMost) return;
    SPECK_IN->x = x; SPECK_IN->y = y; SPECK_IN->z = z; SPECK_IN->shape = shape; SPECK_IN->scale = scale; SPECK_IN->low = render_low; SPECK_IN->fade = render_fade;
    SPECK_IN->to = 0x3F00 + sSpecksAt + (u16) (sSpeck * (u16) sizeof(struct Speck));
    if (!speck_place()) return;
#endif
    sSpeck++;
}
void render_cloud(s16 x, s16 y, s16 z) {
    struct Actor *a = &render_actors[render_count];
    u8 first = sHeap;
    s16 box[4];
    sHeap = sSpeck;
    box[0] = render_heap[0]; box[1] = render_heap[1]; box[2] = render_heap[2]; box[3] = render_heap[3];
    heap_new();
    if (first == sSpeck || render_count >= ACTORS - 1) return;
    a->kind = 2; a->x = x; a->y = y; a->z = z; a->w = a->h = 0;
    render_place();
    if (a->kind < 0 && a->depth < 100) return;
    a->kind = 6;
    if (!(a = placed())) return;
    a->x0 = box[0]; a->x1 = box[1]; a->y0 = box[2]; a->y1 = box[3];
    a->shape = speck_offset(first); a->off = speck_offset(sSpeck);
    behind_too(a->depth + 200);
}

u8 render_rot;
s16 render_mesh_far = 1500;     /* beyond that only its large faces */
int render_behind(s16 x, s16 y, s16 z, s16 r) { /* the camera, all of it */
    x -= V.x; y -= V.y; z -= V.z;
    return (s16) (hi(x, M[2][0]) + hi(y, M[2][1]) + hi(z, M[2][2])) * 2 < -r; /* half of its depth */
}

void render_actor_mesh(const struct Mesh *m, s16 x, s16 y, s16 z, s16 (*t)[3]) {
    struct Actor *a;
    s16 r;
    if (render_count >= ACTORS - 1 || sMeshes >= MESHES) return;
    a = &render_actors[render_count];
    r = m->extent;
#ifndef ON_PC
    render_mesh_in.d[0] = x; render_mesh_in.d[1] = y; render_mesh_in.d[2] = z;
    render_mesh_in.turn = (u16) (u32) t; render_mesh_in.rot = render_rot; render_mesh_in.mesh = m;
    render_mesh_middle();
#else
    if (!render_rot) { a->x = x + m->mid[0]; a->y = y + m->mid[1]; a->z = z + m->mid[2]; }
    else if (render_rot == 1) {
        a->x = x + q15(m->mid[0], t[0][0]) + q15(m->mid[2], t[2][0]); a->y = y + m->mid[1]; a->z = z + q15(m->mid[0], t[0][2]) + q15(m->mid[2], t[2][2]);
    } else {
        a->x = x + q15(m->mid[0], t[0][0]) + q15(m->mid[1], t[1][0]) + q15(m->mid[2], t[2][0]);
        a->y = y + q15(m->mid[0], t[0][1]) + q15(m->mid[1], t[1][1]) + q15(m->mid[2], t[2][1]);
        a->z = z + q15(m->mid[0], t[0][2]) + q15(m->mid[1], t[1][2]) + q15(m->mid[2], t[2][2]);
    }
    a->w = a->h = r; a->kind = 4;
#endif
    a->mesh = sMeshes * sizeof(struct MeshDraw);
    render_place();
    if (a->kind < 0) { /* so near that its middle is not on the screen, perhaps, but it is */
        s16 dx = a->x - V.x, dy = a->y - V.y, dz = a->z - V.z;
        if (a->depth < -r) return;
        if (dx > r || dx < -r || dy > r || dy < -r || dz > r || dz < -r) {
            if (a->cx - r > a->depth || a->cx + r < -a->depth || a->cy - r > a->depth || a->cy + r < -a->depth) return; /* the camera's x, y */
        }
        a->x0 = a->y0 = -16000; a->x1 = a->y1 = 16000; a->kind = 4;
    } else a->y1 = a->cy + a->h;
    a = placed();
    behind_too(a->depth + r);
#ifndef ON_PC
    render_mesh_in.to = a->mesh; render_mesh_in.far = a->depth > render_mesh_far ? 44 : 0;
    render_mesh_matrix();
    sMeshes++;
#else
    struct MeshDraw *d = &render_meshes[sMeshes++];
    int i, j;
    s16 dx = (s16) (x - V.x) * 2, dy = (s16) (y - V.y) * 2, dz = (s16) (z - V.z) * 2;
    if (a->depth > render_mesh_far) { d->verts = m->far_verts; d->faces = m->far_faces; } else { d->verts = m->verts; d->faces = m->faces; }
    d->own = m->solid >> 8;
    d->at_verts = (u32) m + m->at_verts; d->at_faces = (u32) m + m->at_faces;
    for (i = 0; i < 3; i++) d->t[i] = hi(dx, M[i][0]) + hi(dy, M[i][1]) + hi(dz, M[i][2]) + 1;
    if (!render_rot) {
        for (i = 0; i < 3; i++) { d->k[3 * i] = M[i][0]; d->k[3 * i + 1] = M[i][1]; d->k[3 * i + 2] = M[i][2]; }
        d->c[0] = -(dx >> 1); d->c[1] = -(dy >> 1); d->c[2] = -(dz >> 1);
        return;
    }
    if (render_rot == 1) {
        for (i = 0; i < 3; i++) {
            d->k[3 * i] = q15(t[0][0], M[i][0]) + q15(t[0][2], M[i][2]);
            d->k[3 * i + 1] = M[i][1];
            d->k[3 * i + 2] = q15(t[2][0], M[i][0]) + q15(t[2][2], M[i][2]);
        }
        d->c[0] = -(hi(dx, t[0][0]) + hi(dz, t[0][2]) + 1); d->c[1] = -(dy >> 1); d->c[2] = -(hi(dx, t[2][0]) + hi(dz, t[2][2]) + 1);
        return;
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) d->k[3 * i + j] = q15(t[j][0], M[i][0]) + q15(t[j][1], M[i][1]) + q15(t[j][2], M[i][2]);
        d->c[i] = -(hi(dx, t[i][0]) + hi(dy, t[i][1]) + hi(dz, t[i][2]) + 1);
    }
#endif
}

/* A part of a thing that goes through the ground. mid: how high its middle is said to be: what lies between that and the camera is drawn after it.
 * verts: its corners, if not the mesh's own. The parts between two calls of render_parts are drawn in their order */
void render_parts(void) { sAlike = 0; }
void render_actor_part(const struct Mesh *m, s16 x, s16 y, s16 z, s16 (*t)[3], s16 mid, const s16 *verts) {
    u16 n = render_count;
    struct Actor *a = &render_actors[n];
    render_actor_mesh(m, x, y, z, t);
    if (render_count == n) return;
    if (!sAlike) sAlike = a->depth;
    a->y = mid;
    if (verts) render_meshes[(u16) a->mesh / sizeof(struct MeshDraw)].at_verts = (u32) verts;
}
/* A polygon of the level, with its texture, moved by dx, dy: a cannon's lid. It is a mesh in the level's own coordinates. list: as for render_rooms */
#ifndef ON_PC
__attribute__((section(".mos.far.noinit.menu")))
#endif
static struct { struct Mesh m; s16 v[4][4]; struct Poly p; } sMoved;
void render_actor_moved(const u16 *list, s16 dx, s16 dy) {
    static s16 none[3][3];
    u8 i, k, n;
    s16 lo, hi_;
    if (!*list) return;
    sMoved.p = sPolys[list[1]]; n = sMoved.p.n & 15;
    for (i = 0; i < n; i++) {
        const struct Vert *v = CORNER(&sMoved.p, i);
        sMoved.v[i][0] = v->x; sMoved.v[i][1] = v->y; sMoved.v[i][2] = v->z; sMoved.v[i][3] = 0;
    }
    for (i = 0; i < n; i++) sMoved.p.v[i] = (VERTS + STAMPS + i) * 8;
    sMoved.m.extent = 0;
    for (k = 0; k < 3; k++) {
        lo = hi_ = sMoved.v[0][k];
        for (i = 1; i < n; i++) { if (sMoved.v[i][k] < lo) lo = sMoved.v[i][k]; if (sMoved.v[i][k] > hi_) hi_ = sMoved.v[i][k]; }
        sMoved.m.mid[k] = (lo >> 1) + (hi_ >> 1); sMoved.m.extent += (hi_ - lo + 1) >> 1;
    }
    sMoved.m.solid = 0; sMoved.m.verts = sMoved.m.far_verts = n; sMoved.m.faces = sMoved.m.far_faces = 1;
    sMoved.m.at_verts = (u16) ((u8 *) sMoved.v - (u8 *) &sMoved); sMoved.m.at_faces = (u16) ((u8 *) &sMoved.p - (u8 *) &sMoved);
    render_rot = 0;
    i = render_count;
    render_actor_mesh(&sMoved.m, dx, dy, 0, none);
    if (dy < 0 && render_count > i) render_actors[i].y -= 40;     /* clearly below the ground: polygon() allows for a little */
}

u8 render_flat_room(void) { return render_count < ACTORS - 5; }     /* for what may be left out: a shadow */
u8 render_mesh_room(void) { return sMeshes < MESHES && render_count < ACTORS - 1; }
/* A mesh whose axes are not all as long: turn = own * grown * lies. 0: there is no room. most: the longest. The camera's place in its own space, which says what
 * looks at the camera, is found here; what is far away need only be in the right direction */
u8 render_actor_grown(const struct Mesh *m, s16 x, s16 y, s16 z, s16 (*turn)[3], s16 most, s16 (*own)[3], s16 (*lies)[3], const s16 *grown) {
    int n = sMeshes, i;
    struct MeshDraw *d;
    s32 at[3], large = 0;
    if (!render_mesh_room()) return 0;
    for (i = 0; i < (int) (sizeof(struct Mesh) / 2); i++) ((u16 *) &sMoved.m)[i] = ((const u16 *) m)[i];
    sMoved.m.extent = q15(m->extent, most) + 1;
    render_rot = 2;
    render_actor_mesh(&sMoved.m, x, y, z, turn);
    if (sMeshes == n) return 1;
    d = &render_meshes[n];
    d->at_verts = (u32) m + m->at_verts; d->at_faces = (u32) m + m->at_faces;
    x = V.x - x; y = V.y - y; z = V.z - z;
    for (i = 0; i < 3; i++) {
        s32 a;
        at[i] = ((s32) (s16) (q15(x, lies[i][0]) + q15(y, lies[i][1]) + q15(z, lies[i][2])) << 15) / grown[i];
        a = at[i] < 0 ? -at[i] : at[i];
        if (a > large) large = a;
    }
    for (; large > 16000; large >>= 1) for (i = 0; i < 3; i++) at[i] >>= 1;
    for (i = 0; i < 3; i++) d->c[i] = q15(at[0], own[i][0]) + q15(at[1], own[i][1]) + q15(at[2], own[i][2]);
    return 1;
}

/* ---------- a painting that waves: src/game/paintings.c. A mesh of 6 x 6 pieces in the level's own coordinates in the place of its flat polygons, only while
 * it moves; it is made anew for each picture. u and v go along its lower and its left edge */
#ifdef ON_PC
struct Waves sWaves_;
#endif
static s16 along(u8 turn, u8 axis, s16 u, s16 v, s16 z) { /* how far that is from its corner. turn: quarters, 4: it lies */
    if (turn == 4) return axis == 0 ? u : axis == 1 ? z : -v;
    if (axis == 1) return v;
    if (turn & 1) return axis == 0 ? (turn == 1 ? z : -z) : turn == 1 ? -u : u;
    return axis == 0 ? (turn ? -u : u) : turn ? -z : z;
}
void render_wave_new(const s16 *at, s16 size, u8 turn, s16 ru, s16 rv) { /* its polygons; how far each corner is from where the wave begins: ru, rv */
    struct Waves *w = WAVES;
    s16 lo[3], hi_[3];
    int i;
    u8 k, j;
    for (k = 0; k < 3; k++) { s16 a = at[k] + along(turn, k, size, size, 0); lo[k] = (a < at[k] ? a : at[k]) - 4; hi_[k] = (a < at[k] ? at[k] : a) + 4; }
    if (!w->quads) for (i = 0; i < sPolyCount && w->quads < 6; i++) {
        const struct Poly *p = &sPolys[i];
        u8 n = p->n & 15;
        if (!p->map || render_skip[i] >= HIDDEN) continue;
        for (k = 0; k < n; k++) { const struct Vert *v = CORNER(p, k); if (v->x < lo[0] || v->x > hi_[0] || v->y < lo[1] || v->y > hi_[1] || v->z < lo[2] || v->z > hi_[2]) break; }
        if (k == n) w->quad[w->quads++] = i;
    }
    for (j = 0; j < 7; j++) for (k = 0; k < 7; k++) {
        s16 u = mul_32(size, k) / 6, v = mul_32(size, j) / 6, *c = w->v[j * 7 + k];
        c[3] = j && k && j < 6 && k < 6 ? root(mul_32(u - ru, u - ru) + mul_32(v - rv, v - rv)) : -1;
    }
}
void render_wave(const s16 *at, s16 size, u8 turn, u16 time, u16 mag, u16 per, u16 reach) { /* per: of a wave for a unit; mag: 256 is 1; reach: so far has it come */
    struct Waves *w = WAVES;
    u16 i, faces = 0, dark = 0;
    u8 j, k, q;
    s16 h[49], cell = size / 6, big, top;
    if (!w->quads || (render_skip[w->quad[0]] >= HIDDEN && render_skip[w->quad[0]] != HIDDEN + 5)) return;      /* in another room */
    for (q = 0; q < w->quads; q++) render_skip[w->quad[q]] = HIDDEN + 5;
    plain_below(24);
    top = mag >> 8;
    for (i = 0, j = 0; j < 7; j++) for (k = 0; k < 7; k++, i++) {
        s16 *c = w->v[i], z = 0;
        if (c[3] >= 0 && (u16) c[3] <= reach) z = q15(cosine((u16) (time - (u16) c[3] * per)), top);
        h[i] = z;
        for (q = 0; q < 3; q++) c[q] = at[q] + along(turn, q, mul_32(size, k) / 6, mul_32(size, j) / 6, z);
    }
    big = 2 * cell > 4 * top ? 2 * cell : 4 * top;
    big = 16000 / big;          /* the normals need not have the length 1: texture() takes only their direction */
    for (j = 0; j < 6; j++) for (k = 0; k < 6; k++) {
        struct Poly *p = &((struct Poly *) w->p_)[faces];
        const s16 *a = &h[j * 7 + k];
        s16 su = (a[1] + a[8] - a[0] - a[7]) * big, sv = (a[7] + a[8] - a[0] - a[1]) * big, n = 2 * cell * big, mu = cell * k + (cell >> 1), mv = cell * j + (cell >> 1), mz = (a[0] + a[1] + a[7] + a[8]) >> 2;
        s16 x = at[0] + along(turn, 0, mu, mv, mz), y = at[1] + along(turn, 1, mu, mv, mz), z = at[2] + along(turn, 2, mu, mv, mz);
        const struct Poly *from = &sPolys[w->quad[0]];
        for (q = 1; q < w->quads; q++) { /* its picture has two halves */
            const struct Poly *o = &sPolys[w->quad[q]];
            u8 axis = turn == 4 ? 2 : 1, c, m = o->n & 15;
            s16 lo = 32767, hi_ = -32768, me = axis == 1 ? y : z;
            for (c = 0; c < m; c++) { const struct Vert *v = CORNER(o, c); s16 b = axis == 1 ? v->y : v->z; if (b < lo) lo = b; if (b > hi_) hi_ = b; }
            if (me >= lo && me < hi_) from = o;
        }
        p->n = 4; p->color = from->color; p->map = from->map;
        p->nx = along(turn, 0, -su, -sv, n); p->ny = along(turn, 1, -su, -sv, n); p->nz = along(turn, 2, -su, -sv, n);
        p->d = (s16) ((mul_32(p->nx, x) + mul_32(p->ny, y) + mul_32(p->nz, z)) >> 16) - 1;
        i = (VERTS + STAMPS + j * 7 + k) * 8;
        p->v[0] = i; p->v[1] = i + 8; p->v[2] = i + 64; p->v[3] = i + 56;
        faces++;
        if (render_clear && dark < 13 && n - su - sv < ((su < 0 ? -su : su) + (sv < 0 ? -sv : sv)) >> 2) { /* turned from the light: every other point is black */
            ((struct Poly *) w->p_)[faces] = *p; ((struct Poly *) w->p_)[faces].n = 4 | 64; ((struct Poly *) w->p_)[faces].color = render_black; ((struct Poly *) w->p_)[faces].map = 0; faces++; dark++;
        }
    }
    w->m.extent = 0;
    for (k = 0; k < 3; k++) { s16 a = along(turn, k, size >> 1, size >> 1, 0); w->m.mid[k] = at[k] + a; w->m.extent += a < 0 ? -a : a; }
    w->m.solid = 0; w->m.verts = w->m.far_verts = 49; w->m.faces = w->m.far_faces = faces;
    w->m.at_verts = (u16) ((u8 *) w->v - (u8 *) w); w->m.at_faces = (u16) ((u8 *) w->p_ - (u8 *) w);
    { static s16 none[3][3]; render_rot = 0; render_actor_mesh(&w->m, 0, 0, 0, none); }
}
void render_wave_over(void) { u8 q; for (q = 0; q < WAVES->quads; q++) if (render_skip[WAVES->quad[q]] == HIDDEN + 5) render_skip[WAVES->quad[q]] = 0; }

void render_actors_end(void) {
    if (sMario.on) {
        struct Actor *a = &render_actors[render_count];
        a->kind = 0; a->x = sMario.x; a->y = sMario.y; a->z = sMario.z; a->w = a->h = 0;
        render_place();
        a->kind = 0;
        sStop = sUnder - 1;
        placed();
        sStop = 255;
        a->x0 = sMario.x0; a->x1 = sMario.x1; a->y0 = sMario.y0; a->y1 = sMario.y1;
        behind_too(a->depth + 100);
    }
    if (render_count) sFar |= 511;
    if (sSame && sFar > render_zfar) {     /* corners that are not looked at again say that they are beyond */
        new_stamp();
#ifndef ON_PC
        RV(0x06) = sStamp << 12;
#endif
        render_zfar = sFar;
    } else if (!sSame) render_zfar = sFar;
}

#ifdef ON_PC
/* a list, from its differences to another: tools/lists.c */
static u16 sIds[2][LONGEST + 1];
static u8 sSixths[2][LONGEST + 1];
static const u16 *sBits;
static u16 sWord, sLeft, sAt;
static u16 take(int n) { /* the next n bits */
    u16 v = 0;
    while (n--) {
        if (!sLeft) { sWord = sBits[sAt++]; sLeft = 16; }
        sLeft--;
        v = v << 1 | sWord >> 15;
        sWord <<= 1;
    }
    return v;
}
static u8 toggle(int t, u8 old) { /* which sixths, after others; see tools/lists.c for all of this */
    static const u8 bits[2][4] = { { 1, 1, 2, 3 }, { 0, 1, 2, 3 } }, base[2][4] = { { 0, 2, 4, 8 }, { 0, 1, 3, 7 } };
    int c = 0;
    while (c < 4 && take(1)) c++;
    return c == 4 ? take(6) : ((const u8 *) ROM(ROM_SIXTHS))[1024 * t + 16 * old + base[t][c] + take(bits[t][c])];
}
enum { SAME, SIXTHS, GONE, NEW, MOVED };
static int op(int was) { /* tools/lists.c, opcode */
    switch (was) {
        case SAME: return take(1) ? SAME : take(1) ? take(1) ? SIXTHS : GONE : take(1) ? NEW : MOVED;
        case SIXTHS: return take(1) ? take(1) ? SAME : SIXTHS : take(1) ? GONE : take(1) ? NEW : MOVED;
        case GONE: return take(1) ? GONE : take(1) ? SAME : SIXTHS;
        case NEW: return take(1) ? NEW : take(1) ? SAME : take(1) ? SIXTHS : take(1) ? GONE : MOVED;
        default: return take(1) ? take(1) ? SAME : MOVED : take(1) ? NEW : take(1) ? SIXTHS : GONE;
    }
}
static int unfold(u16 cell, int to) { /* to sIds, sSixths; gives which of the two. to: where sCell's is: often the new one comes from it */
    static int had;
    u16 chain[16];
    int depth = 0;
    for (; cell && cell != sCell; cell = ((const u16 *) (sLists + (u32) cell * 4))[1]) chain[depth++] = cell;
    if (!cell) had = to = 0;
    while (depth--) {
        const u16 *a;
        const u8 *as;
        u16 *o;
        u8 *os;
        int n, i = 0, j = 0, last = -1, width = 0, was = MOVED;
        u8 six = 0;
        while (had > 1 << width) width++;
        sBits = (const u16 *) (sLists + (u32) chain[depth] * 4);
        n = sBits[0]; sAt = 2; sLeft = 0;
        a = sIds[to]; as = sSixths[to]; to ^= 1; o = sIds[to]; os = sSixths[to];
        while (i < n) {
            int new;
            if (j < had) {
                was = op(was);
                if (was == SAME) { last = o[i] = a[j]; os[i++] = six = as[j++]; continue; }
                if (was == GONE) { j++; continue; }
                if (was == SIXTHS) { last = o[i] = a[j]; os[i++] = six = toggle(0, as[j++]); continue; }
                new = was == NEW;
            } else new = take(1);
            if (new) last = !take(1) ? last + 1 + take(3) : !take(1) ? last + 9 + take(5) : !take(1) ? last + 41 + take(8) : take(12);
            else { int k = take(width); last = a[k]; six = as[k]; }
            six = toggle(1, six);
            o[i] = last;
            os[i++] = six;
        }
        had = n;
    }
    sIds[to][had] = 0xFFFF;
    return to;
}

static void pick(int which, u8 bit) {
    const u16 *id = sIds[which];
    const u8 *six = sSixths[which];
    u16 *o = sDraw;
    for (; *id != 0xFFFF; id++, six++) if (*six & bit) *o++ = *id << 1;
    *o = 0xFFFF;
}
#else /* sa1/lists.S */
extern u16 list_draw[];
#define sDraw list_draw
struct Unfold { u16 ptr, bank, bits, endx, endy, from, width, acc, to; };
#define U ((volatile struct Unfold *) 0x000080)
void unfold_one(void);
void pick_list(void);
static u16 sHad;
static int unfold(u16 cell, u16 to) { /* to: where sCell's is */
    u16 chain[16];
    int depth = 0;
    u16 had = sHad;
    for (; cell && cell != sCell; cell = ((const u16 *) (sLists + (u32) cell * 4))[1]) chain[depth++] = cell;
    if (!cell) had = to = 0;
    while (depth--) {
        const u8 *l = sLists + (u32) chain[depth] * 4;
        u16 n = *(const u16 *) l, w = 0;
        while (had > 1 << w) w++;
        U->ptr = (u32) (l + 4); U->bank = (u32) (l + 4) >> 16;
        U->from = to; U->endx = to + 2 * had;
        to ^= 0x600;            /* LONGEST + 1 words */
        U->to = to; U->endy = to + 2 * n;
        U->width = w;
        unfold_one();
        had = n;
    }
    sHad = had;
    return to;
}
static void pick(int which, u8 bit) { U->from = which; U->endx = which + 2 * sHad; U->to = bit; pick_list(); }
#endif

#ifdef ON_PC
static u16 sAbove[LONGEST];
#define MARK_AT(e) sMarks[2 * ((e) - sFirstMark)]
#else
static u16 sAbove[LONGEST] __attribute__((section(".mos.far.noinit.menu")));    /* bank 40 is full */
#define MARK_AT(e) ((const u16 *) render_mark_table)[2 * ((e) - (render_first_mark >> 1))]
#endif
static void water_first(void) { /* it is where it was not when the lists were made: behind all else */
    u16 *l = sDraw, *o = sDraw, n; u8 i;
    if (render_clear && V.y > sWater) { /* seen through: what is below it, then it, then the rest. From above the rest is never behind that */
        u16 m = 0;
        for (; *l != 0xFFFF; l++) {
            u16 e = *l >> 1; s16 y; u8 k, c;
            if (e >= sPolyCount) y = ((const struct Vert *) ((const u8 *) sVerts + MARK_AT(e)))->y;
            else {
                const struct Poly *p = &sPolys[e];
                if (p->n & 64 && is_wet(e)) continue;
                for (c = p->n & 15, y = -32767, k = 0; k < c; k++) if (CORNER(p, k)->y > y) y = CORNER(p, k)->y;
            }
            if (y <= sWater) *o++ = *l; else sAbove[m++] = *l;
        }
        for (i = 0; i < sWets && o < sDraw + LONGEST; i++) *o++ = sWet[i];
        for (n = 0; n < m && o < sDraw + LONGEST; n++) *o++ = sAbove[n];
        *o = 0xFFFF;
        return;
    }
    for (; *l != 0xFFFF; l++) if (*l >= sPolyCount << 1 || !(sPolys[*l >> 1].n & 64) || !is_wet(*l >> 1)) *o++ = *l;
    n = o - sDraw;
    if (n + sWets > LONGEST) n = LONGEST - sWets;
    o = sDraw + n + sWets; *o = 0xFFFF;
    while (n--) { o--; *o = o[-(s16) sWets]; }
    for (i = 0; i < sWets; i++) sDraw[i] = sWet[i];
}
/* In water one sees only so far: first its surface as it is, plain (as far as FFFE in the list), then of what is below it what is within VEIL, then the surface again, every
 * other point. All of the bottom of Jolly Roger Bay would be three times as many polygons */
#ifndef VEIL
#define VEIL 1200
#endif
u16 render_sheets;              /* the list begins with them */
static __attribute__((noinline)) void veiled(void) {
    u16 *l, *o; u16 n = 0, m = 0, k;
    for (k = 0; k < 2; k++) for (l = sDraw; *l != 0xFFFF; l++) {        /* the sheets; then all, but not what is far */
        u16 e = *l >> 1; const struct Poly *p = &sPolys[e]; u8 sheet = e < sPolyCount && p->n & 64 && p->ny == 16384;
        if (!k) { if (sheet) { sAbove[m++] = *l; n++; } continue; }
        if (sheet || (e < sPolyCount && p->n & 32)) {
            s16 x0 = CORNER(p, 0)->x, x1 = x0, z0 = CORNER(p, 0)->z, z1 = z0; u8 i, c = p->n & 15;
            if (x0 > V.x - VEIL && x0 < V.x + VEIL && z0 > V.z - VEIL && z0 < V.z + VEIL) goto near;
            for (i = 1; i < c; i++) { const struct Vert *v = CORNER(p, i); s16 x = v->x, z = v->z; if (x < x0) x0 = x; else if (x > x1) x1 = x; if (z < z0) z0 = z; else if (z > z1) z1 = z; }
            if (x0 > V.x + VEIL || x1 < V.x - VEIL || z0 > V.z + VEIL || z1 < V.z - VEIL) continue;
        }
    near:
        if (m >= LONGEST - 1) return;           /* as it was */
        sAbove[m++] = *l;
    }
    if (!n) return;
    for (o = sDraw, k = 0; k < m; k++) { if (k == n) *o++ = 0xFFFE; *o++ = sAbove[k]; }
    if (m == n) *o++ = 0xFFFE;
    *o = 0xFFFF;
    render_sheets = n;
}
#ifndef ON_PC
static
#endif
const u16 *cell_list(void) {
    static int which;
    u16 cell, sector = (u32) V.yaw * 6 >> 16;
    /* origin x, y, z, shift xz, y, cells in x, y, z */
    s16 x = (s16) (V.x - sCells[0]) >> sCells[3], y = (s16) (V.y - sCells[1]) >> sCells[4], z = (s16) (V.z - sCells[2]) >> sCells[3];
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (z < 0) z = 0;
    if (x >= sCells[5]) x = sCells[5] - 1;
    if (y >= sCells[6]) y = sCells[6] - 1;
    if (z >= sCells[7]) z = sCells[7] - 1;
    cell = sCells[8 + ((int) y * sCells[7] + z) * sCells[5] + x];
    if (cell == sCell && sector == sSector) return sDraw;
    if (cell != sCell) which = unfold(cell, which);
    sCell = cell; sSector = sector;
    pick(which, 1 << sector);
    if (sWets) water_first();
    render_sheets = 0;
    if (render_veil) veiled();
    return sDraw;
}

#ifndef ON_PC
void render_world(u8 *picture) {
    const u16 *l = cell_list();
    RV(0x00) = (u16) (u32) l;
    RV(0x02) = (u32) l >> 16;
    RV(0x6A) = (u16) ((u32) picture >> 13) & 15; /* the block of 8 KB */
    render_list();
}
#else
/* ---------- points ---------- */
static void rotate(s16 x, s16 y, s16 z, s16 *c) {
    s16 dx = (s16) (x - V.x) * 2, dy = (s16) (y - V.y) * 2, dz = (s16) (z - V.z) * 2;
    c[0] = hi(dx, M[0][0]) + hi(dz, M[0][2]) + 1;
    c[1] = hi(dx, M[1][0]) + hi(dy, M[1][1]) + hi(dz, M[1][2]) + 1;
    c[2] = hi(dx, M[2][0]) + hi(dy, M[2][1]) + hi(dz, M[2][2]) + 1;
}

static void project(s16 x, s16 y, s16 z, s16 *sx, s16 *sy) { /* z >= 64, |x|, |y| < 2 z */
    int s = z >= 4096 ? 0 : z >= 1024 ? 2 : z >= 256 ? 4 : 6;
    s16 k;
    if (z >= 16384) { x >>= 1; y >>= 1; z >>= 1; }
    k = kZ[z << s];
    *sx = WIDTH * 8 + hi((s16) (x << s), k);
    *sy = HEIGHT * 8 - hi((s16) (y << s), k);
}

static void see(const s16 *c, struct Seen *s) {
    s16 x = c[0], y = c[1], z = c[2];
    u16 oc = 0;
    s->z = z;
    if (z < NEAR || z < (s16) render_zfar) oc = OC_BEFORE;
    if (z < NEAR || x >= 2 * z || -x >= 2 * z || y >= 2 * z || -y >= 2 * z) {
        s16 h = hi(z, 23552);
        oc = OC_BEFORE | (z < NEAR ? OC_NEAR : OC_WIDE);
        s16 x4 = x >> 2, y4 = y >> 2, d;
        if ((d = (z >> 1) + x) < 0) oc |= (s16) (d - x4 + 64) < 0 ? OC_LEFT * 65 : OC_LEFT;
        if ((d = (z >> 1) - x) < 0) oc |= (s16) (d + x4 + 64) < 0 ? OC_RIGHT * 65 : OC_RIGHT;
        if ((d = h - y) < 0) oc |= (s16) (d + y4 + 64) < 0 ? OC_TOP * 65 : OC_TOP;
        if ((d = h + y) < 0) oc |= (s16) (d - y4 + 64) < 0 ? OC_BOTTOM * 65 : OC_BOTTOM;
    } else {
        project(x, y, z, &s->sx, &s->sy);
        if (s->sx < 0) oc |= s->sx < -256 ? OC_LEFT * 65 : OC_LEFT;
        if (s->sx > WIDTH * 16 - 1) oc |= s->sx > WIDTH * 16 + 255 ? OC_RIGHT * 65 : OC_RIGHT;
        if (s->sy < 0) oc |= s->sy < -256 ? OC_TOP * 65 : OC_TOP;
        if (s->sy > HEIGHT * 16 - 1) oc |= s->sy > HEIGHT * 16 + 255 ? OC_BOTTOM * 65 : OC_BOTTOM;
    }
    s->oc = oc;
}

/* ---------- clipping ---------- */
s16 sPx[MAXPTS], sPy[MAXPTS];
int sN;

static s16 ratio(u16 n, u16 d) { /* n / d, n <= d, in 1/8192 */
    while (d >= 8192) { d >>= 1; n >>= 1; }
    while (d < 4096) { d <<= 1; n <<= 1; }
    return hi((s16) (n << 2), kZ[d]);
}

static void clip_side(s16 *p, s16 *q, s16 edge, int upper) { /* keeps p >= edge, or p <= edge */
    s16 np[MAXPTS], nq[MAXPTS];
    int i, m = 0;
    for (i = 0; i < sN; i++) {
        int j = i + 1 == sN ? 0 : i + 1;
        s16 a = upper ? edge - p[i] : p[i] - edge, b = upper ? edge - p[j] : p[j] - edge;
        if (a >= 0) { np[m] = p[i]; nq[m++] = q[i]; }
        if ((a ^ b) < 0) { /* from the inner one, so that both polygons at an edge agree */
            s16 t = a >= 0 ? ratio(a, a - b) : ratio(b, b - a), q0 = a >= 0 ? q[i] : q[j], q1 = a >= 0 ? q[j] : q[i];
            np[m] = edge;
            nq[m++] = q0 + hi((s16) ((q1 - q0) << 2), t) * 2;
        }
    }
    for (i = 0; i < m; i++) { p[i] = np[i]; q[i] = nq[i]; }
    sN = m;
}

static s16 distance(int plane, const s16 *c) {
    switch (plane) {
        case OC_NEAR: return c[2] - NEAR;
        case OC_LEFT: return (c[2] >> 1) + c[0];
        case OC_RIGHT: return (c[2] >> 1) - c[0];
        case OC_TOP: return hi(c[2], 23552) - c[1];
        default: return hi(c[2], 23552) + c[1];
    }
}

#ifndef GROW
#define GROW 2     /* sa1/render.S */
#endif
static void clip_space(s16 (*c)[3], int planes) {
    s16 o[MAXPTS][3];
    int plane, i, k;
    for (plane = OC_NEAR; plane; plane >>= 1) {
        int m = 0;
        if (!(planes & plane)) continue;
        for (i = 0; i < sN; i++) {
            const s16 *a = c[i], *b = c[i + 1 == sN ? 0 : i + 1];
            s16 da = distance(plane, a), db = distance(plane, b);
            if (da >= 0) { for (k = 0; k < 3; k++) o[m][k] = a[k]; m++; }
            if ((da ^ db) < 0) {
                const s16 *p = da >= 0 ? a : b, *q = da >= 0 ? b : a;
                s16 t = da >= 0 ? ratio(da, (u16) da - (u16) db) : ratio(db, (u16) db - (u16) da);
                for (k = 0; k < 3; k++) o[m][k] = p[k] + (s16) ((s32) (s16) (q[k] - p[k]) * t >> 13);
                m++;
            }
        }
        for (i = 0; i < m; i++) for (k = 0; k < 3; k++) c[i][k] = o[i][k];
        sN = m;
        if (m < 3) return;
    }
    for (i = 0; i < sN; i++) {
        project(c[i][0], c[i][1], c[i][2] < NEAR ? NEAR : c[i][2], &sPx[i], &sPy[i]);
        if (sPx[i] < 0) sPx[i] = 0;
        if (sPx[i] > WIDTH * 16 - 1) sPx[i] = WIDTH * 16 - 1;
        if (sPy[i] < 0) sPy[i] = 0;
        if (sPy[i] > HEIGHT * 16 - 1) sPy[i] = HEIGHT * 16 - 1;
    }
    { /* a little higher: what is cut here is rounded otherwise than its neighbour, and between them must be no crack */
        s16 lo = sPy[0], hi = sPy[0];
        for (i = 1; i < sN; i++) { if (sPy[i] < lo) lo = sPy[i]; if (sPy[i] > hi) hi = sPy[i]; }
        lo = (u16) (lo + hi) >> 1;
        for (i = 0; i < sN; i++) if (sPy[i] > lo) { sPy[i] += GROW; if (sPy[i] > HEIGHT * 16 - 1) sPy[i] = HEIGHT * 16 - 1; } else { sPy[i] -= GROW; if (sPy[i] < 0) sPy[i] = 0; }
    }
}

/* ---------- filling: sN corners in sPx, sPy, all on the screen; counterclockwise ---------- */
static u8 sL[HEIGHT + 1], sR[HEIGHT + 1];
#ifdef ON_PC
long gSpans, gPixels, gDrawn, gEdges, gConsidered, gVertices, gClip2, gClip3, gBack, gOutside, gOut[6], gStat = 1, gWasted;
#define COUNT(x, n) x += (n)
#else
#define COUNT(x, n)
#endif

/* Lines whose middle is inside; from the pixel at the left edge + 127/256 to the one at the right
 * edge - 1/256 */
static void walk(u8 *to, int step, u16 x, s16 slope, int n) { /* as the 65816 adds, carry and all */
    u32 c = slope < 0;
    for (slope -= c; n--; to += step) {
        *to = x >> 8;
        c += (u32) x + (u16) slope;
        x = c;
        c >>= 16;
    }
}

void (*gMarking)(int z, int after); int gActorDepth; void (*gPainting)(int polygon, int after);      /* test/pc_order.c looks who paints what */
int pc_deep(int c) { return c == 240; }
int pc_shown(int i) { return !(render_skip[i] >= HIDDEN && render_skip[i] < HIDDEN + 8); }
/* what a polygon's texture needs: sums for the middle of the screen and what 128 pixels to the right and up add */
static const u8 *sTexture;      /* 0: none */
static struct { s16 den[3], s[2][3], side; u16 at[2]; } T;      /* of the polygon with the map sLastMap: the pieces of one sheet have the same */
static u8 sLaying, sHalf; static const struct Poly *sWant; static int sWantBack;  /* what fill() draws, if it has a texture */
static struct { s16 x, y, dx[2], dy[2]; u16 at[2], mask, base; } A;
long gTexPairs, gTexSpans, gTexPolys, gTexColumns;
static const u16 *sSlots; long gLevels[5];
static int large(const s16 *d) { int a = d[0] < 0 ? ~d[0] : d[0], b = d[1] < 0 ? ~d[1] : d[1]; return a > b ? a : b; }


static s16 away(s16 den) { /* 8 for a unit */
    s16 z;
    if (den < 1024) den = 1024;
    if (den >= 4096) return hi(T.side, kZ[den]);
    z = hi(T.side, kZ[den << 2]);
    return z > 8191 ? 32764 : z << 2;
}

/* One step for the whole polygon, as on the PlayStation: from the exact places of a point in the middle and of two
 * beside it, on the side that is further away (the other may be behind the camera) */
static void texture_plane(int top, int bottom) {
    int r = (top + bottom) >> 1, i, j;
    s16 at[2], c[2], d, z;
    s32 a[2];
    A.x = sR[r] - (((u8) (sR[r] - sL[r])) >> 1); A.y = r;
    at[0] = (A.x - 64) << 9; at[1] = (91 - 2 * r) << 8;
    d = T.den[2] + hi(T.den[1], at[1]) + hi(T.den[0], at[0]);
    z = away(d);
    for (j = 0; j < 2; j++) {
        c[j] = T.s[j][2] + hi(T.s[j][1], at[1]) + hi(T.s[j][0], at[0]);
        a[j] = (s32) z * c[j];
        A.at[j] = T.at[j] + (a[j] >> 8);
    }
    for (i = 0; i < 2; i++) {                   /* 32 pixels to the right, 16 lines up; or the other way if that is nearer */
        s16 *to = i ? A.dy : A.dx, w = T.den[i] >> (2 + i);
        int other = w < 0;
        z = away(d + (other ? -w : w));
        for (j = 0; j < 2; j++) {
            s16 t = T.s[j][i] >> (2 + i), v = ((s32) z * (s16) (c[j] + (other ? -t : t)) - a[j]) >> 12;
            if (!i) v >>= 1;
            to[j] = other != i ? -v : v;
        }
    }
    {
        int a = large(A.dx), b = large(A.dy), m = a > b ? a : b, k = m < fine_from ? 0 : m < fine_from * 2 ? 1 : m < fine_from * 4 ? 2 : m < fine_from * 8 ? 3 : 4;
        if (!k && sSlots[0] == 0xFFFF) k = 1;
        COUNT(gLevels[k], 1);
        if (k == 4) { sTexture = 0; return; }   /* the plain colour, which is the mean */
        A.base = sSlots[k];
        A.mask = ((0xF8 << k & 0xFF) << 7 & 0x7C00) | (0xF8 << k & 0xFF);
    }
}

static u16 pack(u16 u, u16 v) { return (v >> 1 & 0x7F00) | u >> 8; }
static u16 steps(u16 u, u16 v) { return ((v + 256) >> 1 & 0x7F00) + ((s16) (u + 128) >> 8); }  /* rounded */
static u16 sColumns[80];    /* what a pair of columns adds to the polygon's first one's place */

static void texture_lines(int top, int bottom) {
    int i, c, r, x0 = 32767, x1 = -32768, first, last;
    u16 u, v, step, down, line, half = (0x100 - (A.mask & 0xFF)) << 7; /* the two parts are cut off each: half a texel more */
    s16 du = A.dx[0] * 2, dv = A.dx[1] * 2;
    for (i = 0; i < sN; i++) { if (sPx[i] < x0) x0 = sPx[i]; if (sPx[i] > x1) x1 = sPx[i]; }
    first = (x0 >> 4) - 2; if (first < 0) first = 0;
    first >>= 1;
    last = (x1 >> 4) + 2; if (last > 127) last = 127;
    last >>= 1;
    step = steps(du, dv);
    sColumns[first] = 0;
    for (u = v = 0, c = first; ; u += 8 * du, v += 8 * dv) {
        u16 at = pack(u, v);
        u32 sum = at;       /* the carry goes round: so the assembly needs not clear it */
        for (i = 0; i < 8; i++) { sum = (sum & 0xFFFF) + step + (sum >> 16); sColumns[++c] = sum; }
        COUNT(gTexColumns, 8);
        if (c >= last) break;
    }
    u = A.at[0] + (u16) (2 * first - A.x) * (u16) A.dx[0] + (u16) ((top & ~15) - A.y) * (u16) A.dy[0] + half;
    v = A.at[1] + (u16) (2 * first - A.x) * (u16) A.dx[1] + (u16) ((top & ~15) - A.y) * (u16) A.dy[1] + half;
    down = steps(A.dy[0] * 2, A.dy[1] * 2);
    line = pack(u, v) + ((top & 15) >> 1) * down;
    for (r = top; r < bottom; r++) {
        int l = (sL[r] + 1) & 255, n = ((sR[r] - l) & 255) + 1, j;
        u8 *to = sPicture + r * WIDTH + l;
        u16 at;
        if (r > top && !(r & 15)) { u += 16 * A.dy[0]; v += 16 * A.dy[1]; line = pack(u, v); }
        else if (r > top && !(r & 1)) line += down;
        COUNT(gTexSpans, 1);
        if (n > 128 || l >= WIDTH) continue;    /* inside out: a plank of the ship that rocks, seen from just below */
        at = ((line + sColumns[l >> 1]) & A.mask) + A.base;
        *to++ = sTexture[at];
        if (!(n & 1)) *to++ = sTexture[at];
        n = (n - 1) >> 1;
        COUNT(gTexPairs, n);
        for (j = 1; j <= n; j++) to[0] = to[1] = sTexture[(u16) (at + (sColumns[first + j] & A.mask))], to += 2;
    }
}

static void texture(int top, int bottom) {
    const struct Poly *p = sWant;
    int back = sWantBack, x0 = 32767, x1 = -32768;
    u16 key = p->map | back << 15;
    const struct Map *m = (const struct Map *) (sMaps + p->map - 1);
    s32 side = (s32) p->nx * V.x + (s32) p->ny * V.y + (s32) p->nz * V.z - (((s32) (s16) (p->d + 1) << 16) | m->low);
    int i, k, shift = 0;
    for (i = 0; i < sN; i++) { if (sPx[i] < x0) x0 = sPx[i]; if (sPx[i] > x1) x1 = sPx[i]; }
    if (((x1 - x0) >> 4) * (bottom - top) < sSmall) return;
    if (key == sLastMap) goto known;
    if (back) side = -side;
    if (side < 0) return;
    while (side >= 1000L << 14) { side >>= 1; shift++; }
    T.side = side >> 9;         /* 32 for a unit */
    for (i = 0; i < 3; i++) {
        T.den[i] = ((s32) p->nx * R[i][0] + (s32) p->ny * R[i][1] + (s32) p->nz * R[i][2]) >> 15;
        if (!back) T.den[i] = -T.den[i];
        T.den[i] >>= shift;
        for (k = 0; k < 2; k++) T.s[k][i] = ((s32) m->g[k][0] * R[i][0] + (s32) m->g[k][1] * R[i][1] + (s32) m->g[k][2] * R[i][2]) >> 14;
    }
    for (k = 0; k < 2; k++) T.at[k] = ((u32) ((s32) m->g[k][0] * V.x + (s32) m->g[k][1] * V.y + (s32) m->g[k][2] * V.z) >> 5) + m->at[k];
    sLastMap = key;
known:
    sTexture = ROM(0x420000); sSlots = render_slots[m->slot >> 3];
    COUNT(gTexPolys, 1);
}

/* What goes from near to far down the picture, or up, has its texture only within texture_depth: the lines sFrom to sTo; 0: nothing. By the distance in
 * the picture's middle column, so not if it changes more from left to right */
static int sFrom, sTo;
static s16 den_at(int y) { return hi((s16) ((91 - 2 * y) << 8), T.den[1]) + T.den[2]; }
static int cut(int top, int bottom) {
    s16 least, a, b, x0 = 32767, x1 = -32768, d0 = T.den[0], d1 = T.den[1];
    int i, k;
    sFrom = top; sTo = bottom;
    if (d0 < 0) d0 = -d0;
    if (d1 < 0) d1 = -d1;
    if (d0 >= d1 >> 1) return 1;
    least = hi(T.side, sFarthest);
    a = den_at(top) - least; b = den_at(bottom) - least;
    if (a >= 0 && b >= 0) return 1;
    if (a < 0 && b < 0) return 0;
    k = a < 0;                  /* the lower part is near */
    if (k) { a = -a; } else { b = -b; }
    { u16 n = a, all = (u16) a + (u16) b; while (all >= 256) { n >>= 1; all >>= 1; } i = top + (all ? n * (bottom - top) / all : 0); }
    if (k) sFrom = i; else sTo = i;
    for (i = 0; i < sN; i++) { if (sPx[i] < x0) x0 = sPx[i]; if (sPx[i] > x1) x1 = sPx[i]; }
    return ((x1 - x0) >> 4) * (sTo - sFrom) >= sSmall;
}

#define DEEP 240                /* a sea of lava: the background below the horizon has its colour (snes/main.s) */
static void fill(u8 color) {
    int i, r, top = 127, bottom = 0;
    for (i = 0; i < sN; i++) {
        int j = i + 1 == sN ? 0 : i + 1, ri = (sPy[i] + 7) >> 4, rj = (sPy[j] + 7) >> 4, n = rj - ri, f;
        s16 dx = (s16) ((sPx[j] - sPx[i]) << 4), dy, slope;
        u16 x = sPx[i] << 4;
        if (!n) continue;
        COUNT(gEdges, 1);
        if (n > 0) { /* down: the left side */
            if (ri < top) top = ri;
            if (rj > bottom) bottom = rj;
            f = ~(sPy[i] + 7) & 15;
            dy = sPy[j] - sPy[i];
        } else {
            f = ((sPy[i] + 7) & 15) + 1;
            dy = sPy[i] - sPy[j];
        }
        if (dy > 16) {
            slope = q15(dx, kDY[dy]);
            x += (s16) ((s32) slope * (f * 16) >> 8);
        } else { /* one line */
            slope = 0;
            x += q15(dx, kSteep[dy * 32 + f]);
        }
        if (n > 0) walk(sL + ri, 1, x + 0x7F - 0x100, slope, n); /* the pixel before */
        else walk(sR + ri - 1, -1, x - 1, slope, -n);
    }
    COUNT(gDrawn, 1);
    if (sWant && top < bottom) {
        sTexture = 0;
        texture(top, bottom);
        if (sTexture && !cut(top, bottom)) sTexture = 0;
        if (sTexture) texture_plane(sFrom, sTo);
        if (sTexture) {
            texture_lines(sFrom, sTo);
            if (sFrom > top) bottom = sFrom;
            else if (sTo < bottom) top = sTo;
            else return;
        }
    }
    if (color == DEEP) return;
    if (sHalf) { /* render.S's dithered */
        for (r = top; r < bottom; r++) {
            u8 x = sL[r] + 1;
            if (sR[r] < WIDTH) for (; x <= sR[r]; x++) if (!((x ^ r) & 1)) sPicture[r * WIDTH + x] = color;
        }
        return;
    }
    for (r = top; r < bottom; r++) {
        u8 l = sR[r] - sL[r];
        int at = (r & ~1) * WIDTH + (r & 1 ? sR[r] ^ 128 : sR[r]), w = l >> 1;
        COUNT(gSpans, 1);
        if (l & 1) sPicture[at--] = color;
        if (w == 127) break; /* what ends the assembly's loop */
        if (w > 64 || (w == 64 && sL[r] != 255)) continue;  /* inside out */
        COUNT(gPixels, l);
        for (w *= 2; w; w--, at--) if (at >= 0) sPicture[at] = color;
    }
}

/* ---------- the level ---------- */
static u16 sLater[128], sLaterAfter[128];  /* 2 * a polygon, or + 1 a flat picture; the actor that comes before */
static int sLaters;
static void draw_mario(void);
static int later(int what, int after) {
    if (sLaters >= 128) return 0;
    sLater[sLaters] = what; sLaterAfter[sLaters++] = after;
    return 1;
}

int gLateWhy[2400]; int pc_late_kind(int i) { return render_actors[render_order[gLateWhy[i] - 1] >> 5].kind; } int pc_late_y(int i) { return render_actors[render_order[gLateWhy[i] - 1] >> 5].y; }
static void polygon(int index, int mode) { /* 0: may be in front of an actor, 1: draw it now, 2: one of a mesh */
    const struct Poly *p = &sPolys[index];
    int before = 0, fresh = 0, n = p->n & 15, i, any = 0, all = 0x3FF & ~OC_WIDE, back = 0;    /* all wide, each on another side: it fills the screen */
    s16 side = hi(p->nx, V.x) + hi(p->ny, V.y) + hi(p->nz, V.z) - p->d;
    int depth;
    u8 color;
    if (!mode && (s16) (render_skip[index] - sNow) > 0) return;
    COUNT(gConsidered, 1);
    if (side < 0) {
        if (!(p->n & 128)) { COUNT(gBack, 1); return; }
        back = 1;
    }
    for (i = 0; i < n; i++) {
        struct Seen *s = &sSeen[p->v[i] >> 3];
        if (s->oc >> 12 != sStamp) {
            const struct Vert *v = (const struct Vert *) ((const u8 *) sVerts + p->v[i]);
            s16 c[3];
            rotate(v->x, v->y, v->z, c);
            see(c, s);
            s->oc |= sStamp << 12;
            COUNT(gVertices, 1);
            fresh++;
        }
        any |= s->oc & 0x3FF;
        before |= s->oc & OC_BEFORE;
        all &= s->oc;
    }
    if (all) {
        COUNT(gOutside, 1); COUNT(gWasted, fresh); if (gStat) { for (i = 0; i < 6; i++) gOut[i] += all >> i & 1; } if (mode != 2 && all & OC_FAR) render_skip[index] = sNext; return; }
    if (!mode && before) { /* an actor is behind its plane: if they overlap, he comes first */
        int o;
        for (o = render_count; o--;) {
            const struct Actor *a = &render_actors[render_order[o] >> 5];
            s16 m = hi(p->nx, a->x) + hi(p->ny, a->y) + hi(p->nz, a->z) - p->d;
            s16 slack = a->kind == 4 ? 2 : 12;      /* he stands on what is just below him; a mesh is large, and where its middle is */
            if (back ? (s16) (slack - m) < 0 : (s16) (m + slack) < 0) {
                s16 x0 = 32767, x1 = -32768, y0 = 32767, y1 = -32768;
                if (!(any & (OC_NEAR | OC_WIDE))) for (i = 0; i < n; i++) {
                    struct Seen *s = &sSeen[p->v[i] >> 3];
                    if (s->sx < x0) x0 = s->sx;
                    if (s->sx > x1) x1 = s->sx;
                    if (s->sy < y0) y0 = s->sy;
                    if (s->sy > y1) y1 = s->sy;
                } else { x0 = y0 = -32768; x1 = y1 = 32767; }
                if (x0 <= a->x1 && x1 >= a->x0 && y0 <= a->y1 && y1 >= a->y0 && !(p->n & 64)) { /* 64: water, he is seen through it */
                    s16 low = (a->kind ? a->y : gPose.y) + 4;
                    if (low > V.y) low = V.y;
                    if (a->kind != 4) { /* what is all below his feet, or below the eye if he is above it, does not hide him */
                        for (i = 0; i < n; i++) if (((const struct Vert *) ((const u8 *) sVerts + p->v[i]))->y > low) break;
                        if (i == n) continue;
                    }
                    gLateWhy[index] = o + 1;
                    if (later(index * 2, o)) return;
                    break;
                }
            }
        }
    }
    color = p->color;
    depth = sSeen[p->v[0] >> 3].z + sSeen[p->v[2] >> 3].z;
    sN = n;
    if (any & (OC_NEAR | OC_WIDE)) {
        s16 c[MAXPTS][3];
        COUNT(gClip3, 1);
        for (i = 0; i < n; i++) {
            int at = p->v[back ? n - 1 - i : i];
            const struct Vert *v = (const struct Vert *) ((const u8 *) sVerts + at);
            if (at >= (VERTS + STAMPS) * 8) { int k; for (k = 0; k < 3; k++) c[i][k] = sSpace[(at >> 3) - VERTS - STAMPS][k]; }
            else rotate(v->x, v->y, v->z, c[i]);
        }
        clip_space(c, any & 31);
    } else {
        for (i = 0; i < n; i++) {
            struct Seen *s = &sSeen[p->v[back ? n - 1 - i : i] >> 3];
            sPx[i] = s->sx;
            sPy[i] = s->sy;
        }
        if (any) COUNT(gClip2, 1);
        if (any & OC_LEFT) clip_side(sPx, sPy, 0, 0);
        if (any & OC_RIGHT) clip_side(sPx, sPy, WIDTH * 16 - 1, 1);
        if (any & OC_TOP) clip_side(sPy, sPx, 0, 0);
        if (any & OC_BOTTOM) clip_side(sPy, sPx, HEIGHT * 16 - 1, 1);
    }
    sWant = 0; sHalf = p->n & 64 && render_clear && !back && !sLaying;
    if (sN >= 3 && !sHalf && !sLaying && !(p->n & 32 && render_veil) && p->map && render_textures && texture_ground && (any & (OC_NEAR | OC_WIDE) || (depth < ((p->ny > 11585 || p->ny < -11585) ? texture_ground : texture_depth) && depth > 0))) {
        sWant = p; sWantBack = back;
    }
    if (sN >= 3) { if (gPainting) gPainting(index, 0); fill(color); if (gPainting) gPainting(index, 1 + mode); }
    sWant = 0; sHalf = 0;
}

/* ---------- flat pictures: tools/cutouts.py ---------- */
static void span(int r, int l, int e, u8 color) {
    if (l < 0) l = 0;
    if (e > WIDTH) e = WIDTH;
    for (; l < e; l++) sPicture[r * WIDTH + l] = color;
}

static void flat(s16 cx, s16 base, s16 w, s16 h, int shape, s16 off) {
    int top = (s16) (base - h + 8) >> 4, bottom = (s16) (base + 8) >> 4, n = bottom - top, r, x = cx >> 4;
    const u8 *shapes = (const u8 *) ROM(((const u32 []) { ROM_SHAPES, ROM_SHAPES1_, ROM_SHAPES2_, ROM_SHAPES3_, ROM_HERE19, ROM_HERE4, ROM_HERE13, ROM_HERE23, ROM_SHAPESOVER_, ROM_SHAPESBLACK_ - 2 })[kSizes[shape & 0x3FFF].flags >> 2]);
    const u16 *rows = (const u16 *) (((shape & 0x3FFF) >= SHAPE_OVER && (shape & 0x3FFF) < SHAPE_BLACK ? shapes : (const u8 *) ROM(ROM_SHAPES)) + kSizes[shape & 0x3FFF].rows);
    int mirrored = kSizes[shape & 0x3FFF].flags & 2, faded = shape & 0x8000 ? 1 : shape & 0x4000 ? 3 : 0;
    u16 step, v, few = 0;
    if (n < 1) { n = 1; top = bottom - 1; }
    step = 8192 / n;
    if (off) bottom -= mul_q15(n, off);
    v = step >> 1;
    if (top < 0) { v += -top * step; top = 0; }
    if (step >= 820) rows += 48, few = 1, step >>= 1, v >>= 1; else if (step >= 410) rows += 32, few = 1;      /* not more than 10 lines, than 20 */
    if (bottom > HEIGHT) bottom = HEIGHT;
    for (r = top; r < bottom; r++, v += step) {
        const u8 *q = shapes + rows[v >> 8 >> few];
#define PART(k) ((s16) (q[k] << 8))         /* 4096: half the width */
        int a, b;
        if (!rows[v >> 8 >> few] || r & faded) continue;
        if (mirrored) {
            for (a = x + hi(-w, PART(0)) + 1, q++; q[0]; a = b, q += 2) {
                b = x + hi(-w, PART(1));
                if (q[0] != 1) span(r, b, a, q[0]);
            }
            continue;
        }
        for (a = x + hi(w, PART(0)), q++; q[0]; a = b, q += 2) {
            b = x + hi(w, PART(1)) + 1;
            if (q[0] != 1) span(r, a, b, q[0]);
        }
    }
}

static void mark(int n, int mode) { /* one of the level's */
    const u16 *q = sMarks + 2 * n;
    u16 shape = q[1] & 0x7FFF;
    struct Seen *s = &sSeen[q[0] >> 3];
    s16 x, y, w, h;
    int o;
    if ((shape & ~1) == SHAPE_FLAME) shape = render_flames[shape & 1];
    h = kSizes[shape].h;
    if (s->oc >> 12 != sStamp) {
        const struct Vert *v = (const struct Vert *) ((const u8 *) sVerts + q[0]);
        s16 c[3];
        rotate(v->x, v->y, v->z, c);
        see(c, s);
        s->oc |= sStamp << 12;
    }
    if (s->oc & (OC_NEAR | OC_WIDE) || h >= s->z) return;
    w = kSizes[shape].w;
    if (kSizes[shape].flags & 1) w = q15(w, render_spin);
    project(w, h, s->z, &x, &y);
    w = x - WIDTH * 8; h = HEIGHT * 8 - y;
    if (s->sx + w < 0 || s->sx - w >= WIDTH * 16 || s->sy < 0 || s->sy - h >= HEIGHT * 16) return;
    if (!mode) {
        int own = -1, last = -1, j, c;
        const struct Vert *at = (const struct Vert *) ((const u8 *) sVerts + q[0]);
        for (j = 0; j < sLaters; j++) if (!(sLater[j] & 1) && sLaterAfter[j] > last) { /* does it stand on one that waits, or before it? */
            const struct Poly *p = &sPolys[sLater[j] >> 1]; int n = p->n & 15, l = 0, rr = 0, u = 0, d = 0, near = 0;
            s16 m = hi(p->nx, at->x) + hi(p->ny, at->y) + hi(p->nz, at->z) - p->d, side = hi(p->nx, V.x) + hi(p->ny, V.y) + hi(p->nz, V.z) - p->d;
            if (side < 0) m = -m;
            if ((s16) (m + 12) < 0) continue;
            for (c = 0; c < n; c++) { struct Seen *z = &sSeen[p->v[c] >> 3]; if (z->oc & (OC_NEAR | OC_WIDE)) near = 1; l += z->sx < s->sx - w; rr += z->sx > s->sx + w; u += z->sy < s->sy - h; d += z->sy > s->sy; }
            if (near || (l < n && rr < n && u < n && d < n)) last = sLaterAfter[j];
        }
        for (o = render_count; o--;) {
            const struct Actor *a = &render_actors[render_order[o] >> 5];
            if (s->sx - w <= a->x1 && s->sx + w >= a->x0 && s->sy - h <= a->y1 && s->sy >= a->y0) {
                s16 half = a->w >> 1;   /* a mesh fills only the middle of its box */
                if (s->z < a->depth) { own = o; break; }
                if (o <= last && (a->kind != 4 || ((s16) (a->cx + half - (s->sx - w)) >= 0 && (s16) (s->sx + w + half - a->cx) >= 0 && (s16) (a->cy + half - (s->sy - h)) >= 0 && (s16) (s->sy + half - a->cy) >= 0))) last = -1;
            }
        }
        if (last > own) own = last;
        if (own >= 0 && later(n * 2 + 1, own)) return;
    }
    if (gMarking) gMarking(s->z, 0);
    flat(s->sx, s->sy, w, h, shape, 0);
    if (gMarking) gMarking(s->z, 1);
}

static void render_place(void) {
    struct Actor *a = &render_actors[render_count];
    s16 c[3], x, y;
    rotate(a->x, a->y, a->z, c);
    a->depth = c[2];
    if (c[2] < NEAR || c[0] >= 2 * c[2] || -c[0] >= 2 * c[2] || c[1] >= 2 * c[2] || -c[1] >= 2 * c[2] || a->h >= 2 * c[2] || a->w >= 2 * c[2]) {
        a->cx = c[0]; a->cy = c[1]; a->kind = -1;
        return;
    }
    project(c[0], c[1], c[2], &a->cx, &a->cy);
    project(a->w, a->h, c[2], &x, &y);
    a->w = x - WIDTH * 8; a->h = HEIGHT * 8 - y;
    a->x0 = a->cx - a->w; a->x1 = a->cx + a->w; a->y0 = a->cy - a->h; a->y1 = a->cy;
    if (a->x1 < 0 || a->x0 >= WIDTH * 16 || a->y0 >= HEIGHT * 16 || (a->kind == 2 && a->y1 < 0)) a->kind = -1;
}

static void draw_mesh(const struct MeshDraw *d) {
    const struct Poly *level = sPolys;
    const s16 *v = (const s16 *) d->at_verts;
    struct View view = V;
    int i, k;
    for (i = 0; i < d->verts; i++, v += 4) {
        struct Seen *s = &sSeen[VERTS + STAMPS + i];
        for (k = 0; k < 3; k++) sSpace[i][k] = d->t[k] + hi(v[0] * 2, d->k[3 * k]) + hi(v[1] * 2, d->k[3 * k + 1]) + hi(v[2] * 2, d->k[3 * k + 2]) + 1;
        see(sSpace[i], s);
        s->oc |= sStamp << 12;
    }
    V.x = d->c[0]; V.y = d->c[1]; V.z = d->c[2];
    sPolys = (const struct Poly *) d->at_faces;
    if (d->own) { /* the camera's axes as they are from it */
        const u8 *maps = sMaps; s16 r[3][3]; int j, reach = texture_depth, ground = texture_ground; s16 far_ = sFarthest;
        if (texture_depth < sThings) texture_depth = sThings;
        if (texture_ground < sThings) texture_ground = sThings;
        if (sFarthest > sThingsFar) sFarthest = sThingsFar;
        for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) { r[i][j] = R[i][j]; R[i][j] = q15(d->k[3 * i + j], render_rows[i]); }
        sMaps = (const u8 *) sPolys; sLastMap = 0;
        for (i = 0; i < d->faces; i++) polygon(i, 2);
        for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) R[i][j] = r[i][j];
        sMaps = maps; sLastMap = 0; texture_depth = reach; texture_ground = ground; sFarthest = far_;
    } else
    for (i = 0; i < d->faces; i++) polygon(i, 2);
    sPolys = level; V = view;
}

void render_world(u8 *picture) {
    const u16 *l = cell_list();
    int i, o;
    u16 e;
    sPicture = picture;
    sLaters = 0; sLaying = render_sheets != 0;
    for (; (e = *l) != 0xFFFF; l++) {
        if (e == 0xFFFE) { sLaying = 0; continue; }
        e >>= 1;
        if (e >= sFirstMark) { do { if (!(render_skip[e] & 3)) mark(e - sFirstMark, 0); e++; } while (sMarks[2 * (e - sFirstMark) + 1] & 0x8000); /* and those that go with it */ }
        else polygon(e, 0);
    }
    for (o = 0; o < render_count; o++) {
        const struct Actor *a = &render_actors[render_order[o] >> 5];
        gActorDepth = a->depth;
        if (a->kind == 0) draw_mario();
        else if (a->kind == 2) flat(a->cx, a->cy, a->w, a->h, a->shape, a->off);
        else if (a->kind == 6) { const struct Speck *s = &sSpecks[a->shape / sizeof *s], *end = &sSpecks[a->off / sizeof *s]; for (; s < end; s++) flat(s->cx, s->cy, s->w, s->h, s->shape, 0); }
        else draw_mesh(&render_meshes[a->mesh / sizeof(struct MeshDraw)]);
        for (i = 0; i < sLaters; i++) if (sLaterAfter[i] == o) { if (sLater[i] & 1) mark(sLater[i] >> 1, 1); else polygon(sLater[i] >> 1, 1); }
    }
}

#endif

#ifdef ON_PC
/* ---------- Mario's place ---------- */
static s16 row(const s16 *m, s16 x, s16 y, s16 z) { return hi(x, m[0]) + hi(y, m[1]) + hi(z, m[2]) + 1; }
static int put(const s16 *c, s16 *k, s16 *sx, s16 *sy) { /* a point; k: 2^20 / its depth. 0: do not draw */
    s16 x = c[0], y = c[1], z = c[2], w;
    int s = 6;
    if (z < 160 || z >= 16384 || x > z || -x > z || y > z || -y > z) return 0;
    while (z >= 16384 >> s) s--;
    w = kZ[z << s];
    *k = w >> (7 - s);
    *sx = WIDTH * 8 + hi((s16) (x << s), w);
    *sy = HEIGHT * 8 - hi((s16) (y << s), w);
    return 1;
}

static struct { u32 shades; u16 shift; s16 m; } sSets[2];
#endif
/* His head, a picture of tools/heads.py: which, and what a pixel to the right and one down are in it, 1/256 points */
struct Head { u16 at, first; s16 ux, vx, uy, vy; u16 size, bank; };
#ifdef ON_PC
static struct Head sHeads[2];
#else
extern struct Head render_heads[2]; extern struct MarioLook { u32 shades; u16 shift, m; } render_msets[2];
#define sHeads render_heads
#define sSets render_msets
#endif
#ifdef ON_PC
static struct { u32 from, to; } lz_in;
static void lz(void) {          /* sa1/head.S's: tools/lz.py */
    const u8 *p = ROM(lz_in.from); u8 *to = (u8 *) ROM(lz_in.to);
    for (;;) {
        u8 t = *p++; u32 n = t >> 4, back;
        if (n == 15) do n += *p; while (*p++ == 255);
        while (n--) *to++ = *p++;
        back = p[0] | p[1] << 8; p += 2;
        if (!back) return;
        n = t & 15;
        if (n == 15) do n += *p; while (*p++ == 255);
        for (n += 4; n--; to++) *to = to[-(s32) back];
    }
}
#else
extern struct { u32 from, to; } lz_in;
void lz(void);                  /* sa1/head.S */
#endif
/* His head's picture for each set, behind his rows (snes/main.s): of heads.bin, bare.bin or wings.bin */
#define LOOK_AT(set) (0x3D00 + (set) * 0x4000)
static void render_heads_none(void) { sHeads[0].bank = sHeads[1].bank = 0x41; }      /* there is none to unpack until render_mario has chosen one */
void render_looks(void) {
    u16 i;
    u8 s, look;
    for (s = 0; s < 2; s++) {
        struct Head *h = &sHeads[s];
        u8 *to = (u8 *) ROM(0x410000ul + LOOK_AT(s));
        look = sSets[s].shift >> 8;
        if (h->bank == 0x41) continue;
        i = h->at; h->at = LOOK_AT(s); h->bank = 0x41;
        if ((look & 12) == 8) { /* the picture is half as wide again */
            h->ux = hi(h->ux * 2, 21845); h->uy = hi(h->uy * 2, 21845); h->vx = hi(h->vx * 2, 21845); h->vy = hi(h->vy * 2, 21845);
            h->size = h->size > 42 ? 63 : h->size * 3 >> 1;
        }
        if (sLooked[s].at == i && sLooked[s].look == look) continue;
        sLooked[s].at = i; sLooked[s].look = look;
        { u32 from = look & 4 ? ROM_BARE : look & 8 ? ROM_WINGS : ROM_HEADPICS;
          lz_in.from = from + ((const u16 *) ROM(from))[((u16) (i - (u16) ROM_HEADS) >> 8) + ((look & 12) == 8 && look & 16 ? 63 : 0)]; lz_in.to = 0x410000ul + LOOK_AT(s); lz(); }
        if (look & 1) { /* its colours, four of each: the cap, the eyes, the moustache */
            static const u8 kMetal[28] = { 218, 200, 201, 203, 218, 218, 219, 200, 200, 201, 202, 203, 200, 201, 202, 203, 200, 201, 202, 203, 218, 218, 219, 219, 219, 218, 218, 219 };
            for (i = 0; i < 256; i++) if (to[i]) to[i] = kMetal[(u8) (to[i] - 192)];
        }
        if (look & 2) for (i = 0; i < 256; i++) if ((i ^ i >> 4) & 1) to[i] = 0;
    }
}
#ifdef ON_PC
static void head_view(const s8 *a, const s16 *k, s16 kk, struct Head *h) { /* a: where its right, up and ahead are; k: the axes on the screen */
    const u8 *t = ROM(ROM_HEADS);
    s16 to[3], e[2], c, s, x, z, m, n;
    int i, yaw, mirror;
    for (i = 0; i < 3; i++) to[i] = -(k[6] * a[3 * i] + k[7] * a[3 * i + 1] + k[8] * a[3 * i + 2]); /* the camera from there */
    mirror = to[0] < 0;
    x = mirror ? -to[0] : to[0]; z = to[2] < 0 ? -to[2] : to[2];
    m = x > z ? x : z; n = x > z ? z : x;
    yaw = (n >> 2) > hi(m, 10945) ? 2 : (n >> 2) > hi(m, 3259) ? 1 : 0;     /* 33.75 and 11.25 degrees */
    if (x > z) yaw = 4 - yaw;
    if (to[2] < 0) yaw = 8 - yaw;
    h->at = (u16) ROM_HEADS + (t[HEAD_ROWS + ((to[1] >> 8) + 128)] * 9 + yaw) * 256; h->bank = ROM_HEADS >> 16;
    c = ((const s16 *) (t + HEAD_COS))[yaw]; s = ((const s16 *) (t + HEAD_SIN))[yaw];
    if (mirror) s = -s;
    e[0] = e[1] = 0;                                        /* the picture's right on the screen */
    for (i = 0; i < 3; i++) {
        s16 r = (s16) (c * a[i] - s * a[6 + i]) * 4;
        e[0] += hi(k[i], r); e[1] -= hi(-k[3 + i], r);
    }
    e[0] = (u16) e[0] << 4; e[1] = (u16) e[1] << 4;
    if (gPose.grow) { e[0] = q15(e[0], gPose.high); e[1] = q15(e[1], gPose.high); kk = q15(kk, gPose.high); }     /* it stays round */
    n = (hi(kk, HEAD_SCALE) + 1) >> 1;
    if (n < 7) n = 7;
    if (n > 63) n = 63;
    h->size = n;
    m = ((const s16 *) (t + HEAD_STEPS))[n];
    x = hi(e[0], m) * 2; z = hi(e[1], m) * 2;
    h->ux = hi(x, 23593); h->uy = hi(z, 18063);             /* pixels are not square: 5 / 6, 20 / 21 */
    h->vx = -hi(z, 20644); h->vy = hi(x, 20644);
    h->first = 0x800;
    if (mirror) { h->ux = -h->ux; h->uy = -h->uy; h->first = 0x7FF; }
}
static u8 sSet, sHave, sPend;   /* the one in use; is it any good; the other one is wanted */
#ifdef ON_PC
static struct MarioSet sCorners2[2];
static void corners(const s16 *k, const s16 *from, const u8 *v, int to) {
    struct MarioSet *o = &sCorners2[to];
    const u8 *t = ROM(ROM_MARIO_MODEL + MARIO_TAIL);
    static u8 z[MARIO_VERTS];
    s16 first[64], next[MARIO_TRIS];
    int i, j, n;
    for (i = 0; i < MARIO_VERTS; i++) { /* 1/256 pixels. The SNES has tables for each half of a byte, and the carry goes on into the next sum */
        u16 sum[3], carry = 0;
        for (n = 0; n < 3; n++) for (j = 0; j < 3; j++) {
            s16 f = j == 2 ? k[6 + n] * 4 : k[3 * j + n]; int q = v[n * MARIO_VERTS + i]; u32 t = (u16) (n ? 0 : from[j] + (q >> 4) * f);
            if (n) { t = (u32) sum[j] + (u16) ((q >> 4) * f) + carry; carry = t >> 16; }
            t = (t & 0xFFFF) + (u16) ((q & 15) * (f >> 4)) + carry; carry = t >> 16;
            sum[j] = t;
        }
        o->x[i] = sum[0] >> 8; o->y[i] = sum[1] >> 8; z[i] = sum[2] >> 8;
    }
    for (i = 0; i < 64; i++) first[i] = -1;
    for (i = MARIO_TRIS - 1; i >= 0; i--) {
        int a = t[i], b = t[i + MARIO_TRIS], c = t[i + 2 * MARIO_TRIS], d;
        if ((s16) ((o->x[b] - o->x[a]) * (o->y[c] - o->y[a]) - (o->x[c] - o->x[a]) * (o->y[b] - o->y[a])) >= 0 && i < MARIO_TRIS - 1) continue;
        d = (u8) (z[a] + z[b] + z[c]) >> 2;
        next[i] = first[d];
        first[d] = i;
    }
    for (n = 0, i = 63; i >= 0; i--) for (j = first[i]; j >= 0; j = next[j]) o->order[n++] = j;
    o->order[n] = 0xFF;
}
#endif
/* tools/poses.py: a pose that is kept as what it has that another has not. snes/main.s: m_packed */
#define SHADES_OF(to) ((to) ? 0x41C760u : 0x41BFA0u)     /* sa1/render.S. Behind render_slots; behind the saves and the pads */
static u8 sPose[3 * MARIO_VERTS + MARIO_TRIS];
static const u8 *unpack(const u8 *r, u8 *shades) {
    const u8 *b = ROM(ROM_MARIO_FRAMES + 8ul * *(const u16 *) (r + 18) + 8), *p = r + 164;
    int i;
    for (i = 0; i < 3 * MARIO_VERTS; i++) sPose[i] = b[i] + (r[20 + i / 4 * 2 + (i & 1)] >> (i & 2 ? 4 : 0) & 15) - 8;
    for (; i < 3 * MARIO_VERTS + MARIO_TRIS; i++) sPose[i] = b[i];
    for (i = 0; i < 3 * MARIO_VERTS + MARIO_TRIS; i++) if (r[126 + i / 8] >> (i & 7) & 1) sPose[i] = *p++;
    for (i = 0; i < MARIO_TRIS; i++) shades[i] = sPose[3 * MARIO_VERTS + i];
    return sPose;
}
static void want(const s16 *k, const s16 *from, const u8 *pose, int to) { corners(k, from, pose, to); } /* sa1/render.S: JOBROW */

void render_mario(void) {
    const u16 *model = ROM(ROM_MARIO_MODEL + 8 * MARIO_TRIS);
    const s16 *f;
    s16 r[3][3], c[3], g[3], k, m, radius, sy, cy;
    u32 at;
    int i, j;
    u8 have = sHave, pend = sPend, to, packed;
    sMario.on = 0; sHave = sPend = 0;
    if (!gPose.on) return;
    sy = sine(gPose.yaw); cy = cosine(gPose.yaw);
    at = model[MARIO_LISTS / 2 - 4 * MARIO_TRIS + model[MARIO_ANIMS + gPose.anim] / 2 + ((const u8 *) model)[MARIO_WHICH - 8 * MARIO_TRIS + model[gPose.anim] + gPose.frame]]; packed = at >= MARIO_PACKED; at = at * 8 + ROM_MARIO_FRAMES;
    f = ROM(at);
    r[0][0] = cy; r[0][1] = 0; r[0][2] = -sy;
    r[1][0] = 0; r[1][1] = 32767; r[1][2] = 0;
    r[2][0] = sy; r[2][1] = 0; r[2][2] = cy;
    if (gPose.pitch | gPose.roll) {
        s16 sx = sine(gPose.pitch), cx = cosine(gPose.pitch), sz = sine(gPose.roll), cz = cosine(gPose.roll);
        s16 sxsy = q15(sx, sy), sxcy = q15(sx, cy);
        r[0][0] = q15(cy, cz) + q15(sxsy, sz); r[0][1] = q15(cx, sz); r[0][2] = q15(sxcy, sz) - q15(sy, cz);
        r[1][0] = q15(sxsy, cz) - q15(cy, sz); r[1][1] = q15(cx, cz); r[1][2] = q15(sxcy, cz) + q15(sy, sz);
        r[2][0] = q15(cx, sy); r[2][1] = -sx; r[2][2] = q15(cx, cy);
    }
    for (i = 0; i < 3; i++) g[i] = f[i];
    if (gPose.grow) for (i = 0; i < 3; i++) { g[i] = mul_8(g[i], gPose.grow); r[1][i] = q15(r[1][i], gPose.high); }
    sMario.x = gPose.x + q15(g[0], r[0][0]) + q15(g[1], r[1][0]) + q15(g[2], r[2][0]);
    sMario.y = gPose.y + q15(g[0], r[0][1]) + q15(g[1], r[1][1]) + q15(g[2], r[2][1]);
    sMario.z = gPose.z + q15(g[0], r[0][2]) + q15(g[1], r[1][2]) + q15(g[2], r[2][2]);
    radius = f[3];
    {
        s16 dx = (s16) (sMario.x - V.x) * 2, dy = (s16) (sMario.y - V.y) * 2, dz = (s16) (sMario.z - V.z) * 2;
        for (i = 0; i < 3; i++) c[i] = row(M[i], dx, dy, dz);
    }
    if (!put(c, &k, &sMario.cx, &sMario.cy)) return;
    if (gPose.grow) k = mul_8(k, gPose.grow);
    m = hi(radius << 7, k) + 16;
    if (pend) sSet ^= 1;                /* what the last picture asked for */
    if (!have && !pend) sSets[sSet].m = 0;
    i = m;
    if (m < sSets[sSet].m) m = sSets[sSet].m;
    sMario.x0 = sMario.cx - m; sMario.x1 = sMario.cx + m;
    sMario.y0 = sMario.cy - m; sMario.y1 = sMario.cy + m;
    if (sMario.x1 < 0 || sMario.x0 >= WIDTH * 16 || sMario.y1 < 0 || sMario.y0 >= HEIGHT * 16) return;
    sMario.on = sMario.x0 >= 0 && sMario.x1 < WIDTH * 16 && sMario.y0 >= 0 && sMario.y1 < HEIGHT * 16 ? 1 : 2;
    m = i;
    sHave = 1;
    if (!pend) { /* for the next picture; for this one too if there is nothing else */
        s16 from[3];
        to = have ? sSet ^ 1 : sSet;
        sPend = have;
        for (j = 0; j < 3; j++) {
            for (i = 0; i < 3; i++) {
                s16 d = hi(r[j][0], M[i][0]) + hi(r[j][1], M[i][1]) + hi(r[j][2], M[i][2]); /* Q14 */
                d = i == 2 ? d >> 6 : hi(d, k) * 2;
                sMario.k[3 * i + j] = i == 1 ? -d : d;
            }
        }
        for (i = 0; i < 3; i++) from[i] = (i == 2 ? 174 * 64 : 2056 * 16) - (sMario.k[3 * i] + sMario.k[3 * i + 1] + sMario.k[3 * i + 2]) * (i == 2 ? 32 : 8); /* the corners have 128 too much */
        sSets[to].shades = packed ? SHADES_OF(to) : at + 8 + 3 * MARIO_VERTS; sSets[to].shift = (u16) (gPose.yaw + 0x2000) >> 14 | (u16) gPose.look << 8; sSets[to].m = m;
        want(sMario.k, from, packed ? unpack(ROM(at), (u8 *) ROM(SHADES_OF(to))) : ROM(at + 8), to);
        head_view(ROM(packed ? at + 8 : at + 8 + 3 * MARIO_VERTS + MARIO_TRIS), sMario.k, k, &sHeads[to]);
    }
    sMario.shades = sSets[sSet].shades; sMario.shift = sSets[sSet].shift;
    sMario.dx = ((sMario.cx + 8) >> 4) - 128; sMario.dy = ((sMario.cy + 8) >> 4) - 128;

    /* the shadow: smaller the higher he is */
    sMario.shadow = 0;
    m = gPose.y - gPose.shadow;
    if (m < -100 || m > 1023) return;
    {
        s16 dx = (s16) (gPose.x - V.x) * 2, dy = (s16) (gPose.shadow - V.y) * 2, dz = (s16) (gPose.z - V.z) * 2, x, y, ax, az, ay;
        for (i = 0; i < 3; i++) c[i] = row(M[i], dx, dy, dz);
        if (V.y <= gPose.shadow || !put(c, &k, &x, &y)) return;
        radius = 52 - (m < 0 ? 0 : (u16) m >> 5);
        k = hi(radius << 7, k);         /* in 1/16 pixels */
        ax = q15(k, M[0][0]); az = q15(k, M[0][2]); ay = q15(k, M[1][0]); m = q15(k, M[1][2]);
        sMario.shadow = 1;
        for (i = 0; i < 8; i++) {
            static const s16 kCircle[10] = { 32767, 23170, 0, -23170, -32767, -23170, 0, 23170, 32767, 23170 };
            s16 u = kCircle[i], v = kCircle[i + 2], px = x + q15(ax, u) + q15(az, v), py = y - q15(ay, u) - q15(m, v);
            sMario.sx[i] = px; sMario.sy[i] = py;
            if (px < 0 || px > WIDTH * 16 - 1 || py < 0 || py > HEIGHT * 16 - 1) sMario.shadow = 2;
        }
    }
}

static void clip_fill(int clip, u8 color) {
    if (clip) {
        clip_side(sPx, sPy, 0, 0);
        clip_side(sPx, sPy, WIDTH * 16 - 1, 1);
        clip_side(sPy, sPx, 0, 0);
        clip_side(sPy, sPx, HEIGHT * 16 - 1, 1);
    }
    if (sN >= 3) fill(color);
}

/* A small triangle with whole pixels as corners, counterclockwise. Edges: 1/256 pixels a line */
static u16 edge(const s16 *u, const s16 *v, int p, int q, s16 *step) {
    int n = v[q] - v[p];
    *step = (s16) ((s32) (s16) ((u[q] - u[p]) * 2) * (n < 2 ? 32767 : 32768 / n) >> 8);
    return (u[p] << 8) + 128 + (*step >> 1);
}

static void small(const s16 *u, const s16 *v, u8 color) {
    int a, b, c, r, k;
    u16 l, h;
    s16 dl, dh;
    a = v[1] < v[0] ? (v[2] < v[1] ? 2 : 1) : (v[2] < v[0] ? 2 : 0);    /* the top; down the left side to b */
    b = a == 2 ? 0 : a + 1; c = b == 2 ? 0 : b + 1;
    r = v[a];
    if (v[b] > r) l = edge(u, v, a, b, &dl);
    if (v[c] > r) h = edge(u, v, a, c, &dh);
    for (;; r++) {
        if (r == v[b]) { if (v[c] <= r) break; l = edge(u, v, b, c, &dl); }
        if (r == v[c]) { if (v[b] <= r) break; h = edge(u, v, c, b, &dh); }
        COUNT(gSpans, 1);
        for (k = l >> 8; k < h >> 8; k++) sPicture[r * WIDTH + k] = color;
        l += dl; h += dh;
    }
}

static void draw_head(int cx, int cy) {
    const struct Head *h = &sHeads[sSet];
    const u8 *pic = ROM(h->at | (u32) h->bank << 16), *widths = ROM(ROM_HEADS + HEAD_WIDTHS + 32 * h->size);
    int x, y;
    if (cx < 0 || cx > WIDTH - 1) return;
    for (y = -widths[31]; y <= widths[31]; y++) {
        int w = widths[y < 0 ? -y : y], r = cy + y, from;
        if (r < 0 || r >= HEIGHT || (r == 0 && cx < 32)) continue;
        from = ((s16) (0x800 + y * h->vy) >> 8) * 16 + ((s16) (h->first + y * h->uy) >> 8);
        for (x = -w; x <= w; x++) {
            u8 c;
            if (cx + x < 0 || cx + x > WIDTH - 1) continue;
            c = pic[(from + ((s16) (x * h->vx + 128) >> 8) * 16 + ((s16) (x * h->ux + 128) >> 8)) & 255];
            if (c) sPicture[r * WIDTH + cx + x] = c;
        }
    }
}

static void draw_mario(void) {
    const struct MarioSet *o = &sCorners2[sSet];
    const u8 *shades = ROM(sMario.shades), *l;
    const u16 *t = ROM(ROM_MARIO_MODEL);
    int i, k;
    { extern char *getenv(const char *); extern int printf(const char *, ...); if (getenv("CORNERS")) { printf("set %d on %d shift %x at %d %d box %d %d %d %d shadow %d\nx", sSet, sMario.on, sMario.shift, sMario.dx, sMario.dy, sMario.x0, sMario.x1, sMario.y0, sMario.y1, sMario.shadow); for (i = 0; i < MARIO_VERTS; i++) printf(" %d", o->x[i]); printf("\ny"); for (i = 0; i < MARIO_VERTS; i++) printf(" %d", o->y[i]); printf("\no"); for (i = 0; i < MARIO_TRIS && o->order[i] != 255; i++) printf(" %d", o->order[i]); printf("\ns"); for (i = 0; i < MARIO_TRIS; i++) printf(" %d", shades[i]); printf("\n"); } }     /* to compare with 41:C040 of the console */
    if (sMario.shadow) {
        for (i = 0; i < 8; i++) { sPx[i] = sMario.sx[i]; sPy[i] = sMario.sy[i]; }
        sN = 8;
        clip_fill(sMario.shadow > 1, SHADOW);
    }
    for (l = o->order; *l != 0xFF; l++) {
        const u16 *q = t + 4 * *l;
        u8 color = (sMario.shift & 0x100 ? q[3] >> 8 : q[3]) | (shades[*l] >> 2 * (sMario.shift & 3) & 3);
        s16 u[3], v[3];
        if (*l == MARIO_TRIS - 1) { draw_head(o->x[MARIO_VERTS - 1] + sMario.dx, o->y[MARIO_VERTS - 1] + sMario.dy); continue; }
        for (k = 0; k < 3; k++) { u[k] = o->x[q[k] / 6] + sMario.dx; v[k] = o->y[q[k] / 6] + sMario.dy; }
        if (sMario.on == 1 && !(sMario.shift & 0x200)) { small(u, v, color); continue; }
        for (k = 0; k < 3; k++) { sPx[k] = u[k] << 4; sPy[k] = v[k] << 4; }
        sN = 3;
        sHalf = sMario.shift >> 9 & 1;
        clip_fill(sMario.on > 1, color);
        sHalf = 0;
    }
}
#endif
