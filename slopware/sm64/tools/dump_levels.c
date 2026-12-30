/* On the PC, linked with the reference harness' objects: loads each level with the decomp's own code
 * and writes its static collision for the cartridge, floats as they are:
 *   LEVEL.surf  the surfaces, 48 bytes each (below 64 KB), normal and distance in 16.16 fixed point
 *   LEVEL.heights a floor's or ceiling's height is a * x + b * z + c: 12 bytes each, 16.16
 *   LEVEL.grid  64 x 64 words for floors, then for ceilings, then for walls: where the list of the
 *               surfaces that matter in that 256 x 256 units starts in LEVEL.list, 0 for none
 *   LEVEL.list  words: a surface's offset in LEVEL.surf + flags, in the game's order; 0 ends a list
 *   LEVEL.surfw, .listw the same for walls: 52 bytes, wall_record() below
 *   LEVEL.water the boxes
 * A floor or ceiling is left out where one of its integer edge tests fails for every point (they are
 * linear, so the corners decide). Flags: 1 = no point fails, so the tests can be skipped.
 * A wall is left out where, for each height it covers and radii up to WALL_RADIUS, either its plane is
 * surely too far away or one of the edge tests surely rejects: the bounds of sm64-gba's
 * wall_plane_surely_beyond and wall_edge_sign, which are proved there, at the corners. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <PR/ultratypes.h>
#include "sm64.h"
#include "types.h"
#include "engine/surface_load.h"
#include "game/object_list_processor.h"
#include "levels.h"
#undef INFINITY

#define WALL_RADIUS 110 /* the largest the game asks for: under water */
#define CELL 256
static u16 number[2][8192]; /* surface -> its place: floors and ceilings, walls */
static int numbers[2];
static int place(int walls, int i) { if (!number[walls][i]) { if (++numbers[walls] > (walls ? 1259 : 1364)) { printf("too many surfaces\n"); exit(1); } number[walls][i] = numbers[walls]; } return number[walls][i] * (walls ? 52 : 48); }
static u16 grid[3][64][64];
static u16 lists[2][32768], *list; /* floors and ceilings, walls */
static int useds[2] = { 1, 1 };
static int hashess[2][65536], *hashes;
#define used useds[list == lists[1]]

static int put_list(const u16 *l, int n) {
    unsigned h = 2166136261u, i;
    if (n == 0) return 0;
    for (i = 0; i < n; i++) h = (h ^ l[i]) * 16777619u;
    h = (h ^ (h >> 15)) & 65535;
    for (; hashes[h]; h = (h + 1) & 65535) {
        if (!memcmp(&list[hashes[h]], l, n * 2) && list[hashes[h] + n] == 0) return hashes[h] * 2;
    }
    if (used + n + 1 > 32768) { printf("lists too long\n"); exit(1); }
    hashes[h] = used;
    memcpy(&list[used], l, n * 2);
    list[used + n] = 0;
    used += n + 1;
    return hashes[h] * 2;
}

/* lists that are the end of another: only there. All of them again, the longest first, each looked for in what is there */
static void share_ends(int walls) {
    static u16 all[32768]; static int from[32768], to[65536]; int n = 0, i, j, t, z, x, u = 1, *use = &useds[walls]; u16 *l = lists[walls];
    static struct { int at, n; } r[32768];
    memcpy(all, l, sizeof all);
    for (i = 1; i < *use; i = j + 1) { for (j = i; all[j]; j++) {} r[n].at = i; r[n++].n = j - i; }
    for (i = 1; i < n; i++) for (j = i; j > 0 && r[j].n > r[j - 1].n; j--) { int a = r[j].at, b = r[j].n; r[j] = r[j - 1]; r[j - 1].at = a; r[j - 1].n = b; }
    for (i = 0; i < n; i++) {
        int m = r[i].n; const u16 *a = all + r[i].at;
        for (j = 1; j + m < u; j++) if (!l[j + m] && l[j] == a[0] && !memcmp(l + j, a, m * 2)) break;
        if (j + m >= u) { j = u; memcpy(l + u, a, m * 2 + 2); u += m + 1; }
        to[r[i].at * 2] = j * 2;
    }
    for (t = 0; t < 3; t++) if ((t == SPATIAL_PARTITION_WALLS) == walls) for (z = 0; z < 64; z++) for (x = 0; x < 64; x++) if (grid[t][z][x]) grid[t][z][x] = to[grid[t][z][x]];
    for (i = 0; i < n; i++) for (j = 0; j <= r[i].n; j++) if (l[to[r[i].at * 2] / 2 + j] != all[r[i].at + j]) { printf("ends are not shared right\n"); exit(1); }
    *use = u; (void) from;
}

