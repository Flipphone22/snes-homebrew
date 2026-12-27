#include "doomtype.h"
#include "i_platform.h"
#include "fastmap.h"
#include "assets.h"
#include "globdata.h"

void fetch(uint32_t offset, uint8_t* dst, uint32_t n);

#define NODES 32
#define TOP   32

extern int16_t numnodes;
static const fastnode_t topnodes[9][TOP] = TOP_NODES;    // the root and those next to it, from the root on

static const uint32_t map_nodes[9] = OFS_FAST_NODES;
static const uint32_t map_segs[9]  = OFS_SIGHT_SEGS;
static const uint32_t map_subs[9]  = OFS_SIGHT_SUBS;
static const uint32_t map_blocks[9] = OFS_FAST_BLOCKS;
static const uint32_t map_lines[9]  = OFS_BLOCK_LINES;
static const uint32_t map_things[9] = OFS_BLOCK_THINGS;
static const uint32_t map_boxes[9]  = OFS_SECTOR_BOXES;

static fastnode_t cache[NODES];
static int16_t    cached[NODES];
static const uint8_t* cachedmap; // its _g_subsecsector, which is set later than _g_gamemap


#define SUBSECTORS 64
static int16_t cachedsub[SUBSECTORS];
static uint8_t cachedsector[SUBSECTORS];


#define BLOCKS 16
static fastblock_t blockcache[BLOCKS];
static int16_t     cachedblock[BLOCKS];


static void F_CheckMap(void)
{
	if (cachedmap != _g_subsecsector)
	{
		cachedmap = _g_subsecsector;
		for (int i = 0; i < NODES; i++)
			cached[i] = -1;
		for (int i = 0; i < SUBSECTORS; i++)
			cachedsub[i] = -1;
		for (int i = 0; i < BLOCKS; i++)
			cachedblock[i] = -1;
	}
}


uint8_t F_SubsectorSector(int16_t num)
{
	F_CheckMap();
	const int i = num & (SUBSECTORS - 1);
	if (cachedsub[i] != num)
	{
		cachedsub[i] = num;
		cachedsector[i] = W_FetchUInt8(&_g_subsecsector[num]);
	}
	return cachedsector[i];
}


const fastnode_t* F_Node(int16_t num)
{
	const int depth = numnodes - 1 - num;
	if (depth < TOP)
		return &topnodes[_g_gamemap - 1][depth];

	F_CheckMap();
	const int i = num & (NODES - 1);
	if (cached[i] != num)
	{
		cached[i] = num;
		fetch(map_nodes[_g_gamemap - 1] + num * sizeof(fastnode_t), (uint8_t*)&cache[i], sizeof(fastnode_t));
	}
	return &cache[i];
}


void F_FetchSightSub(int16_t num, sightsub_t* sub)
{
	fetch(map_subs[_g_gamemap - 1] + num * (4 + SIGHTSEG_BYTES), (uint8_t*)sub, 4 + SIGHTSEG_BYTES);
}


void F_FetchSightSeg(int16_t num, sightseg_t* seg)
{
	fetch(map_segs[_g_gamemap - 1] + num * SIGHTSEG_BYTES, (uint8_t*)seg, SIGHTSEG_BYTES);
}


const fastblock_t* F_Block(int16_t num)
{
	F_CheckMap();
	const int i = num & (BLOCKS - 1);
	if (cachedblock[i] != num)
	{
		cachedblock[i] = num;
		fetch(map_blocks[_g_gamemap - 1] + num * sizeof(fastblock_t), (uint8_t*)&blockcache[i], sizeof(fastblock_t));
	}
	return &blockcache[i];
}


void F_BlockLines(int first, blockline_t* lines, int count)
{
	fetch(map_lines[_g_gamemap - 1] + first * sizeof(*lines), (uint8_t*)lines, count * sizeof(*lines));
}


void F_BlockThings(int first, blockthing_t* things, int count)
{
	fetch(map_things[_g_gamemap - 1] + first * sizeof(*things), (uint8_t*)things, count * sizeof(*things));
}


void F_SectorBox(int16_t num, int16_t* box)
{
	fetch(map_boxes[_g_gamemap - 1] + num * 8, (uint8_t*)box, 8);
}
