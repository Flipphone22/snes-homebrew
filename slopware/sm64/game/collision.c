/* The decomp's surface_collision.c for levels prepared by tools/dump_levels.c. The lists here are
 * shorter (only what can matter in 256 x 256 units), in the same order; there are no objects with
 * surfaces. f32 is 16.16 fixed point: tools/fixfloat.py. */
#include <PR/ultratypes.h>
#include "sm64.h"
#include "game/level_update.h"
#include "game/mario.h"
#include "game/object_list_processor.h"
#include "surface_collision.h"
#include "surface_load.h"
#include "levels.h"

#define RAW(f) (*(s32 *) &(f)) /* 16.16 */

#include "rom.h"
#include "items.h"
#include "objects.h"
#include "mul.h"
#ifndef ON_PC
#include "shared.h"
#endif
static const u8 *sSurf;           /* surfaces, 48 bytes each */
static const u16 *sGrid[3];       /* floors, ceilings, walls */
static const u8 *sList, *sListW;  /* of walls */
static const u8 *sWalls;
/* What is stood on, or above, 44 bytes: the first 20 are struct Surface's, so that is what the decomp's code gets; y is the lowest or a ceiling's highest, c the corners'
 * x and z; the height is h[0] * x + h[1] * z + h[2]. Walls, 34: the normal in Q15, and what is missing to 16.16 in more (2 bits each, 1 too many); the outline is seen
 * along x or z: min and max are its range there, c where and y. A platform's have before them the distance of the plane and the corners (tools/objects.py, pack_mesh) */
struct Floor { struct { s16 type, force; s8 flags, room; s16 y; s32 normal[3]; } s; s16 c[3][2]; s32 h[3]; };
struct Wall { s16 type, nx; u8 flags, more; s16 low, high, min, max, ny, nz; s32 offset; s16 c[3][2]; } __attribute__((packed));
struct Whole { s32 offset; s16 v[3][3]; } __attribute__((packed));
#define FLOOR_AT(base, at) ((const struct Floor *) ((base) + ((at) & 0xFFFC)))
#define A_WALL 0x40             /* in the flags: a struct Wall */
struct Lists { const u8 *surf, *list, *listw, *walls; const u16 *grid[3]; };
static struct Lists sLevel;
static s32 walls_level(struct WallCollisionData *c, u16 at);
static void rings_none(void);
static struct Surface *level_wall(const void *record);

#ifndef ON_PC /* whole queries: scan.S */
extern u32 scan_level[8];
extern u16 scan_mario, scan_keys[8]; /* 1: it is Mario who asks: the walls near him are put into a list of their own */
extern u16 scan_found;             /* the usual case of the decomp's three questions: 0 if it is not that, and they are in scan_args then */
extern union { struct { f32 x, y, z; struct Surface **which; } at; struct { f32 offset, radius; f32 *pos; } walls; } scan_args;
u16 floor_easy(f32 x, f32 y, f32 z, struct Surface **which);
u16 ceil_easy(f32 x, f32 y, f32 z, struct Surface **which);
u16 walls_easy(f32 *pos, f32 offset, f32 radius);
u16 wall_first(const f32 *pos, f32 offset, f32 radius);
u16 floor_at(f32 x, f32 y, f32 z);
u16 ceil_at(f32 x, f32 y, f32 z);
#endif

#define REGIONS 4
s16 gRegions[6 * REGIONS + 1];     /* boxes of water */
void collision_level(int n) {
    static const u8 blocks[] = ROM_BLOCK_ALL; /* the megabyte of the ROM with the level's data comes to D00000 */
    static const u32 water[] = ROM_WATER_ALL;
    gBlock = blocks[n];
#ifdef ON_PC
    pc_block(blocks[n]);
#else
    BLOCK_REQ = blocks[n];
    while (BLOCK != blocks[n]) {}
#endif
    load_items(n);
#ifdef ON_PC
    pc_block(blocks[n]);
#else
    BLOCK_REQ = blocks[n];          /* it may have been elsewhere */
    while (BLOCK != blocks[n]) {}
#endif
    sSurf = gItems[ITEM_SURF];
    sGrid[SPATIAL_PARTITION_FLOORS] = (const u16 *) gItems[ITEM_GRIDF];
    sGrid[SPATIAL_PARTITION_CEILS] = (const u16 *) (gItems[ITEM_GRIDF] + 0x200);
    sGrid[SPATIAL_PARTITION_WALLS] = (const u16 *) gItems[ITEM_GRIDW];
    sList = gItems[ITEM_LIST];
    sListW = gItems[ITEM_LISTW];
    sWalls = gItems[ITEM_SURFW];
#ifndef ON_PC
    scan_level[0] = (u32) gItems[ITEM_GRIDF]; scan_level[1] = (u32) gItems[ITEM_GRIDF] + 0x200; scan_level[2] = (u32) gItems[ITEM_GRIDW]; scan_level[7] = (u32) sListW;
    scan_level[3] = (u32) sList; scan_level[4] = (u32) sWalls; scan_level[5] = (u32) sSurf;
#endif
#ifndef ON_PC
    scan_keys[1] = scan_keys[5] = 0;
#endif
    sLevel.surf = sSurf; sLevel.list = sList; sLevel.listw = sListW; sLevel.walls = sWalls;
    rings_none();
    sLevel.grid[0] = sGrid[0]; sLevel.grid[1] = sGrid[1]; sLevel.grid[2] = sGrid[2];
    solids_none();
    { const s16 *q = ROM(water[n]); u16 i, k = 6 * q[0] + 1; for (i = 0; i < k; i++) gRegions[i] = q[i]; }    /* water rises and sinks: game/places.inc */
    gEnvironmentRegions = gRegions[0] ? (TerrainData *) gRegions : NULL;
}

void alloc_surface_pools(void) {}
void load_area_terrain(UNUSED s16 index, TerrainData *data, UNUSED RoomData *rooms, UNUSED s16 *macro) {
    collision_level((int) data);
}

static const u16 *list_at(int kind, s16 x, s16 z) {
    u16 zz = z + 0x2000, xx = x + 0x2000, at; /* tools/squeeze.c */
    at = sGrid[kind][(zz >> 10) * 16 + (xx >> 10)] + ((zz >> 5 & 0x18) | (xx >> 7 & 6));
    at = *(const u16 *) ((const u8 *) sGrid[kind] + at);
    return at ? (const u16 *) ((kind == SPATIAL_PARTITION_WALLS ? sListW : sList) + at) : NULL;
}

