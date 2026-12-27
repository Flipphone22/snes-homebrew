/* Emacs style mode select   -*- C++ -*-
 *-----------------------------------------------------------------------------
 *
 *
 *  PrBoom: a Doom port merged with LxDoom and LSDLDoom
 *  based on BOOM, a modified and improved DOOM engine
 *  Copyright (C) 1999 by
 *  id Software, Chi Hoang, Lee Killough, Jim Flynn, Rand Phares, Ty Halderman
 *  Copyright (C) 1999-2000 by
 *  Jess Haas, Nicolas Kalkhof, Colin Phipps, Florian Schulze
 *  Copyright 2005, 2006 by
 *  Florian Schulze, Colin Phipps, Neil Stevens, Andrey Budko
 *  Copyright 2023-2026 by
 *  Frenkel Smeijers
 *  Copyright 2026 by
 *  Jakob Jungreuthmayer
 *
 *  This program is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License
 *  as published by the Free Software Foundation; either version 2
 *  of the License, or (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 *  02111-1307, USA.
 *
 * DESCRIPTION:
 *      Movement/collision utility functions,
 *      as used by function in p_map.c.
 *      BLOCKMAP Iterator functions,
 *      and some PIT_* functions to use for iteration.
 *
 *-----------------------------------------------------------------------------*/

#include <stddef.h>
#include "d_player.h"
#include "r_main.h"
#include "p_maputl.h"
#include "p_map.h"
#include "p_setup.h"
#include "i_platform.h"
#include "info.h"
#include "m_random.h"
#include "w_wad.h"
#include "p_tick.h"

#include "globdata.h"


fixed_t _g_opentop;
fixed_t _g_openbottom;
fixed_t _g_openrange;
fixed_t _g_lowfloor;


divline_t _g_trace;


intercept_t* sa1_intercepts;    // and walk.S
intercept_t* sa1_interceptp;


//
// P_AproxDistance
// Gives an estimation of distance (not exact)
//

fixed_t CONSTFUNC P_AproxDistance(fixed_t dx, fixed_t dy)
{
  dx = D_abs(dx);
  dy = D_abs(dy);
  if (dx < dy)
    return dx+dy-(dx>>1);
  return dx+dy-(dy>>1);
}

//
// P_PointOnLineSide
// Returns 0 or 1
//
// killough 5/3/98: reformatted, cleaned up

typedef char assertLine[offsetof(line_t, v1) == 0 && offsetof(line_t, dx) == 10 && offsetof(line_t, dy) == 12 && sizeof(divline_t) == 16 && offsetof(divline_t, dx) == 8 ? 1 : -1];

// The line is a static copy, of what a side needs: word by word, as memcpy takes longer to start.
static __attribute__((always_inline)) inline void P_CopySide(const line_t* from, line_t* to)
{
  to->v1.x = from->v1.x;
  to->v1.y = from->v1.y;
  to->dx   = from->dx;
  to->dy   = from->dy;
}

static int16_t PUREFUNC P_PointOnLineCopySide(fixed_t x, fixed_t y, const line_t* line)
{
  if (line->dx && line->dy)
    return sa1_copyside(x, y, (uint16_t)(uint32_t)line);
  return
    !line->dx ? x <= (fixed_t)line->v1.x<<FRACBITS ? line->dy > 0 : line->dy < 0 :
    y <= (fixed_t)line->v1.y<<FRACBITS ? line->dx < 0 : line->dx > 0;
}

int16_t P_PointOnLineSide(fixed_t x, fixed_t y, const line_t* line)
{
  static line_t l;
  P_CopySide(line, &l);
  return P_PointOnLineCopySide(x, y, &l);
}

//
// P_BoxOnLineSide
// Considers the line to be infinite
// Returns side 0 or 1, -1 if box crosses the line.
//
// killough 5/3/98: reformatted, cleaned up

static int16_t PUREFUNC P_BoxOnLineCopySide(const fixed_t *tmbox, const line_t* ld)
{
    int16_t p;
    switch (ld->slopetype)
    {

    default: // shut up compiler warnings -- killough
    case ST_HORIZONTAL:
        return
                (tmbox[BOXBOTTOM] > (fixed_t)ld->v1.y<<FRACBITS) == (p = tmbox[BOXTOP] > (fixed_t)ld->v1.y<<FRACBITS) ?
                    p ^ (ld->dx < 0) : -1;
    case ST_VERTICAL:
        return
                (tmbox[BOXLEFT] < (fixed_t)ld->v1.x<<FRACBITS) == (p = tmbox[BOXRIGHT] < (fixed_t)ld->v1.x<<FRACBITS) ?
                    p ^ (ld->dy < 0) : -1;
    case ST_POSITIVE:
        return
                P_PointOnLineCopySide(tmbox[BOXRIGHT], tmbox[BOXBOTTOM], ld) ==
                (p = P_PointOnLineCopySide(tmbox[BOXLEFT], tmbox[BOXTOP], ld)) ? p : -1;
    case ST_NEGATIVE:
        return
                (P_PointOnLineCopySide(tmbox[BOXLEFT], tmbox[BOXBOTTOM], ld)) ==
                (p = P_PointOnLineCopySide(tmbox[BOXRIGHT], tmbox[BOXTOP], ld)) ? p : -1;
    }
}

int16_t P_BoxOnLineSide(const fixed_t *tmbox, const line_t* ld)
{
    static line_t l;
    P_CopySide(ld, &l);
    l.slopetype = W_FetchUInt8((const uint8_t*)&ld->slopetype);
    return P_BoxOnLineCopySide(tmbox, &l);
}

//
// P_PointOnDivlineSide
// Returns 0 or 1.
//
// killough 5/3/98: reformatted, cleaned up

static int16_t PUREFUNC P_PointOnDivlineSide(fixed_t x, fixed_t y, const divline_t *line)
{
  if (line->dx && line->dy)
    return sa1_traceside(x, y); // the line is always _g_trace
  return
    !line->dx ? x <= line->x ? line->dy > 0 : line->dy < 0 :
    y <= line->y ? line->dx < 0 : line->dx > 0;
}

//
// P_MakeDivline
//

static void P_MakeDivline(const line_t* li, divline_t *dl)
{
  dl->x = (fixed_t)li->v1.x<<FRACBITS;
  dl->y = (fixed_t)li->v1.y<<FRACBITS;
  dl->dx = (fixed_t)li->dx<<FRACBITS;
  dl->dy = (fixed_t)li->dy<<FRACBITS;
}


//
// P_InterceptVector
// Returns the fractional intercept point
// along the first divline.
// This is only called by the addthings
// and addlines traversers.
//

#define P_InterceptVector3(trace, line) sa1_crossing((uint16_t)(uint32_t)(trace), (uint16_t)(uint32_t)(line)) // math.S

//
// P_LineOpening
// Sets opentop and openbottom to the window
// through a two sided line.
// OPTIMIZE: keep this precalculated
//

sector_t* LN_BackSector(const line_t* l)
{
    const uint16_t side = LN_SIDENUM(l, 1);
    return side != NO_INDEX ? SIDE_SECTOR(side) : NULL;
}

void P_LineOpening(const line_t* linedef)
{
    // moved front and back outside P-LineOpening and changed
    // them to these so we can pick up the new friction value
    // in PIT_CheckLine()
    sector_t* openfrontsector;
    sector_t* openbacksector;

    if (LN_SIDENUM(linedef, 1) == NO_INDEX)      // single sided line
    {
        _g_openrange = 0;
        return;
    }

    openfrontsector = LN_FRONTSECTOR(linedef);
    openbacksector  = LN_BACKSECTOR(linedef);

    if (SEC_CEILINGHEIGHT(openfrontsector) < SEC_CEILINGHEIGHT(openbacksector))
        _g_opentop = SEC_CEILINGHEIGHT(openfrontsector);
    else
        _g_opentop = SEC_CEILINGHEIGHT(openbacksector);

    if (SEC_FLOORHEIGHT(openfrontsector) > SEC_FLOORHEIGHT(openbacksector))
    {
        _g_openbottom = SEC_FLOORHEIGHT(openfrontsector);
        _g_lowfloor = SEC_FLOORHEIGHT(openbacksector);
    }
    else
    {
        _g_openbottom = SEC_FLOORHEIGHT(openbacksector);
        _g_lowfloor = SEC_FLOORHEIGHT(openfrontsector);
    }
    _g_openrange = _g_opentop - _g_openbottom;
}

//
// THING POSITION SETTING
//

//
// Things the map spawns are not chained while they stay where the map put them: the chains
// then hold only what was linked since. The map's E1MxTL lists, per sector and block,
// the map things in reverse load order, as the chains would have them after their later
// links. Memory keeps a bit per thing. A map static never moves and is never shot, so its state follows from its first
// tics and the time since loading, and its heights are its sector's until a moving sector
// changes them; the mobj_t code sees is rebuilt whenever it is visited.
//

typedef struct
{
  int16_t x, y;
  uint8_t type;
  uint8_t angle;  // in 45 degree steps, | 0x80 for MF_AMBUSH
  int16_t slot[3];  // per skill group, -1 if it does not spawn
  int16_t subsector;
} loadthing_t;

typedef char assertLoadthingSize[sizeof(loadthing_t) == 14 && offsetof(loadthing_t, type) == 4 && offsetof(loadthing_t, subsector) == 12 ? 1 : -1];