/* -1: outside for all points, 1: inside for all, 0: both. sign: +1 rejects < 0 (floors), -1 rejects > 0 */
static int covers(struct Surface *s, int x0, int z0, int sign) {
    int x[3] = { s->vertex1[0], s->vertex2[0], s->vertex3[0] }, z[3] = { s->vertex1[2], s->vertex2[2], s->vertex3[2] };
    int e, c, all = 1;
    for (e = 0; e < 3; e++) {
        int f = (e + 1) % 3, in = 0;
        for (c = 0; c < 4; c++) {
            int px = x0 + (c & 1) * (CELL - 1), pz = z0 + (c >> 1) * (CELL - 1);
            int v = (z[e] - pz) * (x[f] - x[e]) - (x[e] - px) * (z[f] - z[e]);
            if (v * sign >= 0) in++;
        }
        if (in == 0) return -1;
        if (in < 4) all = 0;
    }
    return all;
}

static int wall_matters(struct Surface *s, int x0, int z0) {
    double nx = s->normal.x, ny = s->normal.y, nz = s->normal.z, o = s->originOffset, lo = 1e30, hi = -1e30;
    int c, e, xp = (s->flags & SURFACE_FLAG_X_PROJECTION) != 0;
    s64 w[3], y[3], q0, q1;
    int dir = (xp ? s->normal.x : s->normal.z) > 0 ? 1 : -1;
    for (c = 0; c < 8; c++) {
        double d = nx * (x0 + (c & 1) * CELL) + nz * (z0 + (c >> 1 & 1) * CELL) + ny * (c >> 2 ? s->upperY : s->lowerY) + o;
        if (d < lo) lo = d;
        if (d > hi) hi = d;
    }
    if (lo > WALL_RADIUS + 13 || hi < -(WALL_RADIUS + 13)) return 0;
    for (e = 0; e < 3; e++) {
        s16 *v = e == 0 ? s->vertex1 : e == 1 ? s->vertex2 : s->vertex3;
        w[e] = xp ? -v[2] : v[0];
        y[e] = v[1];
    }
    /* q: x, or -z, and its floor */
    q0 = xp ? -(z0 + CELL) : x0;
    q1 = q0 + CELL;
    for (e = 0; e < 3; e++) {
        int f = (e + 1) % 3, sure = 0;
        s64 d1 = w[f] - w[e], d2 = y[f] - y[e];
        for (c = 0; c < 4; c++) {
            s64 q = c & 1 ? q1 : q0, yy = c >> 1 ? s->upperY : s->lowerY;
            s64 a = y[e] - yy, b = w[e] - q, r = a * d1 - b * d2;
            s64 t = (llabs(a) + 2) * llabs(d1) + (llabs(b) + 2) * llabs(d2);
            s64 thr = 2 * (llabs(d1) + llabs(d2)) + (t >> 21) + 2;
            if (r * dir > thr) sure++;
        }
        if (sure == 4) return 0; /* this edge rejects everywhere here */
    }
    return 1;
}

#include <math.h>
/* a wall's record is its surface and 4 bytes; where the object was, the range of the coordinate that its outline is tested in, x or z;
 * the normal's x in Q15 instead of the force, y and z after the rest */
static void wall_record(struct Surface *s, u8 *to) {
    int x = s->flags & SURFACE_FLAG_X_PROJECTION ? 2 : 0;
    s16 a = s->vertex1[x], b = s->vertex2[x], c = s->vertex3[x], *w = (s16 *) (to + 44);
#define Q15(v) ((v) * 32768 > 32767 ? 32767 : (s16) lrint((v) * 32768))
    ((s16 *) to)[1] = Q15(s->normal.x); w[2] = Q15(s->normal.y); w[3] = Q15(s->normal.z);
    w[0] = a < b ? a < c ? a : c : b < c ? b : c;
    w[1] = a > b ? a > c ? a : c : b > c ? b : c;
}