/* What may matter in a list, without floats: scan.S; in C on the PC. The rest of a list after each. */
static s16 clamp(s32 v) { return v < -16000 ? -16000 : v > 16000 ? 16000 : v; }
#ifdef ON_PC
static struct { const u16 *list; s16 x, y, z, lo, hi, limit; } sScan;
#define SCAN(f) sScan.f
static void scan_from(const u16 *l, const u8 *base) { sScan.list = l; }
static s16 high(s16 a, s16 b) { return (s16) ((s32) a * b >> 16); }

static u16 wall_next(void) {
    u16 at;
    for (; (at = *sScan.list) != 0; sScan.list++) {
        const struct Wall *w = (const struct Wall *) (sWalls + at);
        s16 q = w->flags & SURFACE_FLAG_X_PROJECTION ? sScan.z : sScan.x, d;
        if (sScan.lo < w->low || sScan.hi > w->high || q < w->min - 2 || q > w->max + 2) continue;
        d = high(w->nx, sScan.x) + high(w->ny, sScan.y) + high(w->nz, sScan.z) + ((s16) (w->offset >> 16) >> 1) + 1;
        if (d < -sScan.limit || d > sScan.limit) continue;
        sScan.list++;
        return at;
    }
    return 0;
}

/* (z1 - z) * (x2 - x1) - (x1 - x) * (z2 - z1), its sign */
static s32 edge(s16 x, s16 z, const s16 *a, const s16 *b) {
    return (s32) (a[1] - z) * (b[0] - a[0]) - (s32) (a[0] - x) * (b[1] - a[1]);
}

static u16 floor_next(void) {
    u16 at;
    while ((at = *sScan.list++) != 0) {
        const struct Floor *s = FLOOR_AT(sSurf, at);
        if (s->s.y > sScan.limit) continue;
        if (!(at & 1) && (edge(sScan.x, sScan.z, s->c[0], s->c[1]) < 0 || edge(sScan.x, sScan.z, s->c[1], s->c[2]) < 0 || edge(sScan.x, sScan.z, s->c[2], s->c[0]) < 0)) continue;
        return at;
    }
    return 0;
}

static u16 ceil_next(void) {
    u16 at;
    while ((at = *sScan.list++) != 0) {
        const struct Floor *s = FLOOR_AT(sSurf, at);
        if (s->s.y < sScan.limit) continue;
        if (!(at & 1) && (edge(sScan.x, sScan.z, s->c[0], s->c[1]) > 0 || edge(sScan.x, sScan.z, s->c[1], s->c[2]) > 0 || edge(sScan.x, sScan.z, s->c[2], s->c[0]) > 0)) continue;
        return at;
    }
    return 0;
}
#else
struct Scan { u16 list, bank, at, base; s16 x, y, z, lo, hi, limit; u16 temp[3], first; };
#define SCAN(f) (((volatile struct Scan *) 0x000080)->f)
static void scan_from(const u16 *l, const u8 *base) {
    SCAN(list) = (u16) (u32) l;
    SCAN(bank) = (u32) l >> 16;
    SCAN(at) = 0;
    SCAN(base) = ((u32) base >> 16) * 0x101;
    SCAN(first) = (u16) (u32) base;
}
u16 wall_next(void);
u16 floor_next(void);
u16 ceil_next(void);
#endif

static int near_walls(const f32 *pos, f32 offset);
static f32 height_at(u16 at, s16 x, s16 z) {
    const s32 *h = FLOOR_AT(sSurf, at)->h;
    f32 r;
    RAW(r) = h[0] * x + h[1] * z + h[2];
    return r;
}

s32 f32_find_wall_collision(f32 *xPtr, f32 *yPtr, f32 *zPtr, f32 offsetY, f32 radius) {
    struct WallCollisionData c;
    s32 n;
    c.offsetY = offsetY;
    c.radius = radius;
    c.x = *xPtr;
    c.y = *yPtr;
    c.z = *zPtr;
    c.numWalls = 0;
    n = find_wall_collisions(&c);
    *xPtr = c.x;
    *yPtr = c.y;
    *zPtr = c.z;
    return n;
}

/* which side of an edge of the outline */
static inline __attribute__((always_inline)) s32 side(s16 w, s16 y, const s16 *a, const s16 *b) {
    return mul_32(a[1] - y, b[0] - a[0]) - mul_32(a[0] - w, b[1] - a[1]);
}
#define EXACT(q, k) ((s32) (q) * 2 + (surf->more >> (k) & 3) - 1)      /* 16.16 */

static s32 wall(const struct Wall *surf, struct WallCollisionData *data, f32 x, f32 y, f32 z) {
    f32 radius, offset, nx, ny, nz, o;
#ifdef ON_PC    /* scan.S has asked that */
    s16 yy = (s16) (RAW(y) >> 16), w;
    int positive;
    if (surf->flags & SURFACE_FLAG_X_PROJECTION) { /* mirrored: z for -z */
        w = (s16) (RAW(z) >> 16);
        positive = !(EXACT(surf->nx, 0) > 0);
    } else {
        w = (s16) (RAW(x) >> 16);
        positive = EXACT(surf->nz, 4) > 0;
    }
    if (positive) {
        if (side(w, yy, surf->c[0], surf->c[1]) > 0 || side(w, yy, surf->c[1], surf->c[2]) > 0 || side(w, yy, surf->c[2], surf->c[0]) > 0) return 0;
    } else {
        if (side(w, yy, surf->c[0], surf->c[1]) < 0 || side(w, yy, surf->c[1], surf->c[2]) < 0 || side(w, yy, surf->c[2], surf->c[0]) < 0) return 0;
    }
#endif
    radius = data->radius;      /* the products last: most are gone by now */
    RAW(nx) = EXACT(surf->nx, 0); RAW(ny) = EXACT(surf->ny, 2); RAW(nz) = EXACT(surf->nz, 4); RAW(o) = surf->offset;
    offset = nx * x + ny * y + nz * z + o;
    if (offset < -radius || offset > radius) return 0;
    if (gCheckingSurfaceCollisionsForCamera) {
        if (surf->flags & SURFACE_FLAG_NO_CAM_COLLISION) return 0;
    } else {
        if (surf->type == SURFACE_CAMERA_BOUNDARY) return 0;
        if (surf->type == SURFACE_VANISH_CAP_WALLS && gCurrentObject != NULL
            && ((gCurrentObject->activeFlags & ACTIVE_FLAG_MOVE_THROUGH_GRATE)
                || (gCurrentObject == gMarioObject && (gMarioState->flags & MARIO_VANISH_CAP))))
            return 0;
    }
    data->x += nx * (radius - offset);
    data->z += nz * (radius - offset);
    if (data->numWalls < 4) data->walls[data->numWalls++] = (struct Surface *) surf;            /* the record: find_wall_collisions */
    return 1;
}