typedef struct
{
  uint16_t numthings, numsectors, numblocks, unused;
  uint16_t numstatics[3], numthinking[3];
  uint32_t things, sectorfirst, blockfirst, list;
  uint32_t slotthing[3];
} loadheader_t;

typedef char assertLoadheaderSize[sizeof(loadheader_t) == 48 ? 1 : -1];

#define STATICZCHUNK 4

typedef struct
{
  zref_t next;
  int16_t slot[STATICZCHUNK];
  fixed_t z[STATICZCHUNK], floorz[STATICZCHUNK], ceilingz[STATICZCHUNK];
} staticz_t;

static const byte* tl;
static const loadthing_t* tlthings;
const int16_t* tlsectorfirst;
const int16_t* tlblockfirst;
static const int16_t* tllist;
const int16_t* tlslotthing;

static boolean loadingthings;
static int16_t loadingthing;
int16_t skillgroup;
int16_t thingradii[NUMMOBJTYPES]; // in whole units
int16_t thingheights[NUMMOBJTYPES];
int16_t numloadthings;
static int16_t numloadstatics;
static uint16_t numloadsectors, numloadblocks;
zref_t* loadrefs;
int16_t numthinking;
uint8_t* sleeprec; // for each that thinks, 0 while it is awake
uint8_t* statictics;
uint8_t* staticmoved;
static zref_t staticz;
static int16_t numstaticz;
uint32_t staticclock;
static int16_t changesector = -1;
static fixed_t changefloor, changeceiling;
static uint8_t* inplace;
#define NOTINPLACE 20480 // its left side: beyond every box
const uint8_t* sa1_cellsat; // walk.S: where the level's quarter blocks are in the nodes for R_PointInSubsector
uint16_t sa1_cellsw, sa1_cellsh; // P_LoadBlockMap
uint16_t sa1_sightat; // walk.S: where the level's subsectors are in the lists for sa1_sight
zref_t sa1_boxes;  // for walk.S, 4 words for each map thing: left, right, bottom and top
uint8_t* changed;
const uint8_t* touched; // tools/mkrom.py, touching: the sectors that map things touch besides their own
uint8_t* settled; // the last moving sector left it as P_CheckPosition has it, with room and nothing in its way
int16_t sa1_changebox[4];
boolean sa1_fits;
extern int16_t sa1_cp[];
boolean P_CheckPosition(mobj_t* thing, fixed_t x, fixed_t y);

#define BIT(bits, i)    (AT(bits, (uint16_t)(i) >> 3) & sa1_bits[(i) & 7])
#define SETBIT(bits, i) (AT(bits, (uint16_t)(i) >> 3) |= sa1_bits[(i) & 7])
#define CLRBIT(bits, i) (AT(bits, (uint16_t)(i) >> 3) &= ~sa1_bits[(i) & 7])

// ANG45 times the angle, whose bit 7 is something else
#define ANGLE45(a) ((angle_t)(uint16_t)((uint16_t)((a) & 7) << 13) << 16)

// not const: monsters are in bank $40, see sa1/near-records.txt
static mobj_t staticproxy = { .flags = MF_STATIC };

// The level's pointers for walk.S, which stay in place. Each has 3 bytes: the 4th written goes to the next one, so in order
void P_WalkLevel(void)
{
  extern int16_t numnodes;
  extern const mapnode_t* nodes;
  WALKP(0xb0)  = nodes;
  WALKP(0xb3)  = _g_mapsubsectors;
  WALKP(0xb6)  = _g_segs;
  WALKP(0xb9)  = _g_maplines;
  WALKP(0xbc)  = _g_sectors;
  WALKP(0xbf)  = &_g_linebits[LB_CHECKED * _g_linebytes];
  WALKP(0xc2)  = tlthings;
  WALKP(0xc5)  = inplace;
  WALKP(0xc8)  = thingradii;
  WALKP(0xcb)  = tllist;
  const uint8_t* const sleepers = *(const uint8_t* const*)(0xfd9000 + 4 * _g_gamemap); // think.S
  WALKP(0xce)  = sleepers + ((const uint16_t*)sleepers)[skillgroup];
  WALK16(0xdc) = _g_bmaporgx >> FRACBITS;
  WALK16(0xde) = _g_bmaporgy >> FRACBITS;
}

void P_BeginLoadThings(int16_t map)
{
  char name[] = "E1M0TL";
  name[3] = '0' + map;
  tl = W_GetLumpByNum(W_GetNumForName(name));

  loadheader_t h;
  W_Fetch(tl, &h, sizeof(h));

  tlthings       = (const loadthing_t*)(tl + h.things);
  for (int16_t i = 0; i < NUMMOBJTYPES; i++)
    thingradii[i] = mobjinfo[i].radius >> FRACBITS, thingheights[i] = mobjinfo[i].height >> FRACBITS;
  tlsectorfirst  = (const int16_t*)(tl + h.sectorfirst);
  tlblockfirst   = (const int16_t*)(tl + h.blockfirst);
  tllist         = (const int16_t*)(tl + h.list);

  if (_g_gameskill == sk_baby || _g_gameskill == sk_easy)
    skillgroup = 0;
  else if (_g_gameskill == sk_hard || _g_gameskill == sk_nightmare)
    skillgroup = 2;
  else
    skillgroup = 1;

  numloadthings  = h.numthings;
  numloadsectors = h.numsectors;
  numloadblocks  = h.numblocks;
  numloadstatics = h.numstatics[skillgroup];
  numthinking = h.numthinking[skillgroup];
  tlslotthing = (const int16_t*)(tl + h.slotthing[skillgroup]);
  loadrefs    = Z_CallocLevel(numthinking * sizeof(*loadrefs));
  sleeprec    = Z_CallocLevel(numthinking);
  statictics  = Z_CallocLevel((numloadstatics + 1) / 2);
  staticmoved = Z_CallocLevel((numloadstatics + 7) / 8);
  staticz     = 0;
  numstaticz  = 0;
  staticclock = 0;
  inplace     = Z_CallocLevel((numloadthings + 7) / 8);
  sa1_sightat = W_FetchUInt16((const uint16_t*)0xfe1000 + map);
  sa1_rowof  = -1; // think.S has no row of sa1_apart yet
  sa1_groups = *(const uint8_t* const*)(0xfdff00 + 16 * map);
  sa1_apart  = *(const uint8_t* const*)(0xfdff04 + 16 * map);
  sa1_clearat    = *(const uint8_t* const*)(0xfdffa0 + 4 * map);
  sa1_clearw     = ((const uint16_t*)sa1_clearat)[0];
  sa1_clearh     = ((const uint16_t*)sa1_clearat)[1];
  touched    = *(const uint8_t* const*)(0xfdff0c + 16 * map);
  sa1_odd    = *(const uint8_t* const*)(0xfdff08 + 16 * map);
  sa1_cellsat = *(const uint8_t* const*)(0xfdffc4 + 4 * map);
  changed     = Z_CallocLevel((numloadthings + 7) / 8);
  int16_t* boxes = Z_CallocLevel(numloadthings * 8);
  sa1_boxes   = Z_Ref(boxes);
  for (int16_t i = 0; i < numloadthings; i++)
    boxes[4 * i] = NOTINPLACE;
  settled     = Z_CallocLevel((numloadthings + 7) / 8);
  loadingthings = true;
  P_WalkLevel();
}

void P_SetLoadingThing(int16_t thing)
{
  loadingthing = thing;
}

void P_EndLoadThings(void)
{
  if (numloadsectors != _g_numsectors || numloadblocks != _g_bmapwidth * _g_bmapheight)
    I_Error("P_EndLoadThings: E1MxTL built for another map");
  loadingthings = false;
}

static int16_t P_LoadSlot(int16_t thing)
{
  int16_t slot = W_FetchInt16(&tlthings[thing].slot[skillgroup]);
  if (slot < 0)
    I_Error("P_LoadSlot: map thing %i does not spawn", thing);
  return slot;
}

// The part of P_SetThingPosition loading does.
static void P_PlaceLoadThing(mobj_t* thing)
{
  const int16_t t = loadingthing;
  thing->flags |= MF_INPLACE;
  thing->sprev = t;
  SETBIT(inplace, t);
  int16_t* b = (int16_t*)Z_Ptr(sa1_boxes) + 4 * t;
  const int16_t r = thingradii[tlthings[t].type];
  b[0] = tlthings[t].x - r;
  b[1] = tlthings[t].x + r;
  b[2] = tlthings[t].y - r;
  b[3] = tlthings[t].y + r;
  if (!(thing->flags & MF_STATIC))
  {
    const int16_t slot = P_LoadSlot(t);
    P_Ext(thing)->loadthing = t + 1;
    P_Ext(thing)->slot = slot;
    loadrefs[slot] = Z_Ref(thing);
  }
}

boolean P_SpawnLoadStatic(fixed_t x, fixed_t y, mobjtype_t type)
{
  if (!loadingthings)
    return false;

  // what P_SpawnMobj and P_SpawnMapThing do for it
  const mobjinfo_t* info = &mobjinfo[type];
  mobj_t mobj;
  sa1_zero(&mobj, sizeof(mobj));
  mobj.type   = type;
  mobj.x      = x;
  mobj.y      = y;
  mobj.flags  = info->flags | MF_STATIC;
  if (mobj.flags & (MF_SHOOTABLE | MF_MISSILE | MF_COUNTKILL))
    I_Error("P_SpawnLoadStatic: static thing %i acts", type);

  P_Random();

  mobj.state = info->spawnstate;
  mobj.tics  = states[info->spawnstate].tics;

  P_SetThingPosition(&mobj);
  if (mobj.subsector != W_FetchInt16(&tlthings[loadingthing].subsector))
    I_Error("P_SpawnLoadStatic: map thing %i in another subsector", loadingthing);

  if (mobj.tics > 0)
  {
    const int16_t slot = P_LoadSlot(loadingthing);
    const int16_t tics = 1 + (P_Random() % mobj.tics);
    if (tics > 15)
      I_Error("P_SpawnLoadStatic: static thing %i lasts %i tics", type, tics);
    statictics[slot >> 1] |= tics << ((slot & 1) * 4);
  }

  if (mobj.flags & MF_COUNTITEM)
    _g_totalitems++;
  return true;
}

