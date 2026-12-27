// Before every source file
#pragma once
// doomtype.h's boolean, an int, has 32 bits here: 16 take half the code and time
#define __BYTEBOOL__
#include <stdbool.h>
typedef short boolean;
typedef unsigned char byte;
unsigned long SA1_Reciprocal(unsigned short v); // div.S
extern const unsigned char sa1_bits[8];   // play.S

// What sa1_segs (segs.S) draws, at $0300
typedef struct
{
	const unsigned char* columns;
	unsigned short widthmask, cshift, mid; // mid: 7 bits of row, 9 of fraction
} segtex_t;
typedef struct
{
	unsigned short x, stop;
	long scale, scalestep, top, topstep, bottom, bottomstep, high, highstep, low, lowstep;
	unsigned short markceiling; // 1, or 2 for the sky
	unsigned short markfloor, textured, hasmid, hastop, hasbottom, masked, ceilingcolor, floorcolor;
	unsigned short angle, distance, offset;
	segtex_t midtex, toptex, bottomtex;
	const unsigned char* colormap;
	unsigned short ceilingclip, floorclip, solidcol, maskedcol; // in bank $40
	unsigned short block, didsolid;
} segloop_t;
#define SEGLOOP (*(segloop_t*)0x000300)
typedef char assert_segloop[sizeof(segloop_t) == 0x72 ? 1 : -1];
void sa1_segs(void);
void sa1_view(void); // the view is about to be drawn; sets SEGLOOP.block
unsigned short sa1_slope(unsigned short n, unsigned short d); // div.S: 2048 * n / d, n < d

// walk.S: its arguments, words and pointers at $0300 (see there)
#define WALK16(at) (*(volatile unsigned short*)(0x000300 + (at)))
#define WALKP(at)  (*(const void* volatile*)(0x000300 + (at)))
short sa1_subsector(short node);
short sa1_sight(short node);
short sa1_blocked(short line);
short sa1_nearline(short first);
short sa1_nearthing(short k);
unsigned short sa1_inblock(unsigned short mobj);
short sa1_viewnext(short node);
short sa1_cull(short next);
unsigned short sa1_firstds(unsigned short vis);
unsigned short sa1_nextds(void);
unsigned short sa1_clipds(void);
void sa1_masked(void); // segs.S
// math.S: lines and traces; the pointers in bank $40
short sa1_copyside(long x, long y, unsigned short line);
short sa1_traceside(long x, long y);
long sa1_crossing(unsigned short trace, unsigned short line);
void sa1_seen(void); // segs.S
void sa1_sprite(unsigned short vis, unsigned short floorclip, unsigned short ceilingclip); // segs.S
void sa1_edge(short h, unsigned short at);

// tools/arrays.py uses these: an element of an array below 64 KB, and an element's number
#define AT(a, i) (*(__typeof__(&(a)[0]))((const char*)(a) + (unsigned short)((unsigned short)(i) * (unsigned short)sizeof((a)[0]))))
#define NEARDIFF(p, a) (unsigned short)((unsigned short)(unsigned long)(p) - (unsigned short)(unsigned long)(a))
#define SECNUM(p) ((short)(NEARDIFF(p, _g_sectors) >> 3))
#define SEGNUM(p) ((unsigned short)((unsigned short)(NEARDIFF(p, _g_segs) >> 1) * 36409u)) // / 18: 9 * 36409 = 1 mod 65536
// near: in bank $40
void sa1_zero(void* near, unsigned short bytes); // walk.S
short sa1_offview(short x, short y); // play.S

// Whether one-sided lines hide all of one subsector from all of the other: tools/mkrom.py, apart
extern const unsigned char* sa1_groups;
extern const unsigned char* sa1_apart;
extern const unsigned char* sa1_clearat; // where no line is near: tools/mkrom.py, clear
extern unsigned short sa1_clearw, sa1_clearh;
static inline unsigned char P_Apart(short a, short b)
{
  const unsigned char f = sa1_groups[a], g = sa1_groups[b];
  return sa1_apart[(unsigned short)(f * 18 + (g >> 3))] & sa1_bits[g & 7];
}
// Doom's P_DivlineSide compares x with the y of a level split along the x axis. If one has the whole x from which
// a trace starts and that y is between its ends, the trace can miss half of the level.
extern const unsigned char* sa1_odd;
static inline unsigned char P_OddTrace(short x, short y, short y2)
{
  if (y > x ? y2 > x : y < x && y2 < x)
    return 0;
  return sa1_odd[(unsigned short)x >> 3 & 127] & sa1_bits[x & 7];
}
extern unsigned char sa1_noiseknown; // p_pspr.c
extern short sa1_rowof; // think.S
struct mobj_s; short sa1_checksight(struct mobj_s* t1, struct mobj_s* t2); // walk.S
_Bool sa1_move(struct mobj_s* actor); // move.S
unsigned char sa1_setstate(struct mobj_s* mobj, unsigned short state); // think.S
short sa1_change(short k); // think.S
void sa1_clear(void); // think.S
void sa1_sort(void); // think.S
void sa1_friction(void* ext); // think.S
short sa1_xymove(struct mobj_s* mobj); // think.S
short sa1_widgets(void); // think.S
#define SA1_BUCKETS 256 // instead of BLOCKBUCKETS, 64: few things are met which are elsewhere. move.S and think.S have it too
extern short sa1_left;
short sa1_fullblock(short b, short n, const short* first); // think.S
