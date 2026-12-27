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
 *      LineOfSight/Visibility checks, uses REJECT Lookup Table.
 *
 *-----------------------------------------------------------------------------*/

#include <string.h>
#include "d_player.h"
#include "r_main.h"
#include "p_map.h"
#include "p_maputl.h"
#include "p_setup.h"
#include "w_wad.h"
#include "i_platform.h"

#include "globdata.h"


typedef struct {
  fixed_t sightzstart, t2x, t2y;   // eye z of looker
  divline_t strace;                // from t1 to t2
  fixed_t topslope, bottomslope;   // slopes to top and bottom of target
} los_t;


static los_t los;


//
// P_DivlineSide
// Returns side 0 (front), 1 (back), or 2 (on). As in Doom, a horizontal line compares x with its y.
//

static int8_t P_DivlineSide(fixed_t x, fixed_t y, const divline_t *node)
{
  fixed_t left, right;
  return
    !node->dx ? x == node->x ? 2 : x <= node->x ? node->dy > 0 : node->dy < 0 :
    !node->dy ? x == node->y ? 2 : y <= node->y ? node->dx < 0 : node->dx > 0 :
    (right = ((y - node->y) >> FRACBITS) * (node->dx >> FRACBITS)) <
    (left  = ((x - node->x) >> FRACBITS) * (node->dy >> FRACBITS)) ? 0 :
    right == left ? 2 : 1;
}


#define P_InterceptVector2(trace, line) sa1_crossing((uint16_t)(uint32_t)(trace), (uint16_t)(uint32_t)(line)) // math.S


// The one-sided lines that last blocked the view from around some places, + 1. Most views stay blocked
// by the same line, and testing that takes one fetch where the walk through the nodes takes dozens.
#define BLOCKERS 64
uint16_t blockers[BLOCKERS];
const uint8_t* blockersmap;
static uint16_t blocker;

// play.S: 0 if a * b < c * d, 2 if they are the same, otherwise 1
int16_t sa1_side(int16_t a, int16_t b, int16_t c, int16_t d);

static int16_t sx, sy, ex, ey; // the trace in whole units, rounded down
static int16_t cx, cy;         // its start, rounded up
static int16_t sdx, sdy;       // .strace.dx, .dy

// P_DivlineSide for a point of the trace and a line in whole units
static int8_t P_TraceSide(boolean end, int16_t nx, int16_t ny, int16_t dx, int16_t dy)
{
  const int16_t x = end ? ex : sx;
  if (!dx)
  {
    if (x == nx && !(uint16_t)(end ? los.t2x : los.strace.x))
      return 2;
    return x < nx ? dy > 0 : dy < 0;
  }
  const int16_t y = end ? ey : sy;
  if (!dy)
  {
    const boolean whole = !(uint16_t)(end ? los.t2y : los.strace.y);
    if (x == ny && !(uint16_t)(end ? los.t2x : los.strace.x))
      return 2;
    return y < ny || (y == ny && whole) ? dx < 0 : dx > 0;
  }
  return sa1_side(y - ny, dx, x - nx, dy);
}

// P_DivlineSide for a point in whole units and the trace
static int8_t P_PointSide(int16_t x, int16_t y)
{
  if (!los.strace.dx || !los.strace.dy)
    return P_DivlineSide((fixed_t)x << FRACBITS, (fixed_t)y << FRACBITS, &los.strace);
  return sa1_side(y - cy, sdx, x - cx, sdy);
}


//
// P_CrossSubsector
// Returns true
//  if strace crosses the given subsector successfully.
//

static boolean P_CrossSubsector(int16_t num)
{
    const mapsubsector_t* const mapsubp = &_g_mapsubsectors[num];
    const seg_t* segp = _g_segs + mapsubp->firstseg;
    int16_t count;
    fixed_t opentop = 0, openbottom = 0;
    const sector_t* front = NULL;
    const sector_t* back  = NULL;

    for (count = mapsubp->numsegs; --count >= 0; segp++)
    { // check lines
        const seg_t* const seg = segp;
        int16_t linenum = seg->linenum;

        static divline_t divl;

        // allready checked other side?
        if(LN_BIT(LB_CHECKED, linenum))
            continue;

        checkedn = CHECKED_ALL, LN_SETBIT(LB_CHECKED, linenum);

        const line_t* const mapline = &_g_maplines[linenum];

        // cph - do what we can before forced to check intersection
        if (mapline->flags & ML_TWOSIDED)
        {

            // no wall to block sight with?
            front = &_g_sectors[seg->frontsectornum];
            back  = &_g_sectors[seg->backsectornum];
            if (SEC_FLOORHEIGHT(front) == SEC_FLOORHEIGHT(back) && SEC_CEILINGHEIGHT(front) == SEC_CEILINGHEIGHT(back))
                continue;

            // possible occluder
            // because of ceiling height differences
            opentop = SEC_CEILINGHEIGHT(front) < SEC_CEILINGHEIGHT(back) ?
                        SEC_CEILINGHEIGHT(front) : SEC_CEILINGHEIGHT(back) ;

            // because of floor height differences
            openbottom = SEC_FLOORHEIGHT(front) > SEC_FLOORHEIGHT(back) ?
                        SEC_FLOORHEIGHT(front) : SEC_FLOORHEIGHT(back) ;
        }

        // Forget this line if it doesn't cross the line of sight
        if (P_PointSide(mapline->v1.x, mapline->v1.y) == P_PointSide(mapline->v2.x, mapline->v2.y))
            continue;

        // line isn't crossed?
        const int16_t ldx = mapline->v2.x - mapline->v1.x, ldy = mapline->v2.y - mapline->v1.y;
        if (P_TraceSide(false, mapline->v1.x, mapline->v1.y, ldx, ldy) == P_TraceSide(true, mapline->v1.x, mapline->v1.y, ldx, ldy))
            continue;

        if (!(mapline->flags & ML_TWOSIDED))
        {
            blocker = linenum + 1;
            return false;
        }
        if (openbottom >= opentop)
            return false;

        divl.x = (fixed_t)mapline->v1.x << FRACBITS;
        divl.y = (fixed_t)mapline->v1.y << FRACBITS;
        divl.dx = (fixed_t)ldx << FRACBITS;
        divl.dy = (fixed_t)ldy << FRACBITS;

        // crosses a two sided line
        fixed_t frac = P_InterceptVector2(&los.strace, &divl);

        if (SEC_FLOORHEIGHT(front) != SEC_FLOORHEIGHT(back))
        {
            fixed_t slope = FixedDiv(openbottom - los.sightzstart, frac);
            if (slope > los.bottomslope)
                los.bottomslope = slope;
        }

        if (SEC_CEILINGHEIGHT(front) != SEC_CEILINGHEIGHT(back))
        {
            fixed_t slope = FixedDiv(opentop - los.sightzstart, frac);
            if (slope < los.topslope)
                los.topslope = slope;
        }

        if (los.topslope <= los.bottomslope)
            return false;               // stop

    }
    // passed the subsector ok
    return true;
}