static int16_t P_NextStaticState(int16_t state)
{
  do
    state = states[state].nextstate;
  while (!states[state].tics);
  return state;
}

// Where P_CycleState, once per P_RunLoadStatics, has taken a map static by now; none of their
// states has an action or ends them.
typedef struct { int16_t state, period, at; } cycle_t; // from which state on, and its tics; -1: it ends in one that stays
cycle_t cycles[NUMMOBJTYPES];
#define PHASES 384
int16_t phases[PHASES], phasesused; // the state for each tic of the cycles, from their at - 1 on

static __attribute__((noinline)) void P_FindCycle(cycle_t* c, int16_t state)
{
  c->state = state;
  int16_t period = 0, s = state;
  for (int16_t k = 0; ; k++)
  {
    if (k == 16)
      I_Error("P_StaticPhase: state %i does not cycle", state);
    if (states[s].tics < 0)
    {
      period = -1;
      break;
    }
    period += states[s].tics;
    s = P_NextStaticState(s);
    if (s == state)
      break;
  }
  c->period = period;
  if (period > 0 && phasesused + period <= PHASES)
  {
    c->at = phasesused + 1;
    do
      for (int16_t k = states[s].tics; k; k--)
        phases[phasesused++] = s;
    while ((s = P_NextStaticState(s)) != state);
  }
}

static void P_StaticPhase(int16_t slot, mobj_t* mobj);

// Only its picture
static void P_StaticPicture(int16_t slot, mobj_t* mobj)
{
  const state_t* st = &states[mobj->state];
  if (st->tics > 0)
  {
    const uint16_t tics = (statictics[slot >> 1] >> ((slot & 1) * 4)) & 15;
    if (staticclock >= tics)
    {
      const cycle_t* c = &cycles[mobj->type];
      if (!c->at || staticclock >> 16)
      {
        P_StaticPhase(slot, mobj);
        return;
      }
      st = &states[phases[c->at - 1 + (uint16_t)((uint16_t)staticclock - tics) % (uint16_t)c->period]];
    }
  }
  mobj->sprite = st->sprite;
  mobj->frame  = st->frame;
}

static void P_StaticPhase(int16_t slot, mobj_t* mobj)
{
  int16_t state = mobj->state;
  int16_t tics  = states[state].tics;
  uint32_t n = 0;
  if (tics > 0)
    tics = (statictics[slot >> 1] >> ((slot & 1) * 4)) & 15, n = staticclock;
  if (tics >= 0 && n >= (uint32_t)tics)
  {
    n -= tics;
    cycle_t* c = &cycles[mobj->type];
    if (!c->period)
      P_FindCycle(c, P_NextStaticState(state));
    state = c->state;
    if (c->period > 0)
      n = n >> 16 ? n % (uint16_t)c->period : (uint16_t)n % (uint16_t)c->period;

    while ((tics = states[state].tics) >= 0 && n >= (uint32_t)tics)
    {
      n -= tics;
      state = P_NextStaticState(state);
    }
  }
  mobj->state  = state;
  mobj->tics   = tics < 0 ? -1 : (int16_t)(tics - n);
  mobj->frame  = states[state].frame;
  mobj->sprite = states[state].sprite;
}

// The heights of a map thing that no moving sector changed yet. A sector that moves has already
// taken its new heights when P_CheckSector adjusts the things near it, so until then its map
// things stand at the old ones.
static void P_LoadThingHeights(int16_t t, int16_t subsector, mobj_t* mobj)
{
  if (P_SubsectorSector(subsector) - _g_sectors == changesector && !BIT(changed, t))
  {
    mobj->z        = changefloor;
    mobj->floorz   = P_ToQuarters(changefloor);
    mobj->ceilingz = P_ToQuarters(changeceiling);
  }
  else
  {
    const sector_t* sector = P_SubsectorSector(subsector);
    mobj->z        = SEC_FLOORHEIGHT(sector);
    mobj->floorz   = sector->floorheight;
    mobj->ceilingz = sector->ceilingheight;
  }
}

static staticz_t* P_StaticZ(int16_t slot, int16_t* i)
{
  for (staticz_t* c = Z_Ptr(staticz); c; c = Z_Ptr(c->next))
    for (*i = 0; *i < STATICZCHUNK; (*i)++)
      if (c->slot[*i] == slot)
        return c;
  return NULL;
}

static void P_StaticMobj(int16_t t, int16_t slot, const loadthing_t* lt, mobj_t* mobj)
{
  const mobjinfo_t* info = &mobjinfo[lt->type];
  sa1_zero(mobj, sizeof(*mobj));
  mobj->x         = (fixed_t)((uint32_t)(uint16_t)lt->x << 16);
  mobj->y         = (fixed_t)((uint32_t)(uint16_t)lt->y << 16);
  mobj->angle     = ANGLE45(lt->angle);
  mobj->sprev     = t;
  mobj->subsector = lt->subsector;
  if (BIT(staticmoved, slot))
  {
    int16_t i;
    const staticz_t* c = P_StaticZ(slot, &i);
    mobj->z        = c->z[i];
    mobj->floorz   = P_ToQuarters(c->floorz[i]);
    mobj->ceilingz = P_ToQuarters(c->ceilingz[i]);
  }
  else
    P_LoadThingHeights(t, lt->subsector, mobj);
  mobj->flags     = info->flags | MF_STATIC | MF_INPLACE | (lt->angle & 0x80 ? MF_AMBUSH : 0);
  mobj->state     = info->spawnstate;
  mobj->type      = lt->type;
  P_StaticPhase(slot, mobj);
}

// Heights a visit changed to other than the sector's, which only a moving sector does, are kept.
static void P_KeepStaticZ(int16_t slot, const mobj_t* mobj, fixed_t oldz, int16_t oldfloorz, int16_t oldceilingz)
{
  int16_t i;
  staticz_t* c;
  if (BIT(staticmoved, slot))
    c = P_StaticZ(slot, &i);
  else
  {
    if (mobj->floorz == oldfloorz && mobj->ceilingz == oldceilingz && mobj->z == oldz)
      return;

    const sector_t* sector = P_SubsectorSector(mobj->subsector);
    if (mobj->floorz == sector->floorheight && mobj->ceilingz == sector->ceilingheight
        && mobj->z == SEC_FLOORHEIGHT(sector))
      return;

    i = numstaticz % STATICZCHUNK;
    if (!i)
    {
      c = Z_CallocLevel(sizeof(*c));
      c->next = staticz;
      staticz = Z_Ref(c);
      for (int16_t k = 0; k < STATICZCHUNK; k++)
        c->slot[k] = -1;
    }
    else
      c = Z_Ptr(staticz);
    numstaticz++;
    c->slot[i] = slot;
    SETBIT(staticmoved, slot);
  }
  c->z[i]        = mobj->z;
  c->floorz[i]   = P_FromQuarters(mobj->floorz);
  c->ceilingz[i] = P_FromQuarters(mobj->ceilingz);
}

//
// A map monster or barrel that has not changed since it spawned sleeps: it has no mobj, only
// the state it reached and its tics in sleeprec, and P_RunThinkers counts its tics down among
// the map things in load order. On the tic its state changes, and whenever something visits
// it, it gets a mobj again, and keeps it if that no longer equals its sleeping form.
//

// The map thing in a thinking slot.
static int16_t P_SlotThing(int16_t slot)
{
  return W_FetchInt16(&tlslotthing[slot]);
}

static boolean P_Asleep(int16_t slot, int16_t t)
{
  return sleeprec[slot] != 0;
}

// What P_SpawnMobj, P_SpawnMapThing and the time since have made of a sleeping map thing.
static void P_SleeperMobj(int16_t slot, uint8_t rec, mobjext_t* ext)
{
  const int16_t t = P_SlotThing(slot);
  const loadthing_t* const lt = &tlthings[t];
  const mobjinfo_t* info = &mobjinfo[lt->type];
  const uint32_t pooled = ext->mo.flags & MF_POOLED;
  sa1_zero(ext, sizeof(*ext));
  mobj_t* mobj = &ext->mo;
  mobj->x         = (fixed_t)((uint32_t)(uint16_t)lt->x << 16);
  mobj->y         = (fixed_t)((uint32_t)(uint16_t)lt->y << 16);
  mobj->angle     = ANGLE45(lt->angle);
  mobj->sprev     = t;
  mobj->subsector = lt->subsector;
  P_LoadThingHeights(t, lt->subsector, mobj);
  mobj->flags     = info->flags | pooled | MF_INPLACE | (lt->angle & 0x80 ? MF_AMBUSH : 0) | (rec & 0x80 ? MF_LOOKLATE : 0);
  mobj->state     = info->spawnstate + ((rec >> 4) & 7);
  mobj->tics      = rec & 15;
  mobj->sprite    = states[mobj->state].sprite;
  mobj->frame     = states[mobj->state].frame;
  mobj->type      = lt->type;
  ext->health       = info->spawnhealth;
  ext->reactiontime = _g_gameskill != sk_nightmare ? info->reactiontime : 0;
  ext->loadthing    = t + 1;
  ext->slot         = slot;
}