static s32 walls_level(struct WallCollisionData *c, u16 at) { /* at: the first one, if wall_first has just found it */
    s32 n = 0;
    s16 x = (s16) (s32) c->x, z = (s16) (s32) c->z;
    const u16 *l;
    f32 qx, qy, qz;
    s16 lo, hi;
    c->numWalls = 0;
#ifndef ON_PC
    if (!at && !(at = wall_first(&c->x, c->offsetY, c->radius))) return 0; /* nearly always */
#endif
    if (x <= -LEVEL_BOUNDARY_MAX || x >= LEVEL_BOUNDARY_MAX || z <= -LEVEL_BOUNDARY_MAX || z >= LEVEL_BOUNDARY_MAX)
        return 0;
#ifdef ON_PC
    if (!(l = list_at(SPATIAL_PARTITION_WALLS, x, z))) return 0;
#endif
    if (c->radius > 200.0f) c->radius = 200.0f;
    qx = c->x;
    qy = c->y + c->offsetY;
    qz = c->z;
#ifndef ON_PC /* on from there */
    do n += wall((const struct Wall *) (sWalls + at), c, qx, qy, qz); while ((at = wall_next()) != 0);
#else
    lo = (s16) (RAW(qy) >> 16);
    hi = RAW(qy) & 0xFFFF ? lo + 1 : lo;
    scan_from(l, sWalls);
    SCAN(x) = x;
    SCAN(y) = clamp(lo);
    SCAN(z) = z;
    SCAN(lo) = clamp(lo);
    SCAN(hi) = clamp(hi);
    SCAN(limit) = ((s16) (RAW(c->radius) >> 16) >> 1) + 6;
    while ((at = wall_next()) != 0) n += wall((const struct Wall *) (sWalls + at), c, qx, qy, qz);
#endif
    return n;
}

#ifndef ON_PC /* mario.c's, which copies there and back: build.sh takes that one out */
static __attribute__((noinline)) struct Surface *resolve_all(void) {
    f32 *pos = scan_args.walls.pos, offset = scan_args.walls.offset, radius = scan_args.walls.radius;
    struct WallCollisionData c;
    struct Surface *wall = NULL;
    u16 at = scan_found == 0xFFFF ? wall_first(pos, offset, radius) : scan_found;
    int near = gNears[2] && near_walls(pos, offset);
    if (!at && !near) return NULL;
    c.x = pos[0];
    c.y = pos[1];
    c.z = pos[2];
    c.radius = radius;
    c.offsetY = offset;
    if (near) { if (find_wall_collisions(&c)) wall = c.walls[c.numWalls - 1]; }
    else if (!walls_level(&c, at)) return NULL;
    else { s16 i; for (i = 0; i < c.numWalls; i++) wall = level_wall(c.walls[i]); }
    pos[0] = c.x;
    pos[1] = c.y;
    pos[2] = c.z;
    return wall;
}
struct Surface *resolve_and_return_wall_collisions(Vec3f pos, f32 offset, f32 radius) { return walls_easy(pos, offset, radius) ? NULL : resolve_all(); }
#endif

static const struct Surface *walk(int kind, s16 x, s16 y, s16 z, f32 *pheight) {
    const u16 *l = list_at(kind, x, z);
    u16 at;
    if (!l) return NULL;
    scan_from(l, sSurf);
    SCAN(x) = x;
    SCAN(z) = z;
    SCAN(limit) = kind == SPATIAL_PARTITION_FLOORS ? clamp(y + 78) : clamp(y - 78);
    while ((at = kind == SPATIAL_PARTITION_FLOORS ? floor_next() : ceil_next()) != 0) {
        const struct Surface *s = (const struct Surface *) FLOOR_AT(sSurf, at);
        f32 h;
        if (gCheckingSurfaceCollisionsForCamera && (s->flags & SURFACE_FLAG_NO_CAM_COLLISION)) continue;
        h = height_at(at, x, z);
        if (kind == SPATIAL_PARTITION_FLOORS ? (f32) y < h - 78.0f : (f32) y > h + 78.0f) continue;
        *pheight = h;
        return s;
    }
    return NULL;
}

static inline __attribute__((always_inline)) f32 ceil_quick(f32 px, f32 py, f32 pz, struct Surface **pceil) {
    f32 height = CELL_HEIGHT_LIMIT;
    s16 x, y, z;
    *pceil = NULL;
#ifndef ON_PC
    if (!gCheckingSurfaceCollisionsForCamera) {
        u16 at = ceil_at(px, py, pz);
        if (at) { *pceil = (struct Surface *) FLOOR_AT(sSurf, at); RAW(height) = SCAN(temp[0]) | (u32) SCAN(temp[1]) << 16; }
        return height;
    }
#endif
    x = (s16) (s32) px, y = (s16) (s32) py, z = (s16) (s32) pz;
    if (x <= -LEVEL_BOUNDARY_MAX || x >= LEVEL_BOUNDARY_MAX || z <= -LEVEL_BOUNDARY_MAX || z >= LEVEL_BOUNDARY_MAX)
        return height;
    *pceil = (struct Surface *) walk(SPATIAL_PARTITION_CEILS, x, y, z, &height);
    return height;
}

