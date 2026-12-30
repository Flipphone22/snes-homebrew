/* The order in which things are painted, against a depth buffer: pc_order LEVEL PICTURES [SEED] [OUTDIR]: Mario is put on floors by chance, all over the area.
 * A pixel is wrong if what is painted there is well behind what is nearest, and so for most of the pixels around it. Lines: wrong, not in the list, where, the polygons */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8; typedef unsigned short u16; typedef short s16; typedef unsigned int u32; typedef int s32;
#include "../game/game.h"
#include "../game/rom.h"
#include "../game/objects.h"
#include "../game/render.h"
extern const u8 *gItems[]; enum { ITEM_POLYS = 7 };
struct Poly { u8 n, color; s16 nx, ny, nz; u16 v[4]; s16 d; u16 map; };
static const int counts[] = ROM_POLY_COUNTS; extern int pc_deep(int);
extern void (*gPainting)(int, int); int pc_shown(int); const u16 *cell_list(void);
static u8 pic[HEIGHT * WIDTH + 256], was[HEIGHT * WIDTH + 256]; /* a polygon that wraps around, from beyond the map, may write a line more */ static short who[HEIGHT * WIDTH];
extern s16 sPx[], sPy[]; extern int sN;
static u8 w1m[HEIGHT * WIDTH]; static int only1; static long m1[8][3][2];
extern int gActorDepth; static int actz[HEIGHT * WIDTH]; /* 0: the level, else how far what moves is */
static void painting(int i, int after) {
    int k;
    if (!after && getenv("CLIPS")) for (k = 0; k < sN; k++) if (sPx[k] < 0 || sPx[k] > WIDTH * 16 + 15 || sPy[k] < 0 || sPy[k] > HEIGHT * 16 + 15) { fprintf(stderr, "OUT polygon %d corner %d of %d: %d %d; view %d %d %d %u %u\n", i, k, sN, sPx[k], sPy[k], gView.x, gView.y, gView.z, gView.yaw, gView.pitch); }
    if (!after) { for (k = 0; k < HEIGHT * WIDTH; k++) if (pic[k] != was[k]) who[k] = -2, actz[k] = gActorDepth; memcpy(was, pic, sizeof(who) / 2); memset(pic, 255, sizeof(who) / 2); }
    else { for (k = 0; k < HEIGHT * WIDTH; k++) if (pic[k] != 255) who[k] = after == 3 ? -2 : i, actz[k] = after == 3 ? gActorDepth : 0, w1m[k] = after == 2; else pic[k] = was[k]; memcpy(was, pic, sizeof(who) / 2); }
}
 static long late; static int lates[9], nl;
extern void (*gMarking)(int, int); static u8 before_[HEIGHT * WIDTH + 256], top[HEIGHT * WIDTH]; static int treez[HEIGHT * WIDTH]; static long trees_over, cutoff, through_, trees, treepics; /* the level's flat pictures (trees): what is painted over them from further away, and they over what is nearer */
static void marking(int z, int after) { int k; if (!after) { painting(0, 0); memcpy(pic, was, sizeof(who) / 2); memcpy(before_, pic, sizeof(who) / 2); memset(pic, 255, sizeof(who) / 2); return; }
    for (k = 0; k < HEIGHT * WIDTH; k++) if (pic[k] == 255) pic[k] = before_[k]; else { trees_over += who[k] == -2 && z > actz[k] + 30; who[k] = -3; if (!treez[k] || z < treez[k]) treez[k] = z; top[k] = 1; }
    memcpy(was, pic, sizeof(who) / 2); }