// Whether a map thing's mobj equals its sleeping form, which rec then holds.
static boolean P_SleepForm(int16_t slot, const mobjext_t* ext, uint8_t* rec)
{
  const mobj_t* mobj = &ext->mo;
  if (mobj->type == MT_PLAYER || mobj->type == MT_TELEPORTMAN || ext->thinker.function != TH_MOBJ
      || _g_linetarget == mobj)
    return false;
  const int16_t offset = mobj->state - mobjinfo[mobj->type].spawnstate;
  if (offset < 0 || offset > 7 || mobj->tics < 1 || mobj->tics > 15)
    return false;
  *rec = (mobj->flags & MF_LOOKLATE ? 0x80 : 0) | offset << 4 | mobj->tics;
  // what P_SleeperMobj would make of it, field by field
  const int16_t t = P_SlotThing(slot);
  const loadthing_t* const lt = &tlthings[t];
  if (mobj->type != lt->type || mobj->sprev != t || ext->loadthing != t + 1)
    return false;
  const mobjinfo_t* const info = &mobjinfo[lt->type];
  if (ext->health != info->spawnhealth || (ext->target | ext->movecount | mobj->unused)
      || ext->reactiontime != (_g_gameskill != sk_nightmare ? info->reactiontime : 0)
      || ext->movedir || ext->threshold || ext->momx || ext->momy || ext->momz)
    return false;
  if ((uint16_t)mobj->x || (int16_t)(mobj->x >> FRACBITS) != lt->x || (uint16_t)mobj->y || (int16_t)(mobj->y >> FRACBITS) != lt->y
      || mobj->subsector != lt->subsector || (mobj->snext | mobj->bnext | mobj->bprev)
      || (uint16_t)mobj->angle || (uint16_t)(mobj->angle >> FRACBITS) != (uint16_t)((uint16_t)(lt->angle & 7) << 13))
    return false;
  if (mobj->sprite != states[mobj->state].sprite || mobj->frame != states[mobj->state].frame
      || mobj->flags != (info->flags | (mobj->flags & MF_POOLED) | MF_INPLACE | (lt->angle & 0x80 ? MF_AMBUSH : 0) | (*rec & 0x80 ? MF_LOOKLATE : 0)))
    return false;
  mobj_t form;
  P_LoadThingHeights(t, lt->subsector, &form);
  return mobj->z == form.z && mobj->floorz == form.floorz && mobj->ceilingz == form.ceilingz;
}

static void P_Sleep(int16_t slot, mobjext_t* ext, uint8_t rec)
{
  sleeprec[slot] = rec;
  loadrefs[slot] = 0;
  if (ext->mo.flags & MF_POOLED)
    ext->mo.type = MT_NOTHING;
  else if (!sparemobj)
    sparemobj = ext;
  else
    Z_Free(ext);
}

static mobjext_t* P_WakeMobj(int16_t slot)
{
  mobjext_t* ext = P_Ext(P_NewMobj());
  P_SleeperMobj(slot, sleeprec[slot], ext);
  ext->thinker.function = TH_MOBJ;
  sleeprec[slot] = 0;
  loadrefs[slot] = Z_Ref(&ext->mo);
  return ext;
}

static void P_SettleMobj(int16_t slot, mobjext_t* ext)
{
  uint8_t rec;
  const int16_t t = P_SlotThing(slot);
  if (BIT(inplace, t) && P_SleepForm(slot, ext, &rec))
    P_Sleep(slot, ext, rec);
  else
    P_AddLoadThinker(&ext->thinker, slot);
}

// Runs the sleeping map things before map thing t and skips t, or stops after one whose turn
// woke a later one before t.
void A_Look(mobj_t* actor);
boolean P_IsVisible(mobj_t* actor, mobj_t* mo, boolean allaround);

// For think.S: whether a sleeper sees the player, whom nothing hides by the REJECT, if the player is behind it. Otherwise
// think.S does this itself, with this mobj, in which only what P_CheckSight looks at is set.
mobj_t sa1_sleeper;
int16_t P_SleeperSees(int16_t t)
{
  const loadthing_t* const at = &tlthings[t];
  const mobjinfo_t* const info = &mobjinfo[at->type];
  const mobj_t* const mo = _g_player.mo;
  const fixed_t x = (fixed_t)at->x << FRACBITS, y = (fixed_t)at->y << FRACBITS;
  const angle_t an = R_PointToAngle2(x, y, mo->x, mo->y) - ANGLE45(at->angle);
  if (!(ANG90 < an && an < ANG270) || P_AproxDistance(mo->x - x, mo->y - y) <= MELEERANGE)
  {
#define mobj sa1_sleeper
    mobj.x         = x;
    mobj.y         = y;
    mobj.subsector = at->subsector;
    mobj.flags     = info->flags;
    mobj.type      = at->type;
    P_LoadThingHeights(t, at->subsector, &mobj);
    if (P_CheckSight(&mobj, (mobj_t*)mo))
      return 1;
#undef mobj
  }
  return 0;
}

// For think.S: the turn of one that wakes, if only for now
void P_SleeperTurn(int16_t slot)
{
  mobjext_t* ext = P_WakeMobj(slot);
  P_MobjThinker(&ext->thinker);
  P_SettleMobj(slot, ext);
}

void P_SleepIfUnchanged(mobjext_t* ext)
{
  const mobj_t* mobj = &ext->mo;
  if (!(mobj->flags & MF_INPLACE) || !ext->loadthing || mobj->type == MT_PLAYER || ext->target
      || ext->health != mobjinfo[mobj->type].spawnhealth)
    return;
  const int16_t slot = P_LoadSlot(ext->loadthing - 1);
  uint8_t rec;
  if (P_SleepForm(slot, ext, &rec))
  {
    P_UnlinkThinker(&ext->thinker);
    P_Sleep(slot, ext, rec);
  }
}

void P_SleepAtLoad(mobj_t* mobj)
{
  if (!loadingthings || (mobj->flags & MF_STATIC))
    return;
  mobjext_t* ext = P_Ext(mobj);
  const int16_t slot = P_LoadSlot(loadingthing);
  uint8_t rec;
  if (P_SleepForm(slot, ext, &rec))
  {
    P_UnlinkThinker(&ext->thinker);
    P_Sleep(slot, ext, rec);
  }
}

// A map thing's mobj now lives at mobj.
void P_MoveLoadRef(int16_t loadthing, mobj_t* mobj)
{
  if (loadthing)
    loadrefs[P_LoadSlot(loadthing - 1)] = Z_Ref(mobj);
}

boolean P_SleeperOfType(mobjtype_t type)
{
  for (int16_t slot = 0; slot < numthinking; slot++)
  {
    const int16_t t = P_SlotThing(slot);
    if (P_Asleep(slot, t) && (mobjtype_t)W_FetchUInt8(&tlthings[t].type) == type)
      return true;
  }
  return false;
}

static boolean P_VisitLoadThing(int16_t t, boolean func(mobj_t*))
{
  const loadthing_t* const lt = &tlthings[t];
  const int16_t slot = lt->slot[skillgroup];
  if (lt->type < MT_MISC0)
  {
    if (loadrefs[slot])
    {
      mobj_t* mobj = P_Mobj(loadrefs[slot]);
      return P_Form(mobj) ? P_VisitRest(mobj, func) : func(mobj);
    }
    mobjext_t* ext = P_WakeMobj(slot);
    const boolean r = func(&ext->mo);
    P_SettleMobj(slot, ext);
    return r;
  }

  mobj_t mobj;
  P_StaticMobj(t, slot, lt, &mobj);
  const fixed_t oldz = mobj.z;
  const int16_t oldfloorz = mobj.floorz, oldceilingz = mobj.ceilingz;
  boolean r = func(&mobj);
  if (BIT(inplace, t))
    P_KeepStaticZ(slot, &mobj, oldz, oldfloorz, oldceilingz);
  return r;
}

void P_RunLoadStatics(void)
{
  staticclock++;
}

static void P_SetInterceptThing(intercept_t* in, mobj_t* thing)
{
  in->isaline = false;
  if ((thing->flags & (MF_STATIC | MF_INPLACE)) == (MF_STATIC | MF_INPLACE) || (thing->flags & MF_REST))
    in->d.thing = (mobj_t*)&staticproxy;
  else if ((thing->flags & MF_INPLACE) && !P_Ext(thing)->thinker.next)
  {
    in->isaline     = INTERCEPT_SLEEPER;
    in->d.loadthing = P_Ext(thing)->loadthing - 1;
  }
  else
    in->d.thing = thing;
}

static boolean P_TraverseSleeper(intercept_t* in, traverser_t func)
{
  const int16_t slot = P_LoadSlot(in->d.loadthing);
  in->isaline = false;
  if (loadrefs[slot])
  {
    in->d.thing = P_Mobj(loadrefs[slot]);
    return func(in);
  }
  mobjext_t* ext = P_WakeMobj(slot);
  in->d.thing = &ext->mo;
  const boolean r = func(in);
  P_SettleMobj(slot, ext);
  return r;
}