static inline __attribute__((always_inline)) f32 floor_quick(f32 px, f32 py, f32 pz, struct Surface **pfloor) {
    f32 height = FLOOR_LOWER_LIMIT;
    s16 x, y, z;
    const struct Surface *s;
    *pfloor = NULL;
#ifndef ON_PC
    if (!gCheckingSurfaceCollisionsForCamera) {
        u16 at = floor_at(px, py, pz);
        if (at) {
            s = (const struct Surface *) FLOOR_AT(sSurf, at);
            RAW(height) = SCAN(temp[0]) | (u32) SCAN(temp[1]) << 16;
            if (gFindFloorIncludeSurfaceIntangible || s->type != SURFACE_INTANGIBLE) { gFindFloorIncludeSurfaceIntangible = FALSE; *pfloor = (struct Surface *) s; return height; }
            height = FLOOR_LOWER_LIMIT;
        }
    }
#endif
    x = (s16) (s32) px, y = (s16) (s32) py, z = (s16) (s32) pz;
    if (x <= -LEVEL_BOUNDARY_MAX || x >= LEVEL_BOUNDARY_MAX || z <= -LEVEL_BOUNDARY_MAX || z >= LEVEL_BOUNDARY_MAX)
        return height;
    s = walk(SPATIAL_PARTITION_FLOORS, x, y, z, &height);
    if (!gFindFloorIncludeSurfaceIntangible) {
        if (s != NULL && s->type == SURFACE_INTANGIBLE)
            s = walk(SPATIAL_PARTITION_FLOORS, x, (s16) (s32) (height - 200.0f), z, &height);
    } else
        gFindFloorIncludeSurfaceIntangible = FALSE;
    *pfloor = (struct Surface *) s;
    return height;
}

/* ---------- what is not the level: platforms, doors, pipes (game/objects.c) ----------
 * The same queries in a shape's own lists, in its own coordinates: it may be turned. What is found is copied to sRing, as the
 * decomp's code keeps pointers to floors and walls, with its normal in the world and whose it is. */
static __attribute__((noinline)) f32 floor_level(f32 px, f32 py, f32 pz, struct Surface **s) { return floor_quick(px, py, pz, s); }
static __attribute__((noinline)) f32 ceil_level(f32 px, f32 py, f32 pz, struct Surface **s) { return ceil_quick(px, py, pz, s); }
struct Near gNear[3][SOLIDS], gNearAll[3];
u16 gNears[3], gSolids;
u8 gLevelOnly;
#define RING 8
static struct { const void *who, *what; u16 turns; s16 x, y, z; struct Surface s; } sRing[RING];
static u8 sNext;
#define WALLS 6                 /* the level's walls that were found last, as the decomp's code wants them */
static struct { const void *what; struct Surface s; } sWallsFound[WALLS];
static u8 sWallNext;
static void rings_none(void) { u8 i; for (i = 0; i < RING; i++) sRing[i].what = 0; for (i = 0; i < WALLS; i++) sWallsFound[i].what = 0; }
static void surface_of(const void *record, struct Surface *to) {
    const struct Wall *surf = record;
    to->type = surf->type; to->force = 0; to->room = 0; to->object = 0;
    to->flags = surf->flags & ~A_WALL;
    if (surf->flags & A_WALL) { RAW(to->normal.x) = EXACT(surf->nx, 0); RAW(to->normal.y) = EXACT(surf->ny, 2); RAW(to->normal.z) = EXACT(surf->nz, 4); }
    else to->normal = ((const struct Surface *) record)->normal;
}

void solids_none(void) { gSolids = gNears[0] = gNears[1] = gNears[2] = 0; }
void solid_add(const struct Solid *o) { /* they stay where they are during a step */
    static const s16 beside[3] = { 2, 2, 60 }, below[3] = { 78, 2100 - 78, 6 }, above[3] = { 2100 - 78, 78, 6 };
    s16 k;
    for (k = 0; k < 3; k++) {
        struct Near *n;
        if (!(o->mesh->solid >> k & 1) && (o->rot != 2 || k == 2)) continue;
        if (o->rot == 2 && o->ridden && k) break;       /* it leans and he stands on it: only what is under him */
        if (gNears[k] == SOLIDS) continue;
        n = &gNear[k][gNears[k]++];
        n->x0 = o->x + o->box[0][0] - beside[k]; n->xn = o->box[0][1] - o->box[0][0] + 2 * beside[k];
        n->z0 = o->z + o->box[2][0] - beside[k]; n->zn = o->box[2][1] - o->box[2][0] + 2 * beside[k];
        n->y0 = o->y + o->box[1][0] - below[k]; n->yn = o->box[1][1] - o->box[1][0] + below[k] + above[k];
        n->o = o;
        gSolids++;
    }
}

void solids_all(void) {
    s16 k;
    u16 i;
    for (k = 0; k < 3; k++) {
        const struct Near *n = gNear[k];
        struct Near *a = &gNearAll[k];
        s16 x0, x1, y0, y1, z0, z1, v;
        if (!gNears[k]) continue;
        x0 = n->x0; x1 = n->x0 + n->xn; y0 = n->y0; y1 = n->y0 + n->yn; z0 = n->z0; z1 = n->z0 + n->zn;
        for (i = gNears[k] - 1, n++; i; i--, n++) {
            if ((v = n->x0) < x0) x0 = v;
            if ((v += n->xn) > x1) x1 = v;
            if ((v = n->y0) < y0) y0 = v;
            if ((v += n->yn) > y1) y1 = v;
            if ((v = n->z0) < z0) z0 = v;
            if ((v += n->zn) > z1) z1 = v;
        }
        a->x0 = x0; a->xn = x1 - x0; a->y0 = y0; a->yn = y1 - y0; a->z0 = z0; a->zn = z1 - z0;
    }
}
static inline __attribute__((always_inline)) const struct Near *next_near(const struct Near *n, u16 *left, s16 x, s16 y, s16 z) {
#ifndef ON_PC
    u16 at;
    SEEK->x = x; SEEK->y = y; SEEK->z = z; SEEK->left = *left; SEEK->at = (u16) (u32) n;
    at = near_next();
    *left = SEEK->left;
    return at ? (const struct Near *) (NEAR_BANK | at) : 0;
#else
    for (; *left; n++) { (*left)--; if (IS_NEAR(n, x, y, z)) return n; }
    return 0;
#endif
}
#define ANY_NEAR(k, x, y, z) IS_NEAR(&gNearAll[k], (s16) (RAW(x) >> 16), (s16) (RAW(y) >> 16), (s16) (RAW(z) >> 16))

