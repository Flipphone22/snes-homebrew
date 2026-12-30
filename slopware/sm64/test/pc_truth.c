/* What the camera would see with a depth buffer and all polygons: how far is the picture from that? */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8; typedef unsigned short u16; typedef short s16; typedef unsigned int u32; typedef int s32;
#include "../game/game.h"
#include "../game/rom.h"
extern const u8 *gItems[]; enum { ITEM_POLYS = 7 };
struct Poly { u8 n, color; s16 nx, ny, nz; u16 v[4]; s16 d; u16 map; };
static const int counts[] = ROM_POLY_COUNTS;
static long total, wrong, holes, missing, frames; static long worst; static int worst_frame;
static long lost[ROM_LEVELS][2176];
void truth(const u8 *pic, int frame, const u16 *list, int sector) {
    const u8 *V = ROM(0x43B700); const struct Poly *P = (const struct Poly *) gItems[ITEM_POLYS];
    static double z[HEIGHT][WIDTH]; static int id[HEIGHT][WIDTH]; static u8 in[2176];
    double a = gView.yaw * M_PI / 32768, b = gView.pitch * M_PI / 32768; int i, j, k, x, y; long bad = 0;
    memset(in, 0, sizeof in); for (; *list != 0xFFFF; list++) in[*list >> 1] = 1;
    for (y = 0; y < HEIGHT; y++) for (x = 0; x < WIDTH; x++) z[y][x] = 8000, id[y][x] = -1;
    for (i = 0; i < counts[gLevel]; i++) {
        const struct Poly *p = &P[i]; int n = p->n & 15, m = n, cur = 0; double c[2][20][3], N[3] = { 0 }, d;
        for (j = 0; j < n; j++) { const s16 *v = (const s16 *) (V + p->v[j]); double dx = v[0] - gView.x, dy = v[1] - gView.y, dz = v[2] - gView.z, zf = -(dx * sin(a) + dz * cos(a));
            c[0][j][0] = (dx * cos(a) - dz * sin(a)) / 1.2; c[0][j][1] = (zf * sin(b) + dy * cos(b)) / 1.05; c[0][j][2] = zf * cos(b) - dy * sin(b); }
        for (j = 0; j < n; j++) { double *e = c[0][j], *f = c[0][(j + 1) % n]; N[0] += (e[1] - f[1]) * (e[2] + f[2]); N[1] += (e[2] - f[2]) * (e[0] + f[0]); N[2] += (e[0] - f[0]) * (e[1] + f[1]); }
        d = N[0] * c[0][0][0] + N[1] * c[0][0][1] + N[2] * c[0][0][2]; /* > 0: its front (left-handed axes) */
        if (d <= 0 && !(p->n & 128)) continue;
        for (j = k = 0; j < m; j++) { double *e = c[0][j], *f = c[0][(j + 1) % m]; int q;
            if (e[2] >= 1) memcpy(c[1][k++], e, 24);
            if ((e[2] >= 1) != (f[2] >= 1)) { double t = (1 - e[2]) / (f[2] - e[2]); for (q = 0; q < 3; q++) c[1][k][q] = e[q] + (f[q] - e[q]) * t; k++; } }
        if ((m = k) < 3) continue;
        for (j = 0; j < m; j++) { double *e = c[1][j]; e[0] = 64 + 128 * e[0] / e[2]; e[1] = 46 - 128 * e[1] / e[2]; }
        for (y = 0; y < HEIGHT; y++) { double l = 1e9, r = -1e9, cy = y + .5;
            for (j = 0; j < m; j++) { double *e = c[1][j], *f = c[1][(j + 1) % m], X; if ((e[1] <= cy) == (f[1] <= cy)) continue; X = e[0] + (f[0] - e[0]) * (cy - e[1]) / (f[1] - e[1]); if (X < l) l = X; if (X > r) r = X; }
            for (x = l < 0 ? 0 : (int) ceil(l - .5); x < WIDTH && x + .5 <= r; x++) { double Z = d / (N[0] * (x + .5 - 64) / 128 + N[1] * (46 - cy) / 128 + N[2]); if (Z > 0 && Z < z[y][x]) z[y][x] = Z, id[y][x] = i; } }
    }
    for (y = 0; y < HEIGHT; y++) for (x = 0; x < WIDTH; x++) { int t = id[y][x], c = pic[y * WIDTH + x]; if (c == 255 || (c >= 192 && c < 224)) continue; /* Mario */ total++;
        if (t < 0 ? c < 224 : (c & ~3) != (P[t].color & ~3)) { wrong++; bad++; if (t >= 0 && c >= 224) holes++; if (t >= 0 && !in[t]) { missing++; lost[gLevel][t]++; } } }
    if (getenv("HOLES")) { /* what should be there where the sky is */
        static int n[2176]; int lo; memset(n, 0, sizeof n);
        for (y = 0; y < HEIGHT; y++) for (x = 0; x < WIDTH; x++) { int t = id[y][x], c = pic[y * WIDTH + x]; if (t >= 0 && c >= 224) n[t]++; }
        for (k = 0; k < 4; k++) { for (i = lo = 0; i < 2176; i++) if (n[i] > n[lo]) lo = i; if (n[lo] < 100) break;
            { const struct Poly *p = &P[lo]; double e = (p->nx * (double) gView.x + p->ny * (double) gView.y + p->nz * (double) gView.z) / 65536 - p->d;
              fprintf(stderr, "hole %d: polygon %d (%s, %s) %d pixels, colour %d, n %x, before its plane %.1f, corners", frame, lo, in[lo] ? "in list" : "NOT in list", render_hidden(lo) ? "hidden" : "shown", n[lo], p->color, p->n, e * 4);
              for (j = 0; j < (p->n & 15) && j < 4; j++) { const s16 *v = (const s16 *) (V + p->v[j]); fprintf(stderr, " %d,%d,%d", v[0], v[1], v[2]); } fprintf(stderr, "\n"); }
            n[lo] = 0; } }
    frames++; if (bad > worst) worst = bad, worst_frame = frame;
}
void truth_report(void) {
    int l, i, k; printf("against a depth buffer, %ld pictures: %.2f%% of the pixels differ, %.3f%% are holes, %.3f%% of polygons not in the list; worst: frame %d, %ld pixels\n", frames, 100. * wrong / total, 100. * holes / total, 100. * missing / total, worst_frame, worst);
    for (k = 0; k < 6; k++) { int bl = 0, bi = 0; for (l = 0; l < ROM_LEVELS; l++) for (i = 0; i < 2176; i++) if (lost[l][i] > lost[bl][bi]) bl = l, bi = i; if (!lost[bl][bi]) break; printf("  level %d polygon %d: %ld pixels\n", bl, bi, lost[bl][bi]); lost[bl][bi] = 0; }
}