// Where map thing t spawns, which P_NightmareRespawn returns its monster to.
void P_LoadThingSpot(int16_t t, fixed_t* x, fixed_t* y, angle_t* angle, boolean* ambush)
{
  loadthing_t lt;
  W_Fetch(&tlthings[t], &lt, sizeof(lt));
  *x      = (fixed_t)lt.x << FRACBITS;
  *y      = (fixed_t)lt.y << FRACBITS;
  *angle  = ANGLE45(lt.angle);
  *ambush = (lt.angle & 0x80) != 0;
}

void P_BeginLoadChange(int16_t sector, fixed_t oldfloor, fixed_t oldceiling)
{
  int16_t range[2];
  W_Fetch(&tlsectorfirst[sector], range, sizeof(range));
  for (int16_t k = range[0]; k < range[1]; k++)
    CLRBIT(changed, W_FetchInt16(&tllist[k]));
  changesector  = sector;
  changefloor   = oldfloor;
  changeceiling = oldceiling;
}

void P_EndLoadChange(void)
{
  changesector = -1;
}

boolean P_SectorLoadThings(int16_t sector, boolean func(mobj_t*))
{
  int16_t range[2];
  W_Fetch(&tlsectorfirst[sector], range, sizeof(range));
  for (int16_t k = range[0]; k < range[1]; k++)
  {
    int16_t t = W_FetchInt16(&tllist[k]);
    if (BIT(inplace, t) && !P_VisitLoadThing(t, func))
      return false;
  }
  return true;
}


// P_VisitLoadThing for the view, which changes nothing and looks only at what is set here
boolean P_ShowLoadThing(int16_t t, boolean func(mobj_t*))
{
  static mobj_t mo;
  const loadthing_t* const lt = &tlthings[t];
  const int16_t slot = lt->slot[skillgroup];
  const mobjtype_t type = lt->type;
  const mobjinfo_t* const info = &mobjinfo[type];
  if (type < MT_MISC0)
  {
    if (loadrefs[slot])
      return P_VisitLoadThing(t, func);
    const state_t* const st = &states[info->spawnstate + ((sleeprec[slot] >> 4) & 7)];
    mo.sprite = st->sprite;
    mo.frame  = st->frame;
    mo.flags  = info->flags;
    mo.angle  = ANGLE45(lt->angle);
    mo.z      = SEC_FLOORHEIGHT(P_SubsectorSector(lt->subsector));
  }
  else
  {
    mo.type  = type;
    mo.state = info->spawnstate;
    P_StaticPicture(slot, &mo);
    mo.flags = info->flags | MF_STATIC;
    mo.angle = ANGLE45(lt->angle);
    int16_t i;
    if (BIT(staticmoved, slot))
    {
      const staticz_t* c = P_StaticZ(slot, &i);
      mo.z = c->z[i];
    }
    else
      mo.z = SEC_FLOORHEIGHT(P_SubsectorSector(lt->subsector));
  }
  mo.type = type;
  mo.x    = (fixed_t)lt->x << FRACBITS;
  mo.y    = (fixed_t)lt->y << FRACBITS;
  return func(&mo);
}

typedef char assertLoadthing[sizeof(loadthing_t) == 14 ? 1 : -1];

// The mobj of map thing t, which thinks, if a visit linked it into the blocks; else NULL.
static mobj_t* P_LinkedLoadThing(int16_t t)
{
  const loadthing_t* const lt = &tlthings[t];
  const int16_t slot = lt->slot[skillgroup];
  if (lt->type >= MT_MISC0 || !loadrefs[slot])
    return NULL;
  mobj_t* mobj = P_Mobj(loadrefs[slot]);
  if (P_Form(mobj) || (mobj->flags & (MF_INPLACE | MF_NOBLOCKMAP)) || P_Ext(mobj)->thinker.function == TH_REMOVETHING)
    return NULL;
  return mobj;
}

//
// P_UnsetThingPosition
// Unlinks a thing from block map and sectors.
// On each position change, BLOCKMAP and other
// lookups maintaining lists ot things inside
// these structures need to be updated.
//

void P_UnsetThingPosition(mobj_t* thing)
{
  if (thing->flags & MF_INPLACE)
    {
      CLRBIT(inplace, thing->sprev);
      ((int16_t*)Z_Ptr(sa1_boxes))[4 * thing->sprev] = NOTINPLACE;
      thing->flags &= ~MF_INPLACE;
      return;
    }

  if (!(thing->flags & MF_NOSECTOR))
    {
      /* invisible things don't need to be in sector list
       * unlink from subsector
       *
       * killough 8/11/98: simpler scheme using pointers-to-pointers for prev
       * pointers, allows head node pointers to be treated like everything else
       */

      zref_t* sprev = Z_Ptr(thing->sprev);
      zref_t snext = thing->snext;
      if ((*sprev = snext))  // unlink from sector list
        P_Mobj(snext)->sprev = thing->sprev;
    }

  if (!(thing->flags & MF_NOBLOCKMAP))
    {
      /* inert things don't need to be in blockmap
       *
       * killough 8/11/98: simpler scheme using pointers-to-pointers for prev
       * pointers, allows head node pointers to be treated like everything else
       *
       * Also more robust, since it doesn't depend on current position for
       * unlinking. Old method required computing head node based on position
       * at time of unlinking, assuming it was the same position as during
       * linking.
       */

      zref_t bnext;
      zref_t* bprev = Z_Ptr(thing->bprev);
      if (thing->bprev && (*bprev = bnext = thing->bnext))  // unlink from block map
        P_Mobj(bnext)->bprev = thing->bprev;
    }
}

//
// P_SetThingPosition
// Links a thing into both a block and a subsector
// based on it's x y.
// Sets thing->subsector properly
//

void P_SetThingPosition(mobj_t* thing)
{
  P_SetThingPositionAs(thing, thing);
}

// Links thing so that the lists lead to at, which starts like a mobj_t up to the links it gets.
void P_SetThingPositionAs(mobj_t* thing, void* at)
{                                                      // link into subsector
  int16_t ss = R_PointInSubsector(thing->x, thing->y);
  thing->subsector = ss;
  if (loadingthings)
    {
      P_PlaceLoadThing(thing);
      return;
    }
  if (!(thing->flags & MF_NOSECTOR))
    {
      // invisible things don't go into the sector links

      // killough 8/11/98: simpler scheme using pointer-to-pointer prev
      // pointers, allows head nodes to be treated like everything else

      zref_t* link = &SEC_THINGS(P_SubsectorSector(ss));
      zref_t snext = *link;
      if ((thing->snext = snext))
        P_Mobj(snext)->sprev = Z_Ref(&((mobj_t*)at)->snext);
      thing->sprev = Z_Ref(link);
      *link = Z_Ref(at);
    }

  // link into blockmap
  if (!(thing->flags & MF_NOBLOCKMAP))
    {
      // inert things don't need to be in blockmap
      int16_t blockx = (thing->x - _g_bmaporgx)>>MAPBLOCKSHIFT;
      int16_t blocky = (thing->y - _g_bmaporgy)>>MAPBLOCKSHIFT;
      if (0 <= blockx && blockx < _g_bmapwidth && 0 <= blocky && blocky < _g_bmapheight)
        {
        // killough 8/11/98: simpler scheme using pointer-to-pointer prev
        // pointers, allows head nodes to be treated like everything else

        zref_t* link = &_g_blocklinks[(blocky*_g_bmapwidth+blockx) & (SA1_BUCKETS - 1)];
        zref_t bnext = *link;
        if ((thing->bnext = bnext))
          P_Mobj(bnext)->bprev = Z_Ref(&((mobj_t*)at)->bnext);
        thing->bprev = Z_Ref(link);
        *link = Z_Ref(at);
      }
      else        // thing is off the map
        thing->bnext = 0, thing->bprev = 0;
    }
}

// P_UnsetThingPosition, the new place and P_SetThingPosition, for a place in the subsector ss
static int16_t P_ThingBlock(const mobj_t* thing);
int16_t sa1_tmss; // where P_CheckPosition has just been: move.S
void P_MoveThing(mobj_t* thing, fixed_t x, fixed_t y, int16_t ss)
{
  const boolean linked = !(thing->flags & MF_INPLACE);
  if (!linked)
    P_UnsetThingPosition(thing);
  thing->x = x;
  thing->y = y;
  thing->subsector = ss;
  if (!(thing->flags & MF_NOSECTOR))
    {
      zref_t* link = &SEC_THINGS(P_SubsectorSector(ss));
      if (!linked || thing->sprev != Z_Ref(link))      // first in its list it would be so again
        {
        zref_t snext;
        if (linked)
          {
          snext = thing->snext;
          if ((*(zref_t*)Z_Ptr(thing->sprev) = snext))
            P_Mobj(snext)->sprev = thing->sprev;
          }
        snext = *link;
        if ((thing->snext = snext))
          P_Mobj(snext)->sprev = Z_Ref(&thing->snext);
        thing->sprev = Z_Ref(link);
        *link = Z_Ref(thing);
        }
    }

  if (!(thing->flags & MF_NOBLOCKMAP))
    {
      const int16_t b = P_ThingBlock(thing);
      zref_t* link = b < 0 ? NULL : &_g_blocklinks[b & (SA1_BUCKETS - 1)];
      if (!linked || !link || thing->bprev != Z_Ref(link))
        {
        zref_t bnext;
        if (linked && thing->bprev)
          {
          bnext = thing->bnext;
          if ((*(zref_t*)Z_Ptr(thing->bprev) = bnext))
            P_Mobj(bnext)->bprev = thing->bprev;
          }
        if (link)
          {
          bnext = *link;
          if ((thing->bnext = bnext))
            P_Mobj(bnext)->bprev = Z_Ref(&thing->bnext);
          thing->bprev = Z_Ref(link);
          *link = Z_Ref(thing);
          }
        else        // thing is off the map
          thing->bnext = 0, thing->bprev = 0;
        }
    }
}