static s16 mag(s16 a) { return a < 0 ? -a : a; }
static s32 mulq(s32 a, s16 b) { return mul_32(a >> 16, b) * 2 + mul_q14((u16) a >> 1, b); }

static struct Surface *level_wall(const void *record) {
    u8 i;
    for (i = 0; i < WALLS; i++) if (sWallsFound[i].what == record) return &sWallsFound[i].s;
    do { i = sWallNext; if (++sWallNext == WALLS) sWallNext = 0; } while (&sWallsFound[i].s == gMarioState->wall);
    sWallsFound[i].what = record;
    surface_of(record, &sWallsFound[i].s);
    return &sWallsFound[i].s;
}

static struct Surface *ring(const struct Solid *o, const void *s) {
    struct Surface *r, t;
    u8 i;
    for (i = 0; i < RING; i++) if (sRing[i].what == s && sRing[i].who == o->who) break;
    if (i == RING) { /* not the one that he stands on, or runs against */
        do { i = sNext; sNext = (sNext + 1) & (RING - 1); } while (&sRing[i].s == gMarioState->floor || &sRing[i].s == gMarioState->wall);
        sRing[i].who = o->who; sRing[i].what = s;
        r = &sRing[i].s;
        surface_of(s, r);
        r->flags |= SURFACE_OWNED;
        r->room = gMarioState->floor ? gMarioState->floor->room : 0;
        r->object = (struct Object *) o->who;
    } else {
        r = &sRing[i].s;
        if (sRing[i].turns == o->turns && sRing[i].x == o->x && sRing[i].y == o->y && sRing[i].z == o->z) return r;
    }
    sRing[i].turns = o->turns; sRing[i].x = o->x; sRing[i].y = o->y; sRing[i].z = o->z;
    if (o->rot) {
        s32 a, b, c;
        surface_of(s, &t);
        a = RAW(t.normal.x); b = RAW(t.normal.y); c = RAW(t.normal.z);
        RAW(r->normal.x) = mulq(a, o->turn[0][0]) + mulq(b, o->turn[1][0]) + mulq(c, o->turn[2][0]);
        RAW(r->normal.y) = mulq(a, o->turn[0][1]) + mulq(b, o->turn[1][1]) + mulq(c, o->turn[2][1]);
        RAW(r->normal.z) = mulq(a, o->turn[0][2]) + mulq(b, o->turn[1][2]) + mulq(c, o->turn[2][2]);
    }
    return r;
}

/* where a shape's lists and records count from: some are in several shapes and there once, tools/objects.py */
static inline __attribute__((always_inline)) const u8 *shape_of(const struct Mesh *m) { return m->at_heights ? (const u8 *) ROM(ROM_MESHES) + m->at_heights : (const u8 *) m; }

/* a shape's lists of one kind take the place of the level's for a while. kind: 0 floors, 1 ceilings, 2 walls */
static void lists_of(const struct Mesh *m, int kind) {
    const u8 *b = shape_of(m);
    const u8 *l = b + m->at_list[kind], *t = b + (kind == 2 ? m->at_walls : m->at_surf);
    sGrid[kind] = (const u16 *) ROM(ROM_ANYWHERE);
    if (kind == 2) { sListW = l; sWalls = t; } else { sList = l; sSurf = t; }
#ifndef ON_PC
    scan_level[kind] = ROM_ANYWHERE;
    if (kind == 2) { scan_level[7] = (u32) l; scan_level[4] = (u32) t; } else { scan_level[3] = (u32) l; scan_level[5] = (u32) t; }
#endif
}
static void lists_back(int kind) {
    sGrid[kind] = sLevel.grid[kind];
    if (kind == 2) { sListW = sLevel.listw; sWalls = sLevel.walls; } else { sList = sLevel.list; sSurf = sLevel.surf; }
#ifndef ON_PC
    scan_level[kind] = (u32) sLevel.grid[kind];
    if (kind == 2) { scan_level[7] = (u32) sLevel.listw; scan_level[4] = (u32) sLevel.walls; } else { scan_level[3] = (u32) sLevel.list; scan_level[5] = (u32) sLevel.surf; }
#endif
}

#ifndef ON_PC
/* only for scan.S's queries */
static inline __attribute__((always_inline)) void quick_lists(const struct Mesh *m, int kind) {
    u32 b = (u32) shape_of(m);
    scan_level[kind] = ROM_ANYWHERE;
    if (kind == 2) { scan_level[7] = b + m->at_list[2]; scan_level[4] = b + m->at_walls; }
    else { scan_level[3] = b + m->at_list[kind]; scan_level[5] = b + m->at_surf; }
}
static inline __attribute__((always_inline)) void quick_back(int kind) {
    scan_level[kind] = (u32) sLevel.grid[kind];
    if (kind == 2) { scan_level[7] = (u32) sLevel.listw; scan_level[4] = (u32) sLevel.walls; }
    else { scan_level[3] = (u32) sLevel.list; scan_level[5] = (u32) sLevel.surf; }
}
#endif

static void local(const struct Solid *o, s32 x, s32 y, s32 z, s32 *l) {
    x -= (s32) o->x << 16; y -= (s32) o->y << 16; z -= (s32) o->z << 16;
    if (o->rot && o->r < 3400) { /* 8ths will do */
#ifndef ON_PC
        SEEK->x = (u32) (x << 3) >> 16; SEEK->y = (u32) (y << 3) >> 16; SEEK->z = (u32) (z << 3) >> 16; SEEK->at = (u16) (u32) o->turn;
        lean_local();
        l[0] = (s32) SCAN(x) * 65536 >> 3; l[1] = (s32) SCAN(y) * 65536 >> 3; l[2] = (s32) SCAN(z) * 65536 >> 3;
#else
        s16 j, a = x >> 13, b = y >> 13, c = z >> 13;
        for (j = 0; j < 3; j++) l[j] = (s32) (s16) (((a * o->turn[j][0] + b * o->turn[j][1] + c * o->turn[j][2]) >> 15) + 1) * 8192;
#endif
        if (o->rot == 1) l[1] = y;
    } else if (!o->rot) { l[0] = x; l[1] = y; l[2] = z; }
    else if (o->rot == 1) {
        l[0] = mulq(x, o->turn[0][0]) + mulq(z, o->turn[0][2]);
        l[1] = y;
        l[2] = mulq(x, o->turn[2][0]) + mulq(z, o->turn[2][2]);
    } else {
        int j;
        for (j = 0; j < 3; j++) l[j] = mulq(x, o->turn[j][0]) + mulq(y, o->turn[j][1]) + mulq(z, o->turn[j][2]);
    }
}