static double zz[HEIGHT][WIDTH]; static int id[HEIGHT][WIDTH]; static float *deep; /* of each polygon at each pixel */
static void nearest(void) {
    const u8 *V = ROM(0x43B700); const struct Poly *P = (const struct Poly *) gItems[ITEM_POLYS];
    double a = gView.yaw * M_PI / 32768, b = gView.pitch * M_PI / 32768; int i, j, k, x, y;
    for (y = 0; y < HEIGHT; y++) for (x = 0; x < WIDTH; x++) zz[y][x] = 8000, id[y][x] = -1;
    for (i = 0; i < counts[gLevel] * HEIGHT * WIDTH; i++) deep[i] = 1e9;
    for (i = 0; i < counts[gLevel]; i++) {
        const struct Poly *p = &P[i]; int n = p->n & 15, m = n, cur = 0; double c[2][20][3], N[3] = { 0 }, d;
        if (n < 3 || !pc_shown(i)) continue;
        for (j = 0; j < n; j++) { const s16 *v = (const s16 *) (V + p->v[j]); double dx = v[0] - gView.x, dy = v[1] - gView.y, dz = v[2] - gView.z, zf = -(dx * sin(a) + dz * cos(a));
            c[0][j][0] = (dx * cos(a) - dz * sin(a)) / 1.2; c[0][j][1] = (zf * sin(b) + dy * cos(b)) / 1.05; c[0][j][2] = zf * cos(b) - dy * sin(b); }
        for (j = 0; j < n; j++) { double *e = c[0][j], *f = c[0][(j + 1) % n]; N[0] += (e[1] - f[1]) * (e[2] + f[2]); N[1] += (e[2] - f[2]) * (e[0] + f[0]); N[2] += (e[0] - f[0]) * (e[1] + f[1]); }
        d = N[0] * c[0][0][0] + N[1] * c[0][0][1] + N[2] * c[0][0][2];
        if (d <= 0 && !(p->n & 128)) continue;
        for (j = k = 0; j < m; j++) { double *e = c[0][j], *f = c[0][(j + 1) % m]; int q;
            if (e[2] >= 1) memcpy(c[1][k++], e, 24);
            if ((e[2] >= 1) != (f[2] >= 1)) { double t = (1 - e[2]) / (f[2] - e[2]); for (q = 0; q < 3; q++) c[1][k][q] = e[q] + (f[q] - e[q]) * t; k++; } }
        if ((m = k) < 3) continue;
        for (j = 0; j < m; j++) { double *e = c[1][j]; e[0] = 64 + 128 * e[0] / e[2]; e[1] = 46 - 128 * e[1] / e[2]; }
        for (y = 0; y < HEIGHT; y++) { double l = 1e9, r = -1e9, cy = y + .5;
            for (j = 0; j < m; j++) { double *e = c[1][j], *f = c[1][(j + 1) % m], X; if ((e[1] <= cy) == (f[1] <= cy)) continue; X = e[0] + (f[0] - e[0]) * (cy - e[1]) / (f[1] - e[1]); if (X < l) l = X; if (X > r) r = X; }
            for (x = l < 0 ? 0 : (int) ceil(l - .5); x < WIDTH && x + .5 <= r; x++) { double Z = d / (N[0] * (x + .5 - 64) / 128 + N[1] * (46 - cy) / 128 + N[2]);
                if (Z > 40) { /* nearer than that is cut off */ deep[(i * HEIGHT + y) * WIDTH + x] = Z; if (Z < zz[y][x]) zz[y][x] = Z, id[y][x] = i; } } }
    }
}
int main(int argc, char **v) {
    int level = atoi(v[1]), n = atoi(v[2]), i, j, k, x, y, np, tries; static u8 bad[HEIGHT][WIDTH]; long sum = 0, lost = 0, some = 0, seen = 0; double *at, all = 0; int only = v[4] && v[5] ? atoi(v[5]) : -1;
    static const u32 pals[] = ROM_PAL_ALL; int here[5]; int fixed = getenv("AT") && sscanf(getenv("AT"), "%d,%d,%d,%d", &here[0], &here[1], &here[2], &here[3]) == 4;
    srand(v[3] ? atoi(v[3]) : 1);
    game_start(); game_level(level); render_level(level); objects_level(level);
    np = counts[level]; at = calloc(np + 1, 8); deep = malloc(sizeof(float) * HEIGHT * WIDTH * 2400);
    #define CORNER(q) ((const s16 *) (ROM(0x43B700) + p->v[q]))
    for (i = 0; i < np; i++) { const struct Poly *p = (const struct Poly *) gItems[ITEM_POLYS] + i; const s16 *a = CORNER(0), *b = CORNER(1), *c = CORNER(2);
        if ((p->n & 15) >= 3 && p->ny > 11000 && !(p->n & 64)) all += sqrt(fabs((double) (b[0] - a[0]) * (c[2] - a[2]) - (double) (b[2] - a[2]) * (c[0] - a[0]))); at[i + 1] = all; } /* small ones are not forgotten */
    for (k = 0; k < n; k++) {
        double r = (rand() / (RAND_MAX + 1.)) * all, s = rand() / (RAND_MAX + 1.), t = rand() / (RAND_MAX + 1.); u16 yaw = rand() >> 4; int ours = 0, miss = 0, h[2400] = { 0 }, w1 = -1, w2 = -1, best = 0; static int pair[2400][2400 / 8];
        const struct Poly *p; const s16 *a, *b, *c; short px, py, pz;
        for (i = 0; at[i + 1] <= r; i++) {}
        p = (const struct Poly *) gItems[ITEM_POLYS] + i; j = 1 + rand() % ((p->n & 15) - 2); a = CORNER(0); b = CORNER(j); c = CORNER(j + 1); if (s + t > 1) s = 1 - s, t = 1 - t;
        px = a[0] + s * (b[0] - a[0]) + t * (c[0] - a[0]); py = a[1] + s * (b[1] - a[1]) + t * (c[1] - a[1]); pz = a[2] + s * (b[2] - a[2]) + t * (c[2] - a[2]);
        if (getenv("AROUND")) { int c0, c1, c2, c3, rr; sscanf(getenv("AROUND"), "%d,%d,%d,%d,%d", &c0, &c1, &c2, &c3, &rr); if (abs(px - c0) > rr || abs(pz - c2) > rr || abs(py - c1) > rr + 200) { continue; } if (rr < 600) yaw = c3 + (rand() % 4096 - 2048) * rr / 300; }
        if (fixed) px = here[0], py = here[1], pz = here[2], yaw = here[3];
        if (px > 7500 || px < -7500 || pz > 7500 || pz < -7500) continue; /* beyond the map is no camera */
        game_place(px, py + 5, pz, yaw);
        for (i = 0; i < 3; i++) { game_step(0); if (game_leaves() >= 0) break; game_camera(0); }
        if (i < 3 || gLevel != level) { game_level(level); render_level(level); objects_level(level); continue; }
        if (only >= 0 && k != only) continue;
        game_camera_place(); game_pose(); for (i = 0; i < 40; i++) render_view(&gView); /* what was far beside the last picture is looked at again */ render_mario(); render_looks(); objects_draw(); render_horizon();
        memset(pic, 224, sizeof(who) / 2); memcpy(was, pic, sizeof(who) / 2); for (i = 0; i < HEIGHT * WIDTH; i++) who[i] = -1;
        memset(treez, 0, sizeof treez); memset(top, 0, sizeof top); gMarking = marking; gPainting = painting; render_world(pic); painting(0, 0); memcpy(pic, was, sizeof(who) / 2);
        if (abs(gPose.y - py) > 60 || abs(gPose.x - px) > 100 || abs(gPose.z - pz) > 100) continue; /* nothing solid there */
        if (getenv("MATCH")) { /* how near is it to a picture (r, g, b of 128 x 92)? AROUND: only near a place */
            static u8 want[HEIGHT * WIDTH * 3]; static long least = 0x7FFFFFFF; static int have; long d = 0; const u16 *pal = ROM(pals[gLevel]); FILE *f;
            if (!have) { f = fopen(getenv("MATCH"), "rb"); fread(want, 3, HEIGHT * WIDTH, f); fclose(f); have = 1; }
            for (i = 14 * WIDTH; i < HEIGHT * WIDTH; i++) { u16 q = pal[pic[i]]; int a = (q & 31) * 8 - want[3 * i], b = (q >> 5 & 31) * 8 - want[3 * i + 1], c = (q >> 10 & 31) * 8 - want[3 * i + 2]; d += abs(a) + abs(b) + abs(c); }
            if (d < least) { least = d; printf("match %ld %d %d %d %d\n", d / ((HEIGHT - 14) * WIDTH), px, py, pz, yaw); fflush(stdout); }
            continue;
        }
        nearest(); memset(bad, 0, sizeof bad); seen++;
        for (y = 0; y < HEIGHT; y++) for (x = 0; x < WIDTH; x++) { int w = who[y * WIDTH + x]; double Z = zz[y][x], q = w >= 0 ? deep[(w * HEIGHT + y) * WIDTH + x] : 1e8;
            if (w < -1 || id[y][x] < 0 || w == id[y][x] || pc_deep(((const struct Poly *) gItems[ITEM_POLYS])[id[y][x]].color)) continue;
            if (w >= 0 && q > 1e8) continue;    /* its edge: rounding */
            if (q > Z * 1.03 + 20) bad[y][x] = 1; }
        for (y = 1; y < HEIGHT - 1; y++) for (x = 1; x < WIDTH - 1; x++) if (bad[y][x] && bad[y-1][x-1] + bad[y-1][x] + bad[y-1][x+1] + bad[y][x-1] + bad[y][x+1] + bad[y+1][x-1] + bad[y+1][x] + bad[y+1][x+1] >= 6) {
            const u16 *l; int t = id[y][x]; for (l = cell_list(); *l != 0xFFFF; l++) if (*l >> 1 == t) break;
            if (*l == 0xFFFF) miss++; else ours++;
            if (w1m[y * WIDTH + x]) { late++; if (!only1) { int pc_late_kind(int), pc_late_y(int), wh = who[y * WIDTH + x]; const struct Poly *q = (const struct Poly *) gItems[ITEM_POLYS] + who[y * WIDTH + x]; m1[(pc_late_kind(wh) + 1) & 7][q->ny > 11585 ? 0 : q->ny < -11585 ? 2 : 1][gView.y > pc_late_y(wh)]++; } if (only >= 0) { int f; for (f = 0; f < nl && lates[f] != who[y * WIDTH + x]; f++) {} if (f == nl && nl < 9) lates[nl++] = who[y * WIDTH + x]; } }
            bad[y][x] = 2; if (++h[t] > best) best = h[t], w1 = t, w2 = who[y * WIDTH + x]; }
        if (only >= 0 && w1 >= 0) { const u16 *l; int q, m; for (l = cell_list(), i = 0; *l != 0xFFFF; l++, i++) if (*l >> 1 == w1 || *l >> 1 == w2) printf("place %d: %d\n", i, *l >> 1);
            for (m = 0; m < 2; m++) if ((q = m ? w2 : w1) >= 0) { p = (const struct Poly *) gItems[ITEM_POLYS] + q; printf("%d: flags %d colour %d normal %d %d %d d %d:", q, p->n, p->color, p->nx, p->ny, p->nz, p->d); for (i = 0; i < (p->n & 15); i++) printf(" %d,%d,%d", CORNER(i)[0], CORNER(i)[1], CORNER(i)[2]); printf("\n"); } }
        { int c = 0, t = 0, m = 0; for (y = 0; y < HEIGHT; y++) for (x = 0; x < WIDTH; x++) { int q = y * WIDTH + x, w = who[q]; double Z = treez[q]; if (!Z) continue; m++;
            if (w >= 0) { double e = deep[(w * HEIGHT + y) * WIDTH + x]; if (e < 1e8 && e > Z * 1.03 + 20) c++; } else if (w == -3 && id[y][x] >= 0 && Z > zz[y][x] * 1.1 + 100) t++; }
          trees += m; cutoff += c; through_ += t; treepics += c >= 12; if (c >= 12 || t >= 12) printf("tree %d %d of %d cut off %d through %d mario %d %d %d %u\n", level, k, m, c, t, px, py, pz, yaw); }
        sum += ours; lost += miss; some += ours + miss >= 60;
        if (ours + miss >= 60 || only >= 0) printf("%d %d wrong %d absent %d mario %d %d %d %u view %d %d %d %d over %d: %d\n", level, k, ours + miss, miss, px, py, pz, yaw, gView.x, gView.y, gView.z, gView.yaw, w1, w2);
        if (v[4] && only >= 0) { char f[300]; const u16 *pal = ROM(pals[gLevel]); FILE *o; snprintf(f, 300, "%s/o%d-%d.ppm", v[4], level, k); o = fopen(f, "wb"); fprintf(o, "P6 %d %d 255\n", WIDTH * 2, HEIGHT);
            for (y = 0; y < HEIGHT; y++) for (i = 0; i < 2; i++) for (x = 0; x < WIDTH; x++) { u16 q = pal[pic[y * WIDTH + x]]; if (i && bad[y][x] == 2) q = 0x7C1F; fputc((q & 31) << 3, o); fputc((q >> 5 & 31) << 3, o); fputc((q >> 10 & 31) << 3, o); }
            fclose(o); }
    }
    printf("area %d: %ld pictures, %.3f%% of the pixels in the wrong order, %.3f%% absent, %.1f%% of the pictures with a patch of 60; %.3f%% painted late\n", level, seen, 100. * sum / seen / (WIDTH * HEIGHT), 100. * lost / seen / (WIDTH * HEIGHT), 100. * some / seen, 100. * late / seen / (WIDTH * HEIGHT));
    printf("area %d trees: %ld points, %.2f%% cut off, %.2f%% through what is nearer, %.2f%% over things, %ld of %ld pictures\n", level, trees, 100. * cutoff / (trees + !trees), 100. * through_ / (trees + !trees), 100. * trees_over / (trees + !trees), treepics, seen);
    if (getenv("WHY")) for (i = 0; i < 8; i++) for (j = 0; j < 3; j++) for (k = 0; k < 2; k++) if (m1[i][j][k]) printf("%d actor kind %d %s camera %s: %.3f%%\n", level, i - 1, j ? j > 1 ? "ceiling" : "wall" : "floor", k ? "above" : "below", 100. * m1[i][j][k] / seen / (WIDTH * HEIGHT));
    return 0;
}