//
// BLOCK MAP ITERATORS
// For each line/thing in the given mapblock,
// call the passed PIT_* function.
// If the function returns false,
// exit with false without checking anything else.
//

//
// P_BlockLinesIterator
// The validcount flags are used to avoid checking lines
// that are marked in multiple mapblocks,
// so increment validcount before the first call
// to P_BlockLinesIterator, then make one or more calls
// to it.
//
// killough 5/3/98: reformatted, cleaned up

boolean P_BlockLinesIterator(int16_t x, int16_t y, boolean func(const line_t*))
{

    if (!(0 <= x && x < _g_bmapwidth && 0 <= y && y <_g_bmapheight))
        return true;

    const int16_t offset = W_FetchInt16(&_g_blockmap[y*_g_bmapwidth+x]);
    const int16_t* list = _g_blockmaplump+offset+1;

    // Doom's lists start with linedef 0, so every block checks it first.
    for (int16_t lineno = 0; lineno != -1; lineno = W_FetchInt16(list++))
    {
        const line_t *mld = &_g_maplines[lineno];

        if (LN_BIT(LB_CHECKED, lineno))
            continue;       // line has already been checked

        checkedn = CHECKED_ALL, LN_SETBIT(LB_CHECKED, lineno);

        if (!func(mld))
            return false;
    }

    return true;  // everything was checked
}

//
// P_BlockThingsIterator
// Blocks share chains, each still in the order of its block's links. A linked thing only
// moves between unlinking and linking again, so its position tells its block.
//

// -1 outside the blockmap, where nothing is linked.
static int16_t P_ThingBlock(const mobj_t* thing)
{
  const int16_t x = (int16_t)(thing->x >> FRACBITS) - (int16_t)(_g_bmaporgx >> FRACBITS);
  const int16_t y = (int16_t)(thing->y >> FRACBITS) - (int16_t)(_g_bmaporgy >> FRACBITS);
  if (x < 0 || y < 0)
    return -1;
  const int16_t blockx = (uint16_t)x >> 7, blocky = (uint16_t)y >> 7;
  if (blockx >= _g_bmapwidth || blocky >= _g_bmapheight)
    return -1;
  return blocky*_g_bmapwidth+blockx;
}

// As Doom's, the walk goes on from a thing's link after its visit: a thing the visit moved
// leads it to the head of its new block and through that, a removed thing to where it was.
// _g_tmbbox in whole units, what it touches being strictly inside, for walk.S
static void P_NearBox(void)
{
  WALK16(0x04) = _g_tmbbox[BOXLEFT] >> FRACBITS;
  WALK16(0x06) = (_g_tmbbox[BOXRIGHT] + FRACUNIT - 1) >> FRACBITS;
  WALK16(0x08) = (_g_tmbbox[BOXTOP] + FRACUNIT - 1) >> FRACBITS;
  WALK16(0x0a) = _g_tmbbox[BOXBOTTOM] >> FRACBITS;
}

// The first thing in the block b from ref on
static mobj_t* P_InBlock(zref_t ref, int16_t bx, int16_t by)
{
  if (!ref)
    return NULL;
  WALK16(0x00) = bx;
  WALK16(0x02) = by;
  return P_Mobj(sa1_inblock(ref));
}

// From ref on in block b, at bx, by; without one, from the map's thing from in tllist
// Whether the sector that moves changes nothing about a map thing: it is asleep or at rest, all the
// sectors it touches are as they were at the last visit, and nothing is in its way, as then.
// Whether all that a map thing touches where it is leaves it on its sector's floor and below its ceiling
static __attribute__((always_inline)) inline boolean P_OnlyItsSector(int16_t t, int16_t s)
{
  const sector_t* const own = &_g_sectors[s];
  const int16_t low = own->floorheight, high = own->ceilingheight;
  if (SEC_CEILINGHEIGHT(own) - SEC_FLOORHEIGHT(own) < mobjinfo[tlthings[t].type].height)
    return false;
  const uint8_t k = touched[t];
  if (!k)
    return true;
  const uint8_t* list = touched + *(const uint16_t*)(touched + numloadthings + 2 * k - 2);
  for (uint8_t i; (i = *list) != 255; list++)
    if (_g_sectors[i].floorheight > low || _g_sectors[i].ceilingheight < high)
      return false;
  return true;
}

typedef char assertMisc0[MT_MISC0 == 15 ? 1 : -1]; // think.S

static __attribute__((noinline)) boolean P_StaysSettled(int16_t t)
{
  static mobj_t probe;
  const boolean was = BIT(settled, t) != 0;
  CLRBIT(settled, t);
  const loadthing_t* const lt = &tlthings[t];
  const mobjtype_t type = lt->type;
  const int16_t slot = lt->slot[skillgroup];
  if (type < MT_MISC0 ? loadrefs[slot] : BIT(staticmoved, slot))
    return false;
  const uint32_t flags = mobjinfo[type].flags;
  if (!BIT(inplace, t) || (flags & MF_CORPSE))
    return false;
  const sector_t* const sector = P_SubsectorSector(lt->subsector);
  if (P_OnlyItsSector(t, sector - _g_sectors))
    return true;
  const int16_t r = thingradii[type], x = lt->x, y = lt->y;
  probe.type  = type;
  probe.sprev = t;
  probe.flags = flags | MF_INPLACE | (type < MT_MISC0 ? 0 : MF_STATIC);
  if (was && !((x + r >= sa1_changebox[BOXLEFT] && x - r <= sa1_changebox[BOXRIGHT]
                && y + r >= sa1_changebox[BOXBOTTOM] && y - r <= sa1_changebox[BOXTOP])
               || sector - _g_sectors == changesector))
  {
    sa1_cp[17] = 1;
    const boolean r2 = P_CheckPosition(&probe, (fixed_t)x << FRACBITS, (fixed_t)y << FRACBITS);
    sa1_cp[17] = 0;
    if (r2)
    {
      SETBIT(settled, t);
      return true;
    }
  }
  // What PIT_ChangeSector would leave of it: it stands on its sector's floor, and fits
  P_CheckPosition(&probe, (fixed_t)x << FRACBITS, (fixed_t)y << FRACBITS);
  if (_g_tmfloorz != SEC_FLOORHEIGHT(sector) || _g_tmceilingz != SEC_CEILINGHEIGHT(sector)
      || _g_tmceilingz - _g_tmfloorz < mobjinfo[type].height)
    return false;
  if (sa1_cp[18])
    SETBIT(settled, t);
  return true;
}

int16_t sa1_crossthing(int16_t k); // walk.S
int16_t sa1_crossline(int16_t first);
int16_t sa1_crossblock(int16_t x, int16_t y, int16_t flags);

static __attribute__((always_inline)) inline boolean P_BlockThingsFrom(int16_t b, int16_t bx, int16_t by, zref_t ref, int16_t from,
                                                                       boolean func(mobj_t*), boolean change, int16_t near, int16_t self)
{
  mobj_t* mobj;
  for (;;)
    {
    while ((mobj = P_InBlock(ref, bx, by)))
      {
      if (!(P_Form(mobj) ? P_VisitRest(mobj, func) : func(mobj)))
        return false;
      if ((b = P_ThingBlock(mobj)) < 0)
        return true;
      bx  = ((int16_t)(mobj->x >> FRACBITS) - (int16_t)(_g_bmaporgx >> FRACBITS)) & ~127;
      by  = ((int16_t)(mobj->y >> FRACBITS) - (int16_t)(_g_bmaporgy >> FRACBITS)) & ~127;
      ref = mobj->bnext;
      }

    const int16_t end = tlblockfirst[b + 1];
    int16_t k = from >= 0 ? from : tlblockfirst[b];
    from = -1;
    for (; k < end && !mobj; k++)
      {
      if (change)
        {
        WALK16(0x20) = end;
        k = sa1_change(k);    // think.S: those of which P_OnlyItsSector is true
        if (k < 0)
          break;
        }
      if (near)
        {
        if (near == 1)
          P_NearBox();
        WALK16(0x20) = end;
        k = near == 1 ? sa1_nearthing(k) : sa1_crossthing(k);
        if (k < 0)
          break;
        }
      const int16_t t = tllist[k];
      if (near ? t == self : !change && !BIT(inplace, t))
        continue;
      if (change)
        {
        if (P_StaysSettled(t))
          continue;
        sa1_fits = false;
        }
      if (!P_VisitLoadThing(t, func))
        return false;
      if (change && sa1_fits && sa1_cp[18] && BIT(inplace, t)
          && (tlthings[t].type >= MT_MISC0 || !loadrefs[tlthings[t].slot[skillgroup]]))
        SETBIT(settled, t);
      mobj = P_LinkedLoadThing(t);
      }
    if (!mobj)
      return true;
    if ((b = P_ThingBlock(mobj)) < 0)
      return true;
    bx  = ((int16_t)(mobj->x >> FRACBITS) - (int16_t)(_g_bmaporgx >> FRACBITS)) & ~127;
    by  = ((int16_t)(mobj->y >> FRACBITS) - (int16_t)(_g_bmaporgy >> FRACBITS)) & ~127;
    ref = mobj->bnext;
    }
}

