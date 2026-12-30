/* Every collision query to game/collision.c and to the decomp's: the first ones that differ */
int printf(const char *, ...);
#include <string.h>
#include <PR/ultratypes.h>
#include "sm64.h"
#include "types.h"
#include "engine/surface_collision.h"
#undef INFINITY
extern struct Surface *sSurfacePool;
static int shown;
f32 new_find_floor(f32, f32, f32, struct Surface **); f32 ref_find_floor(f32, f32, f32, struct Surface **);
f32 new_find_ceil(f32, f32, f32, struct Surface **); f32 ref_find_ceil(f32, f32, f32, struct Surface **);
s32 new_find_wall_collisions(struct WallCollisionData *); s32 ref_find_wall_collisions(struct WallCollisionData *);
void new_load_area_terrain(s16, TerrainData *, RoomData *, s16 *); void ref_load_area_terrain(s16, TerrainData *, RoomData *, s16 *);
void ref_alloc_surface_pools(void);
extern const struct { const char *n; const Collision *c; s16 p[5]; } ref_gHarnessLevels[];
void alloc_surface_pools(void) { ref_alloc_surface_pools(); }
void load_area_terrain(s16 i, TerrainData *d, RoomData *r, s16 *m) {
    ref_load_area_terrain(i, (TerrainData *) ref_gHarnessLevels[(int) d].c, r, m);
    new_load_area_terrain(i, d, r, m);
    { /* and anywhere */
        static const f32 radii[] = { 50, 24, 60, 100, 80, 110 }, offs[] = { 30, 60, 150, 0, -78.5, 10 };
        u32 a = 1; int k;
#define RND(n) ((a = a * 1664525 + 1013904223) >> 8) % (n)
        for (k = 0; k < 60000; k++) {
            struct WallCollisionData c; struct Surface *s; f32 h;
            c.x = (s32) (RND(1048576)) / 64.f - 8192; c.y = (s32) (RND(786432)) / 64.f - 5500; c.z = (s32) (RND(1048576)) / 64.f - 8192;
            if (k & 1) { h = ref_find_floor(c.x, 8000, c.z, &s); if (s) c.y = h + RND(400) / 4.f - 60; }
            find_floor(c.x, c.y, c.z, &s); find_ceil(c.x, c.y, c.z, &s);
            c.radius = radii[k % 6]; c.offsetY = offs[k / 6 % 6]; find_wall_collisions(&c);
        }
    }
}
static void show(const char *what, f32 x, f32 y, f32 z, struct Surface *a, struct Surface *b, f32 h, f32 g) {
    if (shown++ > 8) return;
    printf("%s %.9g %.9g %.9g: %g %g\n", what, x, y, z, h, g);
    if (b) printf("  should be #%d type %d flags %d y %d..%d (%d %d %d) (%d %d %d) (%d %d %d) n %g %g %g o %g\n", (int) (b - sSurfacePool), b->type, b->flags, b->lowerY, b->upperY,
        b->vertex1[0], b->vertex1[1], b->vertex1[2], b->vertex2[0], b->vertex2[1], b->vertex2[2], b->vertex3[0], b->vertex3[1], b->vertex3[2], b->normal.x, b->normal.y, b->normal.z, b->originOffset);
    if (a) printf("  is y %d..%d\n", a->lowerY, a->upperY);
}
#define SAME(a, b) (!memcmp(&(a), &(b), 4))
#define ONE(name) f32 name(f32 x, f32 y, f32 z, struct Surface **s) { struct Surface *a, *b; f32 h = new_##name(x, y, z, &a), g = ref_##name(x, y, z, &b); \
    if (!SAME(h, g) || !a != !b || (a && memcmp(a, b, 44))) show(#name, x, y, z, a, b, h, g); *s = b; return g; }
ONE(find_floor)
ONE(find_ceil)
s32 find_wall_collisions(struct WallCollisionData *c) {
    struct WallCollisionData d = *c; s32 n = new_find_wall_collisions(&d), m = ref_find_wall_collisions(c); int i;
    if (n != m || !SAME(d.x, c->x) || !SAME(d.z, c->z)) { show("walls", c->x, c->y + c->offsetY, c->z, 0, m ? c->walls[0] : 0, n, m); }
    return m;
}