static void save(const char *dir, const char *name, const char *ext, const void *p, int n) {
    char path[512];
    FILE *f;
    snprintf(path, sizeof path, "%s/%s.%s", dir, name, ext);
    f = fopen(path, "wb");
    fwrite(p, 1, n, f);
    fclose(f);
}

/* whatever the decomp's own queries find, anywhere, has to be in the list that is for there */
#include "engine/surface_collision.h"
static int listed(int t, f32 x, f32 z, struct Surface *s) {
    int i = s - sSurfacePool, w = t == SPATIAL_PARTITION_WALLS, at = number[w][i] * (w ? 52 : 48); const u16 *l = lists[w] + grid[t][(s16) z + 8192 >> 8][(s16) x + 8192 >> 8] / 2;
    if (!grid[t][(s16) z + 8192 >> 8][(s16) x + 8192 >> 8] || !at) return 0;
    for (; *l; l++) if ((w ? *l : *l & 0xFFF0) == at) return 1;
    return 0;
}
static void check(const char *name) {
    static const f32 radii[] = { 50, 24, 60, 100, 80, 110 }, offs[] = { 30, 60, 150, 0, -78.5, 10 };
    u32 a = 1; int k, i, found[3] = { 0 }, bad = 0;
#define RND(n) ((a = a * 1664525 + 1013904223) >> 8) % (n)
    for (k = 0; k < 200000; k++) {
        struct WallCollisionData c; struct Surface *s; f32 h;
        if (k % 4) { struct Surface *q = &sSurfacePool[RND(gSurfacesAllocated)]; int j = RND(64), m = RND(64 - j); s16 *A = q->vertex1, *B = q->vertex2, *C = q->vertex3; /* at a surface */
            c.x = (A[0] * j + B[0] * m + C[0] * (64 - j - m)) / 64.f + (int) (RND(400)) / 2.f - 100; c.y = (A[1] * j + B[1] * m + C[1] * (64 - j - m)) / 64.f + (int) (RND(400)) / 2.f - 100; c.z = (A[2] * j + B[2] * m + C[2] * (64 - j - m)) / 64.f + (int) (RND(400)) / 2.f - 100; }
        else { c.x = (s32) (RND(1048576)) / 64.f - 8192; c.y = (s32) (RND(1048576)) / 64.f - 8192; c.z = (s32) (RND(1048576)) / 64.f - 8192; }
        if (c.x <= -8191 || c.x >= 8191 || c.z <= -8191 || c.z >= 8191) continue;
        gFindFloorIncludeSurfaceIntangible = 1; find_floor(c.x, c.y, c.z, &s); if (s) { found[0]++; if (!listed(SPATIAL_PARTITION_FLOORS, c.x, c.z, s)) bad++; }
        find_ceil(c.x, c.y, c.z, &s); if (s) { found[1]++; if (!listed(SPATIAL_PARTITION_CEILS, c.x, c.z, s)) bad++; }
        c.radius = radii[k % 6]; c.offsetY = offs[k / 6 % 6]; h = c.x; { f32 z = c.z; find_wall_collisions(&c); for (i = 0; i < c.numWalls; i++) { found[2]++; if (!listed(SPATIAL_PARTITION_WALLS, h, z, c.walls[i])) bad++; } }
    }
    printf("%s: %d floors, %d ceilings, %d walls found, %d of them not in the lists\n", name, found[0], found[1], found[2], bad);
    if (bad) exit(1);
}