static __attribute__((always_inline)) inline boolean P_BlockThings(int16_t x, int16_t y, boolean func(mobj_t*), boolean change, int16_t near)
{
  if (x < 0 || x >= _g_bmapwidth || y < 0 || y >= _g_bmapheight)
    return true;
  int16_t b = y*_g_bmapwidth+x;
  zref_t ref = _g_blocklinks[b & (SA1_BUCKETS - 1)];
  if (!ref && tlblockfirst[b] == tlblockfirst[b + 1])
    return true;                                    // nothing in it, as in most
  return P_BlockThingsFrom(b, x << 7, y << 7, ref, -1, func, change, near, -1);
}

// For move.S, which has found something to look at in a block: PIT_CheckThing from there on
int16_t sa1_cp[19];
boolean PIT_CheckThing(mobj_t* thing);

typedef char assertSelf[offsetof(mobj_t, sprev) == 10 && MF_INPLACE == 0x80000000u ? 1 : -1];
int16_t P_CheckThings(void)
{
  const zref_t ref = sa1_cp[12];
  return P_BlockThingsFrom(sa1_cp[6], sa1_cp[4] << 7, sa1_cp[5] << 7, ref, ref ? -1 : sa1_cp[13], PIT_CheckThing, false, true, sa1_cp[16]) != 0;
}

boolean P_BlockThingsIterator(int16_t x, int16_t y, boolean func(mobj_t*))
{
  return P_BlockThings(x, y, func, false, false);
}


// For a func that does nothing about things which _g_tmbbox does not touch.
boolean P_BlockNearThings(int16_t x, int16_t y, boolean func(mobj_t*))
{
  return P_BlockThings(x, y, func, false, true);
}

// P_BlockLinesIterator for a func that does nothing about lines whose boxes _g_tmbbox does not touch.
boolean P_BlockNearLines(int16_t x, int16_t y, boolean func(const line_t*))
{
  if (x < 0 || x >= _g_bmapwidth || y < 0 || y >= _g_bmapheight)
    return true;
  P_NearBox();
  WALKP(0x00) = _g_blockmaplump + _g_blockmap[y * _g_bmapwidth + x] + 1;
  // func leaves $0300 alone.
  for (int16_t lineno = sa1_nearline(1); lineno != -1; lineno = sa1_nearline(0))
    if (!func(&_g_maplines[lineno]))
      return false;
  return true;
}

// P_BlockThingsIterator for P_CheckSector, between P_BeginLoadChange and P_EndLoadChange: all blocks of a box that is
// within the map.
int16_t sa1_left;
void P_ChangeBlocks(const int16_t* box, boolean func(mobj_t*))
{
  const int16_t yh = box[BOXTOP] + 1, n = yh - box[BOXBOTTOM], xh = box[BOXRIGHT];
  int16_t column = box[BOXBOTTOM] * _g_bmapwidth + box[BOXLEFT];
  for (int16_t x = box[BOXLEFT]; x <= xh; x++, column++)
  {
    // think.S: the next block of the column with things, most have none; as many of the column are left
    int16_t b = column;
    sa1_left = n;
    while (sa1_left > 0 && (b = sa1_fullblock(b, sa1_left, tlblockfirst)) >= 0)
    {
      const int16_t left = sa1_left;
      P_BlockThingsFrom(b, x << 7, (yh - left) << 7, _g_blocklinks[b & (SA1_BUCKETS - 1)], -1, func, true, false, -1);
      sa1_left = left - 1;
      b += _g_bmapwidth;
    }
  }
}

//
// INTERCEPT ROUTINES
//

// Check for limit and double size if necessary -- killough
static boolean check_intercept(void)
{
    return sa1_interceptp < sa1_intercepts + MAX_INTERCEPTS;
}


// PIT_AddLineIntercepts.
// Looks for lines in the given block
// that intercept the given trace
// to add to the intercepts list.
//
// A line is crossed if its endpoints
// are on opposite sides of the trace.
//
// killough 5/3/98: reformatted, cleaned up

static boolean longtrace; // more than 16 units along an axis

static boolean PIT_AddLineIntercepts(const line_t* ld)
{
  int16_t       s1;
  int16_t       s2;
  fixed_t   frac;
  static divline_t dl;

  // avoid precision problems with two routines
  if (longtrace)
    {
      dl.x = (fixed_t)ld->v1.x<<FRACBITS;
      dl.y = (fixed_t)ld->v1.y<<FRACBITS;
      s1 = P_PointOnDivlineSide (dl.x, dl.y, &_g_trace);
      s2 = P_PointOnDivlineSide ((fixed_t)ld->v2.x<<FRACBITS, (fixed_t)ld->v2.y<<FRACBITS, &_g_trace);
      if (s1 == s2)
        return true;        // line isn't crossed
      dl.dx = (fixed_t)ld->dx<<FRACBITS;
      dl.dy = (fixed_t)ld->dy<<FRACBITS;
    }
  else
    {
      static line_t l;
      P_CopySide(ld, &l);
      s1 = P_PointOnLineCopySide (_g_trace.x, _g_trace.y, &l);
      s2 = P_PointOnLineCopySide (_g_trace.x+_g_trace.dx, _g_trace.y+_g_trace.dy, &l);
      if (s1 == s2)
        return true;        // line isn't crossed
      P_MakeDivline(&l, &dl);
    }

  // hit the line
  frac = P_InterceptVector3(&_g_trace, &dl);

  if (frac < 0)
    return true;        // behind source

  if(!check_intercept())
    return false;

  sa1_interceptp->frac = frac;
  sa1_interceptp->isaline = true;
  sa1_interceptp->d.line = ld;
  sa1_interceptp++;

  return true;  // continue
}

//
// PIT_AddThingIntercepts
//
// killough 5/3/98: reformatted, cleaned up

static boolean PIT_AddThingIntercepts(mobj_t* thing)
{
  fixed_t   x1, y1;
  fixed_t   x2, y2;
  int16_t       s1, s2;
  static divline_t dl;
  fixed_t   frac;

  // check a corner to corner crossection for hit
  if ((_g_trace.dx ^ _g_trace.dy) > 0)
    {
      x1 = thing->x - P_Radius(thing);
      y1 = thing->y + P_Radius(thing);
      x2 = thing->x + P_Radius(thing);
      y2 = thing->y - P_Radius(thing);
    }
  else
    {
      x1 = thing->x - P_Radius(thing);
      y1 = thing->y - P_Radius(thing);
      x2 = thing->x + P_Radius(thing);
      y2 = thing->y + P_Radius(thing);
    }

  s1 = P_PointOnDivlineSide (x1, y1, &_g_trace);
  s2 = P_PointOnDivlineSide (x2, y2, &_g_trace);

  if (s1 == s2)
    return true;                // line isn't crossed

  dl.x = x1;
  dl.y = y1;
  dl.dx = x2-x1;
  dl.dy = y2-y1;

  frac = P_InterceptVector3(&_g_trace, &dl);

  if (frac < 0)
    return true;                // behind source

  if(!check_intercept())
      return false;

  sa1_interceptp->frac = frac;
  P_SetInterceptThing(sa1_interceptp, thing);
  sa1_interceptp++;

  return true;          // keep going
}

//
// P_TraverseIntercepts
// Returns true if the traverser function returns true
// for all lines.
//

uint16_t sa1_nextintercept(uint16_t limit); // walk.S
_Static_assert(offsetof(intercept_t, frac) == 0 && sizeof(intercept_t) == 10, "walk.S: sa1_nextintercept");

// Those below limit, which nothing of the blocks to come can be; false if that ended the trace
static __attribute__((noinline)) boolean P_TraverseSoFar(traverser_t func, uint16_t limit)
{
  uint16_t next;
  while ((next = sa1_nextintercept(limit)) > 1)
    {
      intercept_t* const in = (intercept_t*)(((uint32_t)sa1_intercepts & 0xffff0000) | next);
      if (!(in->isaline == INTERCEPT_SLEEPER ? P_TraverseSleeper(in, func) : func(in)))
        return false;
      in->frac = INT32_MAX;
    }
  return true;
}

static __attribute__((noinline)) boolean P_TraverseIntercepts(traverser_t func)
{
  intercept_t *in = NULL;
  uint16_t next;
  while ((next = sa1_nextintercept(65535)) > 1)
    {
      in = (intercept_t*)(((uint32_t)sa1_intercepts & 0xffff0000) | next);
      if (!(in->isaline == INTERCEPT_SLEEPER ? P_TraverseSleeper(in, func) : func(in)))
        return false;           // don't bother going farther
      in->frac = INT32_MAX;
    }
  if (!next)
    return true;
  for (const intercept_t* k = sa1_intercepts, * const end = sa1_interceptp; k < end; k++)
    {
      fixed_t dist = INT32_MAX;
      intercept_t *scan;
      for (scan = sa1_intercepts; scan < sa1_interceptp; scan++)
        if (scan->frac < dist)
          dist = (in=scan)->frac;
      if (dist > FRACUNIT)
        return true;    // checked everything in range
      if (!(in->isaline == INTERCEPT_SLEEPER ? P_TraverseSleeper(in, func) : func(in)))
        return false;           // don't bother going farther
      in->frac = INT32_MAX;
    }
  return true;                  // everything was traversed
}

//
// P_PathTraverse
// Traces a line from x1,y1 to x2,y2,
// calling the traverser function for each.
// Returns true if the traverser function returns true
// for all lines.
//