/* It leans: any face may be above or below. They stay as they are in the shape's space; how far each looks up is worked out when it turns */
#define FACES 14
#ifndef ON_PC
extern void lean_up(void); /* sa1/scan.S: faces_of's last line */
extern u16 lean_find(void); /* sa1/scan.S: the next face that may be it, 0: none; how far off its plane is then in list, bank */
#endif
static struct Lean { const void *who; const struct Mesh *mesh; u16 turns, n; struct Face *last[2]; struct Face { u16 at; s16 a, b, c, up, k0, k1; s32 o; s16 inv; } f[FACES]; } sLean[2];  /* a, b, c: the normal, 16384 is 1; k0, k1: the axes it is looked at along; inv: 1 / up, 0: not known yet; last: what was found, under and above him: looked at first, the others in its plane are not looked at closely then */
static struct Lean *faces_of(const struct Solid *o) {
    static u8 last;
    const struct Mesh *m = o->mesh;
    const u8 *b = shape_of(m);
    struct Lean *t = &sLean[0];
    struct Face *f;
    s16 k, u0, u1, u2;
    u16 n = 0;
    if (t->who != o->who || t->mesh != m) {
        t++;
        if (t->who != o->who || t->mesh != m) {
#ifdef ON_PC
            if (m->solid & 8) { extern int printf(const char *, ...); extern void abort(void); printf("a shape leans that tools/objects.py, LEANS, does not know\n"); abort(); }
#endif
            if (sLean[0].who == o->who) last = 1;       /* its own old ones go */
            last ^= 1; t = &sLean[last];
            f = t->f;
            for (k = 0; k < 3; k++) {
                const u16 *list = (const u16 *) (b + (u16) (m->at_list[k] + 2));
                u16 from = k == 2 ? m->at_walls : m->at_surf;
                for (; *list && n < FACES; list++) {
                    struct Surface s;
                    s16 n0, n1, n2;
                    surface_of(b + (u16) (from + *list), &s);
                    n0 = RAW(s.normal.x) >> 2; n1 = RAW(s.normal.y) >> 2; n2 = RAW(s.normal.z) >> 2;
                    f->at = from + *list - sizeof(struct Whole);
                    f->a = n0; f->b = n1; f->c = n2; f->o = ((const struct Whole *) (b + f->at))->offset >> 2;
                    n0 = mag(n0); n1 = mag(n1); n2 = mag(n2);
                    f->k0 = n0 > n1 && n0 > n2 ? 1 : 0; f->k1 = n2 >= n0 && n2 > n1 ? 1 : 2;
                    f++; n++;
                }
            }
            t->who = o->who; t->mesh = m; t->n = n; t->turns = o->turns + 1; t->last[0] = t->last[1] = t->f;
        }
    }
    last = t == sLean ? 0 : 1;
    if (t->turns == o->turns) return t;
    t->turns = o->turns;
    u0 = o->turn[0][1]; u1 = o->turn[1][1]; u2 = o->turn[2][1];
#ifndef ON_PC
    SEEK->x = u0; SEEK->y = u1; SEEK->z = u2; SEEK->left = t->n; SEEK->at = (u16) (u32) t->f;
    lean_up();
#else
    for (n = t->n, f = t->f; n; n--, f++) f->up = (f->a * u0 + f->b * u1 + f->c * u2) >> 15;
#endif
    return t;
}
#ifdef ON_PC
static s16 inverse(s16 u) { /* 2^26 / u, as with the cartridge's table */
    u16 v = u < 0 ? -u : u;
    s16 k = 6;
    s32 r;
    while (!(v & 0x8000)) { v <<= 1; k--; }
    r = (65536 + (s32) (0xFFFFFFFFu / (v + 1u) - 65535)) >> k;
    return u < 0 ? -r : r;
}
#endif
static const void *leaning(const struct Solid *o, s16 x, s16 y, s16 z, int sign, s16 *up) { /* how far up it is: up */
    const u8 *b = shape_of(o->mesh);
    struct Lean *t = faces_of(o);
    struct Face **last = &t->last[sign < 0];
#ifdef ON_PC
    struct Face *f = *last;
    const void *best = NULL;
#endif
    s16 p[3], least = sign > 0 ? -2001 : 2001;      /* the next one must be nearer by 1 */
    u16 j;
    x -= o->x; y -= o->y; z -= o->z;
    if (x > 2047 || x < -2047 || z > 2047 || z < -2047 || !t->n) return NULL;
#ifndef ON_PC
    SEEK->x = x; SEEK->y = y; SEEK->z = z; SEEK->at = (u16) (u32) o->turn;
    lean_local();
    p[0] = SCAN(x); p[1] = SCAN(y); p[2] = SCAN(z);
#else
    for (j = 0; j < 3; j++) p[j] = ((x * o->turn[j][0] + y * o->turn[j][1] + z * o->turn[j][2]) >> 15) + 1;
#endif
#ifndef ON_PC
    SCAN(at) = (u16) (u32) *last; SCAN(temp[1]) = 1;
    SCAN(hi) = sign > 0 ? 78 : -78; SCAN(temp[0]) = sign > 0 ? 0 : 0xFFFF; SCAN(limit) = sign > 0 ? 2100 : 2099;
    SCAN(lo) = least; SCAN(first) = (u16) (u32) b; SEEK->y = (u32) b >> 16;
    j = lean_find();
    SCAN(at) = (u16) (u32) t->f; SCAN(temp[1]) = t->n;
    { u16 k = lean_find(); if (k) { j = k; *last = (struct Face *) (NEAR_BANK | k); } }
    if (!j) return NULL;
    *up = SCAN(lo) - sign;
    return b + (u16) (((const struct Face *) (NEAR_BANK | j))->at + sizeof(struct Whole));
#else
    for (j = t->n + 1; j; j--, f = j == t->n ? t->f : f + 1) {
        const struct Whole *s;
        s16 a, c, d;
        s32 e;
        u8 in = 0, out = 0;
        s16 u = f->up;
        if (sign > 0 ? u < 2100 : u > -2100) continue;  /* so steep is a wall */
        e = -(mul_32(f->a, p[0]) + mul_32(f->b, p[1]) + mul_32(f->c, p[2]) + f->o);    /* how far off its plane: d * up */
        if (sign > 0) { if (e > mul_32(78, u) || e <= mul_32(least, u)) continue; }
        else { if (e > mul_32(-78, u) || e <= mul_32(least, u)) continue; }
        d = mul_hi((s16) (e >> 10), inverse(u));
        a = f->k0; c = f->k1;                                                           /* seen along its normal */
        s = (const struct Whole *) (b + f->at);
        {
            s16 va = s->v[0][a], vc = s->v[0][c], wa = s->v[1][a], wc = s->v[1][c], xa = s->v[2][a], xc = s->v[2][c];
            s16 qa = p[a] + mul_q15(o->turn[a][1], d), qc = p[c] + mul_q15(o->turn[c][1], d);
            e = mul_32(wa - va, qc - vc) - mul_32(wc - vc, qa - va); if (e > 200) in = 1; else if (e < -200) out = 1;
            e = mul_32(xa - wa, qc - wc) - mul_32(xc - wc, qa - wa); if (e > 200) in = 1; else if (e < -200) out = 1;
            e = mul_32(va - xa, qc - xc) - mul_32(vc - xc, qa - xa); if (e > 200) in = 1; else if (e < -200) out = 1;
        }
        if (in && out) continue;
        least = d + sign; best = s + 1; *last = f;
    }
    *up = least - sign;
    return best;
#endif
}

