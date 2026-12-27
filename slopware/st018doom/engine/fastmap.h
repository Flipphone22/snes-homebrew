// Map data repacked by tools/build_assets.py for few, short fetches.
#ifndef FASTMAP_H
#define FASTMAP_H

#include <stdint.h>

// mapnode_t without the bounding boxes
typedef struct
{
	int16_t  x, y, dx, dy;
	uint16_t children[2];
} fastnode_t;

// What P_CrossSubsector wants to know of a seg and its line
typedef struct
{
	struct { int16_t x, y; } v1, v2;
	int16_t linenum;
	uint8_t frontsectornum, backsectornum;
	uint8_t flags;
} sightseg_t;
#define SIGHTSEG_BYTES 13

// A subsector with its first seg
typedef struct
{
	uint16_t   firstseg, numsegs;
	sightseg_t seg;
} sightsub_t;

// Valid until the next call
const fastnode_t* F_Node(int16_t num);
void F_FetchSightSub(int16_t num, sightsub_t* sub);
void F_FetchSightSeg(int16_t num, sightseg_t* seg);

// What a block has
typedef struct
{
	uint16_t firstline, firstthing;
	uint8_t  numlines, numthings;
} fastblock_t;

typedef struct
{
	uint16_t line;
	uint16_t box;           // left, right, bottom, top: 4 bits each, see build_assets.py
} blockline_t;

typedef struct
{
	int16_t thing, x, y;
	uint8_t type, unused;
} blockthing_t;

// Valid until the next call
const fastblock_t* F_Block(int16_t num);
#define BLOCKLINES  8       // as many as F_BlockLines and
#define BLOCKTHINGS 4       // F_BlockThings can fetch
void F_BlockLines(int first, blockline_t* lines, int count);
void F_BlockThings(int first, blockthing_t* things, int count);
void F_SectorBox(int16_t num, int16_t* box);

#endif