// The block's lines and things that a trace of more than 16 units may cross
// A block a long trace goes through: its lines and its things
static __attribute__((noinline)) boolean P_CrossThings(int16_t x, int16_t y)
{
  const int16_t b = y * _g_bmapwidth + x;
  return P_BlockThingsFrom(b, x << 7, y << 7, _g_blocklinks[b & (SA1_BUCKETS - 1)], -1, PIT_AddThingIntercepts, false, 2, -1);
}

// As sa1_crossblock (walk.S), for a trace along an axis
static __attribute__((noinline)) int16_t P_CrossBlock(int16_t x, int16_t y, int16_t flags)
{
  if ((uint16_t)x >= (uint16_t)_g_bmapwidth || (uint16_t)y >= (uint16_t)_g_bmapheight)
    return true;
  const int16_t b = y * _g_bmapwidth + x;
  if (flags & PT_ADDLINES)
    {
    WALKP(0x00) = _g_blockmaplump + _g_blockmap[b] + 1;
    for (int16_t lineno = sa1_crossline(1); lineno != -1; lineno = sa1_crossline(0))
      if (!PIT_AddLineIntercepts(&_g_maplines[lineno])) // leaves the list's place alone
        return false;
    }
  if (flags & PT_ADDTHINGS)
    {
    if (_g_blocklinks[b & (SA1_BUCKETS - 1)] || tlblockfirst[b] != tlblockfirst[b + 1])
      return 2; // P_CrossThings
    }
  return true;
}

// For a short trace: all lines, as in a box around any map
static __attribute__((noinline)) boolean P_ShortBlockLines(int16_t x, int16_t y)
{
  if (x < 0 || x >= _g_bmapwidth || y < 0 || y >= _g_bmapheight)
    return true;
  WALK16(0x04) = WALK16(0x0a) = -16384; // left, bottom
  WALK16(0x06) = WALK16(0x08) = 16384;  // right, top
  WALKP(0x00) = _g_blockmaplump + _g_blockmap[y * _g_bmapwidth + x] + 1;
  for (int16_t lineno = sa1_nearline(1); lineno != -1; lineno = sa1_nearline(0))
    if (!PIT_AddLineIntercepts(&_g_maplines[lineno])) // leaves the list's place alone
      return false;
  return true;
}

_Static_assert(MAX_INTERCEPTS == 128 && sizeof(intercept_t) == 10 && offsetof(intercept_t, isaline) == 4
  && offsetof(intercept_t, d) == 6 && ML_TWOSIDED == 4
  && SA1_BUCKETS == 256 && PT_ADDLINES == 1 && PT_ADDTHINGS == 2, "walk.S: sa1_crosslines");

// Beyond the greatest radius, 30
#define TRACE_MARGIN (40 * FRACUNIT)

static boolean P_TraceForWalk(void)
{
  if (!longtrace)
    return false;
  const int16_t dx = _g_trace.dx >> FRACBITS, dy = _g_trace.dy >> FRACBITS;
  WALK16(0x10) = dx;
  WALK16(0x12) = dy;
  WALK16(0x14) = (_g_trace.x + FRACUNIT - 1) >> FRACBITS;
  WALK16(0x16) = (_g_trace.y + FRACUNIT - 1) >> FRACBITS;
  WALK16(0x18) = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) + 4;
  WALK16(0x1a) = (_g_trace.dx ^ _g_trace.dy) > 0;
  return true;
}

boolean P_PathTraverse(fixed_t x1, fixed_t y1, fixed_t x2, fixed_t y2,
                       int16_t flags, boolean trav(intercept_t *))
{
  // Static, as _g_trace is: one trace at a time, and there are too many for the direct page.
  static int16_t xt2, yt2;
  static fixed_t xstep, ystep;
  static fixed_t xintercept, yintercept;
  static int16_t mapxstep, mapystep, tflags;
  static int16_t lastmajor;
  static fixed_t bound, boundstep;
  static boolean far, stops, alongx, slanted;
  int16_t xt1, yt1;
  int16_t     mapx, mapy;
  int16_t     count;

  tflags = flags;

  P_NextValidCount();
  sa1_intercepts = R_Intercepts();
  sa1_interceptp = sa1_intercepts;

  if (!((x1-_g_bmaporgx)&(MAPBLOCKSIZE-1)))
    x1 += FRACUNIT;     // don't side exactly on a line

  if (!((y1-_g_bmaporgy)&(MAPBLOCKSIZE-1)))
    y1 += FRACUNIT;     // don't side exactly on a line

  _g_trace.x = x1;
  _g_trace.y = y1;
  _g_trace.dx = x2 - x1;
  _g_trace.dy = y2 - y1;
  longtrace = _g_trace.dx >  FRACUNIT*16 || _g_trace.dy >  FRACUNIT*16 ||
              _g_trace.dx < -FRACUNIT*16 || _g_trace.dy < -FRACUNIT*16;

  x1 -= _g_bmaporgx;
  y1 -= _g_bmaporgy;
  xt1 = x1>>MAPBLOCKSHIFT;
  yt1 = y1>>MAPBLOCKSHIFT;

  x2 -= _g_bmaporgx;
  y2 -= _g_bmaporgy;
  xt2 = x2>>MAPBLOCKSHIFT;
  yt2 = y2>>MAPBLOCKSHIFT;

  if (xt2 > xt1)
  {
    mapxstep = 1;
    fixed_t partial = FRACUNIT - ((x1>>MAPBTOFRAC)&(FRACUNIT-1));
    ystep = FixedDiv (y2-y1,x2-x1);
    yintercept = (y1>>MAPBTOFRAC) + FixedMul(partial, ystep);
  }
  else if (xt2 < xt1)
  {
    mapxstep = -1;
    fixed_t partial = (x1>>MAPBTOFRAC)&(FRACUNIT-1);
    ystep = FixedDiv (y2-y1,x1-x2);
    yintercept = (y1>>MAPBTOFRAC) + FixedMul(partial, ystep);
  }
  else // xt2 == xt1
  {
    mapxstep = 0;
    ystep = 256*FRACUNIT;
    yintercept = (y1>>MAPBTOFRAC) + ystep;
  }


  if (yt2 > yt1)
  {
    mapystep = 1;
    fixed_t partial = FRACUNIT - ((y1>>MAPBTOFRAC)&(FRACUNIT-1));
    xstep = FixedDiv (x2-x1,y2-y1);
    xintercept = (x1>>MAPBTOFRAC) + FixedMul(partial, xstep);
  }
  else if (yt2 < yt1)
  {
    mapystep = -1;
    fixed_t partial = (y1>>MAPBTOFRAC)&(FRACUNIT-1);
    xstep = FixedDiv (x2-x1,y1-y2);
    xintercept = (x1>>MAPBTOFRAC) + FixedMul(partial, xstep);
  }
  else // yt2 == yt1
  {
    mapystep = 0;
    xstep = 256*FRACUNIT;
    xintercept = (x1>>MAPBTOFRAC) + xstep;
  }


  // Step through map blocks.
  // Count is present to prevent a round off error
  // from skipping the break.

  mapx = xt1;
  mapy = yt1;
  far = P_TraceForWalk();
  slanted = _g_trace.dx && _g_trace.dy;

  // Who asks for things, too, aims or shoots (PTR_AimTraverse, PTR_ShootTraverse). Nothing in the blocks to come is nearer
  // than bound: where the trace gets to the next block along its longer axis, less what a thing may reach out of the block
  // of its middle, and some for roundings. What is nearer can be looked at at once, and most often ends the trace.
  stops = far && (tflags & PT_ADDTHINGS);
  alongx = D_abs(_g_trace.dx) >= D_abs(_g_trace.dy);
  if (stops)
    {
      const fixed_t delta = alongx ? _g_trace.dx : _g_trace.dy;
      const fixed_t at = (alongx ? x1 : y1) & (MAPBLOCKSIZE - 1);
      lastmajor = alongx ? mapx : mapy;
      boundstep = FixedDiv(MAPBLOCKSIZE, D_abs(delta));
      bound = FixedMul(((delta < 0 ? at : MAPBLOCKSIZE - at) - TRACE_MARGIN) >> MAPBTOFRAC, boundstep) - boundstep;
    }

  for (count = 0; count < 64; count++)
    {
      if (far)
        {
          const int16_t r = slanted ? sa1_crossblock(mapx, mapy, tflags) : P_CrossBlock(mapx, mapy, tflags);
          if (r == 2 ? !P_CrossThings(mapx, mapy) : !r)
            return false; // early out
        }
      else
        {
          if (tflags & PT_ADDLINES)
            if (!P_ShortBlockLines(mapx, mapy))
              return false; // early out

          if (tflags & PT_ADDTHINGS)
            if (!P_BlockThingsIterator(mapx, mapy,PIT_AddThingIntercepts))
              return false; // early out
        }

      if (mapx == xt2 && mapy == yt2)
        break;

      if ((int16_t)(yintercept >> FRACBITS) == mapy)
        {
          yintercept += ystep;
          mapx += mapxstep;
        }
      else
        if ((int16_t)(xintercept >> FRACBITS) == mapx)
          {
            xintercept += xstep;
            mapy += mapystep;
          }

      if (stops && (alongx ? mapx : mapy) != lastmajor)
        {
          lastmajor = alongx ? mapx : mapy;
          bound += boundstep;
          if (bound > 0 && bound < 65535 && sa1_interceptp != sa1_intercepts && !P_TraverseSoFar(trav, bound))
            return false;
        }
    }

  // go through the sorted list
  return P_TraverseIntercepts(trav);
}