static NOINLINE boolean P_CrossBSPNodeSides(int16_t bspnum, int16_t* children)
{
    const mapnode_t* const bsp = nodes + bspnum;
    const int8_t side  = P_TraceSide(false, bsp->x, bsp->y, bsp->dx, bsp->dy) & 1;
    const int8_t side2 = P_TraceSide(true, bsp->x, bsp->y, bsp->dx, bsp->dy);

    children[0] = bsp->children[side];
    children[1] = bsp->children[side^1];
    return side == side2;
}

static boolean P_CrossBSPNode(int16_t bspnum)
{
    int16_t ending[MAX_BSP_DEPTH];
    int16_t sp = 0;

    while (true)
    {
        while (!(bspnum & NF_SUBSECTOR))
        {
            int16_t children[2];

            if (!P_CrossBSPNodeSides(bspnum, children))
            {
                if (sp == MAX_BSP_DEPTH)
                    I_Error("P_CrossBSPNode: deeper than %i", MAX_BSP_DEPTH);
                ending[sp++] = children[1];
            }
            bspnum = children[0];
        }
        if (!P_CrossSubsector(bspnum == -1 ? 0 : bspnum & ~NF_SUBSECTOR))
            return false;
        if (sp == 0)
            return true;
        bspnum = ending[--sp];
    }
}


// The trace has crossed the two-sided line that sa1_sight has found: narrows the slopes, false if
// nothing is left: walk.S


//
// P_CheckSight
// Returns true
//  if a straight line between t1 and t2 is unobstructed.
// Uses REJECT.
//
// killough 4/20/98: cleaned up, made to use new LOS struct

static NOINLINE void P_SightStart(const mobj_t* t1, const mobj_t* t2)
{
  sx = t1->x >> FRACBITS;
  sy = t1->y >> FRACBITS;
  ex = t2->x >> FRACBITS;
  ey = t2->y >> FRACBITS;
  const fixed_t h1 = P_Height(t1);
  los.topslope = (los.bottomslope = t2->z - (los.sightzstart = t1->z + h1 - (h1 >> 2))) + P_Height(t2);
  los.strace.dx = (los.t2x = t2->x) - (los.strace.x = t1->x);
  los.strace.dy = (los.t2y = t2->y) - (los.strace.y = t1->y);
  cx  = sx + ((uint16_t)los.strace.x != 0);
  cy  = sy + ((uint16_t)los.strace.y != 0);
  sdx = los.strace.dx >> FRACBITS;
  sdy = los.strace.dy >> FRACBITS;
}

// Straight along an axis, or within a unit: sa1_checksight in walk.S leaves these to the C.
static NOINLINE boolean P_SightAxis(const mobj_t* t1, const mobj_t* t2)
{
  const int16_t x = t1->x >> FRACBITS, y = t1->y >> FRACBITS;
  if (blockersmap != _g_subsecsector)
  {
    blockersmap = _g_subsecsector;
    memset(blockers, 0, sizeof(blockers));
  }
  P_SightStart(t1, t2);
  P_NextValidCount();
  blocker = 0;
  const boolean r = P_CrossBSPNode(numnodes-1); // the head node is the last node output
  if (blocker)
    blockers[((uint16_t)(x + y * 11) >> 5) & (BLOCKERS - 1)] = blocker;
  return r;
}

const uint8_t* sa1_groups; // tools/mkrom.py, apart: of the level's subsectors
const uint8_t* sa1_apart;  // 18 bytes for each group
const uint8_t* sa1_clearat; // tools/mkrom.py, clear
uint16_t sa1_clearw, sa1_clearh;
const uint8_t* sa1_odd;

typedef char assertBlockers[BLOCKERS == 64 ? 1 : -1];

// The compiler has to see that P_SightAxis is called from here: build/framecheck.py
boolean P_CheckSight(mobj_t* t1, mobj_t* t2)
{
  const int16_t r = sa1_checksight(t1, t2);
  return r == 2 ? P_SightAxis(t1, t2) : r;
}