/* floors and ceilings are the same but for the direction. kind 0, 1 */
static inline __attribute__((always_inline)) f32 heights_solids(int kind, f32 h, f32 px, f32 py, f32 pz, struct Surface **pfound) {
    const struct Near *n = gNear[kind];
    u16 i;
    s16 x, y0, z;
    OBJ_IN;
    x = RAW(px) >> 16; y0 = RAW(py) >> 16; z = RAW(pz) >> 16;
    for (i = gNears[kind]; (n = next_near(n, &i, x, y0, z)); n++) {
        const struct Solid *o;
        struct Surface *s = NULL;
        s32 y;
        o = n->o;
        if (*pfound && (kind ? o->y - o->r > (s16) (RAW(h) >> 16) + 1 : o->y + o->r < (s16) (RAW(h) >> 16))) continue;
        if (o->rot == 2) {
            s16 up;
            if (!(s = (struct Surface *) leaning(o, x, y0, z, kind ? -1 : 1, &up))) continue;
            y = (s32) (y0 + up) << 16;
        } else {
            s32 l[3];
            f32 a, b, c, k;
            local(o, RAW(px), RAW(py), RAW(pz), l);
            RAW(a) = l[0]; RAW(b) = l[1]; RAW(c) = l[2];
#ifndef ON_PC
            if (!gCheckingSurfaceCollisionsForCamera) {
                u16 at;
                quick_lists(o->mesh, kind);
                at = kind ? ceil_at(a, b, c) : floor_at(a, b, c);
                quick_back(kind);
                if (!at) continue;
                s = (struct Surface *) FLOOR_AT(shape_of(o->mesh) + o->mesh->at_surf, at);
                RAW(k) = SCAN(temp[0]) | (u32) SCAN(temp[1]) << 16;
            } else
#endif
            {
                lists_of(o->mesh, kind);
                k = kind ? ceil_level(a, b, c, &s) : floor_level(a, b, c, &s);
                lists_back(kind);
                if (!s) continue;
            }
            y = RAW(k) + ((s32) o->y << 16);
        }
        if (*pfound && (kind ? y >= RAW(h) : y <= RAW(h))) continue;
        RAW(h) = y;
        *pfound = ring(o, s);
    }
    OBJ_OUT;
    return h;
}
static __attribute__((noinline)) f32 floor_solids(f32 h, f32 px, f32 py, f32 pz, struct Surface **pfloor) { return heights_solids(0, h, px, py, pz, pfloor); }
static __attribute__((noinline)) f32 ceil_solids(f32 h, f32 px, f32 py, f32 pz, struct Surface **pceil) { return heights_solids(1, h, px, py, pz, pceil); }
#ifndef ON_PC
static __attribute__((noinline)) f32 floor_all(void) {
    const f32 x = scan_args.at.x, y = scan_args.at.y, z = scan_args.at.z;
    struct Surface **which = scan_args.at.which;
    f32 h = floor_quick(x, y, z, which);
    if (!gNears[0] || gLevelOnly || !ANY_NEAR(0, x, y, z)) return h;
    return floor_solids(h, x, y, z, which);
}
static __attribute__((noinline)) f32 ceil_all(void) {
    const f32 x = scan_args.at.x, y = scan_args.at.y, z = scan_args.at.z;
    struct Surface **which = scan_args.at.which;
    f32 h = ceil_quick(x, y, z, which);
    if (!gNears[1] || gLevelOnly || !ANY_NEAR(1, x, y, z)) return h;
    return ceil_solids(h, x, y, z, which);
}
f32 find_floor(f32 px, f32 py, f32 pz, struct Surface **pfloor) {
    f32 h;
    if (!floor_easy(px, py, pz, pfloor)) return floor_all();
    RAW(h) = SCAN(temp[0]) | (u32) SCAN(temp[1]) << 16;
    return h;
}
f32 find_ceil(f32 px, f32 py, f32 pz, struct Surface **pceil) {
    f32 h;
    if (!ceil_easy(px, py, pz, pceil)) return ceil_all();
    RAW(h) = SCAN(temp[0]) | (u32) SCAN(temp[1]) << 16;
    return h;
}
#else
f32 find_floor(f32 px, f32 py, f32 pz, struct Surface **pfloor) {
    f32 h = floor_quick(px, py, pz, pfloor);
    if (!gNears[0] || gLevelOnly || !ANY_NEAR(0, px, py, pz)) return h;
    return floor_solids(h, px, py, pz, pfloor);
}
f32 find_ceil(f32 px, f32 py, f32 pz, struct Surface **pceil) {
    f32 h = ceil_quick(px, py, pz, pceil);
    if (!gNears[1] || gLevelOnly || !ANY_NEAR(1, px, py, pz)) return h;
    return ceil_solids(h, px, py, pz, pceil);
}
#endif