int main(int argc, char **argv) {
    const char *dir = argv[1];
    const struct HarnessLevel *lvl = &gHarnessLevels[atoi(argv[2])];
    int t, cx, cz, sx, sz, i, longest[3] = { 0, 0, 0 };
    s64 total[3] = { 0, 0, 0 };
    static u8 water[256]; int gas = 0;
    extern s32 gSurfacesAllocated;
    alloc_surface_pools();
    { extern const RoomData *const gRoomsOf[]; load_area_terrain(0, (TerrainData *) lvl->collision, (RoomData *) gRoomsOf[atoi(argv[2])], NULL); }
    for (t = 0; t < 3; t++) {
        list = lists[t == SPATIAL_PARTITION_WALLS]; hashes = hashess[t == SPATIAL_PARTITION_WALLS];
        for (cz = 0; cz < 16; cz++) for (cx = 0; cx < 16; cx++) {
            for (sz = 0; sz < 4; sz++) for (sx = 0; sx < 4; sx++) {
                int gx = cx * 4 + sx, gz = cz * 4 + sz, x0 = gx * CELL - 8192, z0 = gz * CELL - 8192, n = 0;
                u16 l[1024];
                struct SurfaceNode *node = gStaticSurfacePartition[cz][cx][t].next;
                for (; node; node = node->next) {
                    struct Surface *s = node->surface;
                    int i = s - sSurfacePool;              /* places from 48 on: 0 ends a list */
                    if (t == SPATIAL_PARTITION_WALLS) {
                        if (wall_matters(s, x0, z0)) l[n++] = place(1, i);
                    } else {
                        int c = covers(s, x0, z0, t == SPATIAL_PARTITION_FLOORS ? 1 : -1);
                        if (s->type == SURFACE_CAMERA_BOUNDARY || s->normal.y == 0.0f) c = -1;
                        /* 2: it is level, so its height is -originOffset (a 0 there would lose its sign) */
                        if (c >= 0 && s->normal.x == 0 && s->normal.z == 0 && s->normal.y == 1 && s->originOffset != 0) c |= 2;
                        if (c >= 0) l[n++] = place(0, i) + c;
                    }
                }
                /* offset 0 is a surface too, but a word of 0 ends the list: the pool's first is unused below */
                grid[t][gz][gx] = put_list(l, n);
                total[t] += n;
                if (n > longest[t]) longest[t] = n;
            }
        }
    }
    {
        /* surfaces start at 48, so that no offset is 0 */
        static u8 surf[2][65536];
        static int heights[1366 * 3];
        int n = gSurfacesAllocated, w;
        share_ends(0); share_ends(1); check(lvl->name);
        if (sizeof(struct Surface) != 48) return 1;
        for (w = 0; w < 2; w++) for (i = 0; i < n; i++) if (number[w][i]) {
            struct Surface *s = &sSurfacePool[i], *t = (struct Surface *) (surf[w] + number[w][i] * (w ? 52 : 48));
            int *f = (int *) &t->normal, *h = heights + 3 * number[w][i];
            double nx = s->normal.x, ny = s->normal.y, nz = s->normal.z, o = s->originOffset;
            memcpy(t, s, 48);
            f[0] = lrint(nx * 65536); f[1] = lrint(ny * 65536); f[2] = lrint(nz * 65536); f[3] = lrint(o * 65536);
            if (w) wall_record(s, surf[1] + number[1][i] * 52);
            if (!w && (ny > 0.01 || ny < -0.01)) { h[0] = lrint(-nx / ny * 65536); h[1] = lrint(-nz / ny * 65536); h[2] = lrint(-o / ny * 65536); }
        }
        save(dir, lvl->name, "heights", heights, (numbers[0] + 1) * 12);
        save(dir, lvl->name, "surf", surf[0], (numbers[0] + 1) * 48);
        save(dir, lvl->name, "surfw", surf[1], (numbers[1] + 1) * 52);
        save(dir, lvl->name, "grid", grid, sizeof grid);
        save(dir, lvl->name, "list", lists[0], useds[0] * 2);
        save(dir, lvl->name, "listw", lists[1], useds[1] * 2);
        for (i = 0; gEnvironmentRegions && i < gEnvironmentRegions[0]; i++) {
            if (gEnvironmentRegions[1 + 6 * i] >= 50 && gEnvironmentRegions[1 + 6 * i] % 10 == 0) { /* 51: only mist */ printf("poison gas\n"); gas |= 1 << i; }
        }
        if (gEnvironmentRegions) memcpy(water, gEnvironmentRegions, 2 + 12 * gEnvironmentRegions[0]);
        for (i = 0; i < 16; i++) if (gas >> i & 1) ((s16 *) water)[1 + 6 * i] = 51; /* as mist */
        save(dir, lvl->name, "water", water, sizeof water);
        printf("%-6s %4d surfaces (%d floors and ceilings, %d walls), lists %5d bytes; on average %.2f floors (%d), %.2f ceilings (%d), %.2f walls (%d); %d boxes\n",
               lvl->name, n, numbers[0], numbers[1], (useds[0] + useds[1]) * 2, total[0] / 4096., longest[0], total[1] / 4096., longest[1], total[2] / 4096., longest[2],
               gEnvironmentRegions ? gEnvironmentRegions[0] : 0);
    }
    return 0;
}