static int near_walls(const f32 *pos, f32 offset) {
    const struct Near *n = gNear[2];
    u16 i;
    s16 x, y, z;
    int is = 0;
    if (gLevelOnly) return 0;
    OBJ_IN;
    x = RAW(pos[0]) >> 16; y = (RAW(pos[1]) + RAW(offset)) >> 16; z = RAW(pos[2]) >> 16;
    i = gNears[2];
    if (IS_NEAR(&gNearAll[2], x, y, z) && next_near(n, &i, x, y, z)) is = 1;
    OBJ_OUT;
    return is;
}
/* before the level's walls, as in the decomp */
static __attribute__((noinline)) s32 walls_solids(struct WallCollisionData *c, struct Surface **found, s16 *many) {
    const struct Near *n = gNear[2];
    s32 total = 0;
    s16 k = 0;
    u16 i, j;
    OBJ_IN;
    s16 x = RAW(c->x) >> 16, y = (RAW(c->y) + RAW(c->offsetY)) >> 16, z = RAW(c->z) >> 16;
    const s16 reach = (RAW(c->radius) > (200L << 16) ? 200 : (s16) (RAW(c->radius) >> 16)) + 8;
    for (i = gNears[2]; (n = next_near(n, &i, x, y, z)); n++) {
        const struct Solid *o;
        struct WallCollisionData d;
        s32 l[3], a, b;
        j = 0;
        o = n->o;
        local(o, RAW(c->x), RAW(c->y), RAW(c->z), l);
        { /* turned, its box in the world is larger than what is in it: here is its own */
            const s16 (*b)[2] = o->mesh->box;
            s16 v = l[0] >> 16;
            if (v < b[0][0] - reach || v > b[0][1] + reach) continue;
            v = l[2] >> 16;
            if (v < b[2][0] - reach || v > b[2][1] + reach) continue;
            v = (l[1] + RAW(c->offsetY)) >> 16;
            if (v < b[1][0] - 8 || v > b[1][1] + 8) continue;
        }
        RAW(d.x) = l[0]; RAW(d.y) = l[1]; RAW(d.z) = l[2];
        d.offsetY = c->offsetY; d.radius = c->radius;
#ifndef ON_PC
        quick_lists(o->mesh, 2);
        j = wall_first(&d.x, d.offsetY, d.radius);
        quick_back(2);
        if (!j) continue;
#endif
        lists_of(o->mesh, 2);
        j = walls_level(&d, j);
        lists_back(2);
        if (!j) continue;
        total += j;
        a = RAW(d.x) - l[0]; b = RAW(d.z) - l[2];
        if (o->rot) { s32 t = mulq(a, o->turn[0][0]) + mulq(b, o->turn[2][0]); b = mulq(a, o->turn[0][2]) + mulq(b, o->turn[2][2]); a = t; }
        RAW(c->x) += a; RAW(c->z) += b; x = RAW(c->x) >> 16; z = RAW(c->z) >> 16;
        for (j = 0; j < d.numWalls && k < 4; j++) found[k++] = ring(o, d.walls[j]);
    }
    OBJ_OUT;
    *many = k;
    return total;
}
s32 find_wall_collisions(struct WallCollisionData *c) {
    s32 n = 0;
    s16 k = 0;
    struct Surface *found[4];
    if (gNears[2] && !gLevelOnly && IS_NEAR(&gNearAll[2], (s16) (RAW(c->x) >> 16), (s16) ((RAW(c->y) + RAW(c->offsetY)) >> 16), (s16) (RAW(c->z) >> 16))) n = walls_solids(c, found, &k);
    n += walls_level(c, 0);
    { s16 i; for (i = 0; i < c->numWalls; i++) c->walls[i] = level_wall(c->walls[i]); }
    if (k) { /* the level's are the last ones */
        s16 i;
        if (c->numWalls + k > 4) k = 4 - c->numWalls;
        for (i = c->numWalls - 1; i >= 0; i--) c->walls[i + k] = c->walls[i];
        for (i = 0; i < k; i++) c->walls[i] = found[i];
        c->numWalls += k;
    }
    return n;
}

f32 find_floor_height(f32 x, f32 y, f32 z) {
    struct Surface *floor;
    return find_floor(x, y, z, &floor);
}

struct FloorGeometry sFloorGeo;
f32 find_floor_height_and_data(f32 x, f32 y, f32 z, struct FloorGeometry **geo) {
    struct Surface *floor;
    f32 h = find_floor(x, y, z, &floor);
    *geo = NULL;
    if (floor != NULL) {
        sFloorGeo.normalX = floor->normal.x;
        sFloorGeo.normalY = floor->normal.y;
        sFloorGeo.normalZ = floor->normal.z;
        *geo = &sFloorGeo;
    }
    return h;
}

/* Boxes are few and have integer sides: loX < x only needs floats when x is that near */
f32 find_water_level(f32 x, f32 z) {
    const TerrainData *p = gEnvironmentRegions;
    s32 i, n;
    if (p == NULL) return FLOOR_LOWER_LIMIT;
    n = *p++;
    for (i = 0; i < n; i++, p += 6) {
        if (p[0] < 50 && (f32) p[1] < x && x < (f32) p[3] && (f32) p[2] < z && z < (f32) p[4]) return p[5];
    }
    return FLOOR_LOWER_LIMIT;
}

extern u8 gLevel;
f32 find_poison_gas_level(f32 x, f32 z) { /* only in the Hazy Maze Cave; tools/dump_levels.c has made its 50 a 51: mist */
    const TerrainData *p = gEnvironmentRegions;
    s32 i, n;
    if (gLevel != 16 || p == NULL) return FLOOR_LOWER_LIMIT;
    n = *p++;
    for (i = 0; i < n; i++, p += 6) {
        if (p[0] >= 50 && (f32) p[1] < x && x < (f32) p[3] && (f32) p[2] < z && z < (f32) p[4]) return p[5];
    }
    return FLOOR_LOWER_LIMIT;
}
