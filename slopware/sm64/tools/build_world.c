/* On the PC: a level's picture, prepared for the SA-1. build_world OUTDIR LEVEL [CELL [CELLY]], LEVEL a number or name of tools/import_world.py's
 *
 * The triangles of the import (import_data.c, see sm64-gba) are joined to convex polygons. Then, for
 * every cell of positions the camera can take, the polygons that can be seen from there are found by
 * looking around from 27 points of the cell, and brought into an order in which each comes after all
 * that it hides. So the console neither looks for what is visible nor sorts it.
 *   LEVEL.verts  x, y, z, 0: words
 *   LEVEL.polys  32 bytes each, the last ones the plane's distance (Q14 >> 16, 1 less against the rounding), the middle corner, 2 x corners: number of corners (+128: seen from both sides), colour, normal (Q14),
 *                corners: 8 x the number of the vertex
 *   LEVEL.maps   20 bytes for each textured polygon: u's and v's change with x, y, z (2^21: a period for each unit),
 *                both at the origin (2^16: a period), 8 x the texture's number, the low half of the plane's distance
 *                (Q14). The last word of a polygon: 1 + where; 0: none
 *   LEVEL.tex    how many textures, how many of them with 32 x 32 texels, for each: which of textures.bin (2 bytes), its 16 colours
 *   LEVEL.cells  words: origin x, y, z, size's shift xz, y, cells in x, y, z; then per cell (y, z, x)
 *                its list, in units of 8 bytes
 *   LEVEL.rooms0 2 bytes for each polygon: the part of the area it belongs to (tools/objects.py; 0: always shown), its door
 *   Doors are looked through. LEVEL.marks' small flat pictures are too, and are polygons with 0 corners: colour: kind, normal: where, corner 0: the object's number
 *   LEVEL.raw    the lists; tools/lists.c makes LEVEL.pvs, .cells, .zones of it, and what is here smaller */
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world_data.c"

#define FAR 8000.0
static __thread double reach_ = FAR;       /* 15000 from the last picture's cells: all_of_it */
#define RES 64            /* pixels across a 90 degree view */
#define MAXV 4
#define MAXP 1024
#define DEPTH 32
typedef struct { int n, v[MAXV]; int color, flags, tex; double uv[2][4]; double nx, ny, nz, d; int room, group, mark, obj, at[3], w, h0, h1, lead, many, moves; } Poly;
#define THROUGH(p) ((p)->mark || (p)->group || (p)->moves)  /* moves: water that sinks: what is under it is wanted too. 2: only from above it */
#define SEEN_THROUGH(p, y) ((p)->mark || (p)->group || (p)->moves == 1 || ((p)->moves == 2 && (y) > V[(p)->v[0]][1]))
static Poly polys[8192];
static int npolys;
static double (*V)[3];
static int nverts;
static const struct ImpLevel *L;

static void plane(Poly *p) { /* Newell */
    int i; double x = 0, y = 0, z = 0, l;
    for (i = 0; i < p->n; i++) {
        double *a = V[p->v[i]], *b = V[p->v[(i + 1) % p->n]];
        x += (a[1] - b[1]) * (a[2] + b[2]); y += (a[2] - b[2]) * (a[0] + b[0]); z += (a[0] - b[0]) * (a[1] + b[1]);
    }
    l = sqrt(x * x + y * y + z * z);
    if (l < 1e-9) { p->nx = p->ny = p->nz = p->d = 0; return; }
    p->nx = x / l; p->ny = y / l; p->nz = z / l;
    p->d = -(p->nx * V[p->v[0]][0] + p->ny * V[p->v[0]][1] + p->nz * V[p->v[0]][2]);
}

/* the turn at b, relative: < 0 is concave */
static double turn(const Poly *p, int a, int b, int c) {
    double e[3], f[3], x, y, z; int k;
    for (k = 0; k < 3; k++) { e[k] = V[b][k] - V[a][k]; f[k] = V[c][k] - V[b][k]; }
    x = e[1] * f[2] - e[2] * f[1]; y = e[2] * f[0] - e[0] * f[2]; z = e[0] * f[1] - e[1] * f[0];
    return (x * p->nx + y * p->ny + z * p->nz) / (sqrt(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]) * sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]) + 1e-9);
}

static int try_merge(const Poly *a, const Poly *b, Poly *out) {
    int i, j, k, m, r[64];
    if (a->room != b->room || a->group != b->group) return 0;
    if (a->flags != b->flags || a->tex != b->tex || (a->tex < 0 && a->color != b->color)) return 0;
    if (a->nx * b->nx + a->ny * b->ny + a->nz * b->nz < 0.99995) return 0;
    for (i = 0; i < b->n; i++) {
        double *q = V[b->v[i]];
        if (fabs(a->nx * q[0] + a->ny * q[1] + a->nz * q[2] + a->d) > 2) return 0;
        if (a->tex >= 0) for (k = 0; k < 2; k++) { /* the texture goes on */
            double d = a->uv[k][3] - b->uv[k][3]; for (j = 0; j < 3; j++) d += (a->uv[k][j] - b->uv[k][j]) * q[j];
            if (fabs(d - floor(d + .5)) > .04) return 0;
        }
    }
    if (a->tex >= 0) for (k = 0; k < 2; k++) for (j = 0; j < 3; j++) if (fabs(a->uv[k][j] - b->uv[k][j]) > 2e-4) return 0;
    for (i = 0; i < a->n; i++) for (j = 0; j < b->n; j++) {
        int a0 = a->v[i], a1 = a->v[(i + 1) % a->n];
        if (b->v[j] != a1 || b->v[(j + 1) % b->n] != a0) continue;
        m = 0;
        for (k = 1; k <= a->n; k++) r[m++] = a->v[(i + k) % a->n];      /* a1 .. a0 */
        for (k = 2; k < b->n; k++) r[m++] = b->v[(j + k) % b->n];       /* after a0, up to before a1 */
        for (k = 0; k < m && m > 3; k++) { /* corners on a straight line go */
            double t = turn(a, r[(k + m - 1) % m], r[k], r[(k + 1) % m]);
            if (t < -0.002) return 0;
            if (t < 0.002) { memmove(r + k, r + k + 1, (m - k - 1) * sizeof(int)); m--; k = -1; }
        }
        if (m < 3 || m > MAXV) return 0;
        for (k = 0; k < m; k++) if (turn(a, r[(k + m - 1) % m], r[k], r[(k + 1) % m]) < 0) return 0;
        if (a->tex >= 0 && a->ny > .999) { /* a sheet of water or lava far larger than what has its texture would have none */
            int wide = 0;
            for (j = 0; j < 3; j += 2) { double lo = 1e9, hi = -1e9; for (k = 0; k < m; k++) { double q = V[r[k]][j]; if (q < lo) lo = q; if (q > hi) hi = q; } wide += hi - lo > 2600; }
            if (wide == 2) return 0;
        }
        *out = *a; out->n = m; memcpy(out->v, r, m * sizeof(int)); plane(out);
        return 1;
    }
    return 0;
}

/* ---------- cutting at the water ---------- */
/* What goes through a water surface is in front of it and behind it: no order is right. So it is cut there; and from above the water nothing is left of what is below. */
static int corner(double x, double y, double z) {
    int i; x = floor(x + .5); y = floor(y + .5); z = floor(z + .5);
    for (i = 0; i < nverts; i++) if (V[i][0] == x && V[i][1] == y && V[i][2] == z) return i;
    V = realloc(V, sizeof(double) * 3 * (nverts + 1)); V[nverts][0] = x; V[nverts][1] = y; V[nverts][2] = z;
    return nverts++;
}
static int sheet(const Poly *p) { return !THROUGH(p) && p->flags & IMP_FLAG_DOUBLE && fabs(p->ny) > .9999; }
static int touches(const Poly *w, const double *a, const double *b) { /* the line a b, from above */
    double t0 = 0, t1 = 1; int i;
    for (i = 0; i < w->n; i++) {
        double *p = V[w->v[i]], *q = V[w->v[(i + 1) % w->n]], ex = q[0] - p[0], ez = q[2] - p[2], l = sqrt(ex * ex + ez * ez) * (w->ny > 0 ? 1 : -1), A, B;
        A = (ez * (a[0] - p[0]) - ex * (a[2] - p[2])) / l + 1; B = (ez * (b[0] - p[0]) - ex * (b[2] - p[2])) / l + 1; /* inside: positive */
        if (A < 0 && B < 0) return 0;
        if (A < 0) { double t = A / (A - B); if (t > t0) t0 = t; } else if (B < 0) { double t = A / (A - B); if (t < t1) t1 = t; }
    }
    return t0 <= t1;
}
/* corners so near each other that nobody sees it are one, if no polygon has both: a level that has too many */
static int weld(int by) {
    int i, j, k, m, n = 0;
    for (i = 0; i < nverts; i++) for (j = 0; j < i; j++) {
        int both = 0, used = 0;
        if (fabs(V[i][0] - V[j][0]) > by || fabs(V[i][1] - V[j][1]) > by || fabs(V[i][2] - V[j][2]) > by) continue;
        for (m = 0; m < npolys && !both; m++) { int a = 0, b = 0; if (polys[m].mark) continue; for (k = 0; k < polys[m].n; k++) { a |= polys[m].v[k] == i; b |= polys[m].v[k] == j; } both = a && b; used |= a; if (a && sheet(&polys[m])) both = 1; }
        if (both || !used) continue;
        for (m = 0; m < npolys; m++) if (!polys[m].mark) for (k = 0; k < polys[m].n; k++) if (polys[m].v[k] == i) polys[m].v[k] = j;
        n++; break;
    }
    return n;
}
static int cut_at_water(double level) {   /* the largest; the others as all else: cut_pairs */
    int i, j, k, m, cuts = 0, n0 = npolys, near = getenv("CUT_WATER") ? atoi(getenv("CUT_WATER")) : 4;        /* what goes less over or under it is not cut */
    for (j = 0; j < n0; j++) if (sheet(&polys[j]) && V[polys[j].v[0]][1] == level) for (i = 0; i < npolys; i++) {
        Poly *p = &polys[i], part; const Poly *w = &polys[j]; double h = V[w->v[0]][1], lo = 1e9, hi = -1e9, x[2][3]; int up[8], down[8], nu = 0, nd = 0, nx_ = 0, *list, n;
        if (i == j || p->mark || sheet(p) || fabs(p->ny) > .9999) continue;
        for (k = 0; k < p->n; k++) { double y = V[p->v[k]][1]; if (y < lo) lo = y; if (y > hi) hi = y; }
        if (lo > h - near || hi < h + near) continue;
        for (k = 0; k < p->n; k++) {
            int a = p->v[k], b = p->v[(k + 1) % p->n]; double ya = V[a][1] - h, yb = V[b][1] - h;
            if (ya >= 0) up[nu++] = a;
            if (ya <= 0) down[nd++] = a;
            if (ya == 0) { if (nx_ < 2) memcpy(x[nx_++], V[a], 24); }
            else if (ya * yb < 0) { /* from the upper corner, so that neighbours agree */
                int s = ya > 0 ? a : b, e = ya > 0 ? b : a; double t = (V[s][1] - h) / (V[s][1] - V[e][1]), q[3] = { V[s][0] + (V[e][0] - V[s][0]) * t, h, V[s][2] + (V[e][2] - V[s][2]) * t };
                if (nx_ < 2) memcpy(x[nx_++], q, 24);
                up[nu++] = down[nd++] = -1 - (nx_ - 1);
            }
        }
        if (nx_ < 2 || nu < 3 || nd < 3 || !touches(w, x[0], x[1])) continue;
        for (k = 0; k < 2; k++) { int c = corner(x[k][0], x[k][1], x[k][2]); for (m = 0; m < nu; m++) if (up[m] == -1 - k) up[m] = c; for (m = 0; m < nd; m++) if (down[m] == -1 - k) down[m] = c; }
        part = polys[i]; cuts++;
        for (m = 0; m < 2; m++) { /* the plane stays the old one: the corners are rounded */
            int first = 1; list = m ? down : up; n = m ? nd : nu;
            for (k = 0; k < n && n > 1; k++) if (list[k] == list[(k + 1) % n]) { memmove(list + k, list + k + 1, (n - k - 1) * sizeof(int)); n--; k--; }
            while (n >= 3) {
                Poly q = part; int c = n > 4 ? 4 : n;
                q.n = c; memcpy(q.v, list, c * sizeof(int));
                if (first && !m) polys[i] = q; else polys[npolys++] = q;
                first = 0; if (n <= 4) break;
                memmove(list + 1, list + 3, (n - 3) * sizeof(int)); n -= 2;
            }
        }
    }
    return cuts;
}

/* ---------- looking around ---------- */
typedef struct { float z; int p; } Hit;
typedef struct { int n; Hit h[DEPTH]; } Pixel;
static const double face_axes[5][3][3] = { /* right, up, forward; none looks up */
    { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, { { 0, 0, -1 }, { 0, 1, 0 }, { 1, 0, 0 } },
    { { -1, 0, 0 }, { 0, 1, 0 }, { 0, 0, -1 } }, { { 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 } },
    { { 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 } } };
static unsigned char sector[5][RES][RES];
static double raylen[RES][RES], coins_far = 2600, coins_near = 400; /* a coin is seen so far away; those so near each other are one entry */

static void sectors(void) {
    int f, x, y, s, k, a;
    for (f = 0; f < 5; f++) for (y = 0; y < RES; y++) for (x = 0; x < RES; x++) {
        double u = (x + .5) * 2 / RES - 1, v = 1 - (y + .5) * 2 / RES, d[3];
        for (k = 0; k < 3; k++) d[k] = face_axes[f][0][k] * u + face_axes[f][1][k] * v + face_axes[f][2][k];
        raylen[y][x] = sqrt(1 + u * u + v * v);
        sector[f][y][x] = 0;
        for (s = 0; s < 6; s++) for (a = -30; a <= 30 && !(sector[f][y][x] >> s & 1); a += 5) for (k = 0; k <= 50; k += 5) {
            /* the camera looks along -(sin, cos) of its yaw, k degrees down: game/camera.c */
            double yaw = (s * 60 + 30 + a) * M_PI / 180, p = k * M_PI / 180;
            double X = d[0] * cos(yaw) - d[2] * sin(yaw), zf = -(d[0] * sin(yaw) + d[2] * cos(yaw));
            double z = zf * cos(p) - d[1] * sin(p), Y = zf * sin(p) + d[1] * cos(p);
            if (z > 0 && fabs(X) < .64 * z && fabs(Y) < .47 * z) { sector[f][y][x] |= 1 << s; break; }
        }
    }
}

static void look(const double *eye, int f, Pixel *px) {
    int i, j, k, x, y;
    for (i = 0; i < RES * RES; i++) px[i].n = 0;
    for (i = 0; i < npolys; i++) {
        Poly *p = &polys[i];
        double quad[4][3]; Poly facing;
        if (p->mark) { /* upright, turned to the eye; never less than a pixel and a half */
            double X = eye[0] - p->at[0], Z = eye[2] - p->at[2], D = sqrt(X * X + Z * Z), w = p->w, h0 = p->at[1] + p->h0, h1 = p->at[1] + p->h1, least;
            if (D < 1 || D > (p->mark == 5 ? 7000 : p->mark == 4 ? 6000 : coins_far)) continue;
            least = sqrt(D * D + (eye[1] - p->at[1]) * (eye[1] - p->at[1])) * 1.5 / RES;
            if (w < least) w = least;
            if (h1 - h0 < 2 * least) { double m = (h0 + h1) / 2; h0 = m - least; h1 = m + least; }
            X /= D; Z /= D;
            for (k = 0; k < 4; k++) { double s = k == 0 || k == 3 ? -w : w; quad[k][0] = p->at[0] + Z * s; quad[k][1] = k < 2 ? h0 : h1; quad[k][2] = p->at[2] - X * s; }
            facing = *p; p = &facing; p->nx = X; p->ny = 0; p->nz = Z; p->d = -(X * p->at[0] + Z * p->at[2]); p->n = 4;
        }
        double side = p->nx * eye[0] + p->ny * eye[1] + p->nz * eye[2] + p->d, c[2][24][3], n[3], y0 = 1e9, y1 = -1e9;
        int m = p->n, cur = 0, e;
        if (side <= 0.01 && !((p->flags & IMP_FLAG_DOUBLE) && side < -0.01)) continue;
        for (j = 0; j < m; j++) for (k = 0; k < 3; k++) {
            const double *a = face_axes[f][k], *q = p->mark ? quad[j] : V[p->v[j]];
            c[0][j][k] = (q[0] - eye[0]) * a[0] + (q[1] - eye[1]) * a[1] + (q[2] - eye[2]) * a[2];
        }
        {   /* all outside of one side: most are; all inside: nothing to cut */
            int all = 31, any = 0;
            for (j = 0; j < m; j++) { double *q = c[0][j]; int o = (q[2] < 1) | (q[2] < q[0]) << 1 | (q[2] < -q[0]) << 2 | (q[2] < q[1]) << 3 | (q[2] < -q[1]) << 4; all &= o; any |= o; }
            if (all) continue;
            if (!any) goto inside;
        }
        for (e = 0; e < 5 && m >= 3; e++) { /* z > 1, |x| < z, |y| < z */
            int o = 0;
#define DIST(q) (e == 0 ? (q)[2] - 1 : e == 1 ? (q)[2] - (q)[0] : e == 2 ? (q)[2] + (q)[0] : e == 3 ? (q)[2] - (q)[1] : (q)[2] + (q)[1])
            for (j = 0; j < m; j++) {
                double *a = c[cur][j], *b = c[cur][(j + 1) % m], da = DIST(a), db = DIST(b);
                if (da >= 0) memcpy(c[!cur][o++], a, 24);
                if ((da >= 0) != (db >= 0)) { double t = da / (da - db); for (k = 0; k < 3; k++) c[!cur][o][k] = a[k] + (b[k] - a[k]) * t; o++; }
            }
            m = o; cur = !cur;
        }
        if (m < 3) continue;
inside:
        for (j = 0; j < m; j++) {
            double *a = c[cur][j], z = a[2];
            a[0] = (a[0] / z + 1) * RES / 2; a[1] = (1 - a[1] / z) * RES / 2;
            if (a[1] < y0) y0 = a[1];
            if (a[1] > y1) y1 = a[1];
        }
        for (k = 0; k < 3; k++) n[k] = p->nx * face_axes[f][k][0] + p->ny * face_axes[f][k][1] + p->nz * face_axes[f][k][2];
        for (y = (int) ceil(y0 - .5); y + .5 <= y1 && y < RES; y++) {
            double xl = 1e9, xr = -1e9, cy = y + .5;
            if (y < 0) continue;
            for (j = 0; j < m; j++) {
                double *a = c[cur][j], *b = c[cur][(j + 1) % m], t, X;
                if ((a[1] <= cy) == (b[1] <= cy)) continue;
                t = (cy - a[1]) / (b[1] - a[1]); X = a[0] + (b[0] - a[0]) * t;
                if (X < xl) xl = X;
                if (X > xr) xr = X;
            }
            for (x = (int) ceil(xl - .5); x + .5 <= xr && x < RES; x++) {
                double u = (x + .5) * 2 / RES - 1, v = 1 - (y + .5) * 2 / RES, z;
                Pixel *q; Hit h;
                if (x < 0) continue;
                z = -side / (n[0] * u + n[1] * v + n[2]) * raylen[y][x]; /* along the ray */
                if (!(z > 0) || z > reach_) continue;
                if (p->flags & IMP_FLAG_DECAL) z -= 12;
                q = &px[y * RES + x]; h.z = z; h.p = p->mark ? p->lead : i;
                if (q->n == DEPTH) { if (z >= q->h[DEPTH - 1].z) continue; q->n--; }
                for (j = q->n++; j > 0 && q->h[j - 1].z > z; j--) q->h[j] = q->h[j - 1];
                q->h[j] = h;
            }
        }
    }
}

/* what is right below a point: +1 a floor, -1 the back of something (inside), 0 nothing; *y: where */
static int below(const double *e, double *y) {
    int i, j, r = 0; double best = -1e9;
    for (i = 0; i < npolys; i++) {
        Poly *p = &polys[i]; int in = 1; double h;
        if (fabs(p->ny) < 0.01 || (p->flags & (IMP_FLAG_DOUBLE | IMP_FLAG_DECAL)) || THROUGH(p)) continue;
        for (j = 0; j < p->n && in; j++) {
            double *a = V[p->v[j]], *b = V[p->v[(j + 1) % p->n]];
            if (((a[2] - e[2]) * (b[0] - a[0]) - (a[0] - e[0]) * (b[2] - a[2])) * p->ny < 0) in = 0;
        }
        if (!in) continue;
        h = -(p->nx * e[0] + p->nz * e[2] + p->d) / p->ny;
        if (h <= e[1] && h > best) { best = h; r = p->ny > 0 ? 1 : -1; }
    }
    *y = best;
    return r;
}

/* ---------- cells ---------- */
static double lod_from = 1e9, lod_size; static int least_hole;
static int few = 1, extra = 8, all_extra = 40;          /* so few pixels, from all 27 points, do not count against the common order, unless they are half of the nearer one, or a quarter and that is little (signs) */
static int near_hits = 2, far_hits = 4; /* seen by so many pixels, from all 27 points together */
static int S = 10, SY = 9, nx, ny, nz, ox, oy, oz;
static unsigned **lists; /* polygon + 65536 << each sixth s of the horizon that it can be seen in */
static int *lens;
static int *wanted;
static int next_cell, ncells; static char *all_of_it;       /* cells from which nothing small is left out */
static double sumlen, sumsector; static int made, cycles, longest, longest_sector;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

/* what a cell sees, and what is to be drawn before what there; put into an order when all cells are known, so that
 * neighbours' lists are alike (tools/lists.c stores the differences) */
struct Edge { unsigned short a, b; int w; };
static struct Cell { int nv, ne, few; int *back, *mask, *hits; double *farz; struct Edge *e; } *cells;
static int rank[4096];

static void whole_order(void) {
    int i, j, c, n; double *w = calloc((size_t) npolys * npolys, sizeof(double)), *need = calloc(npolys, sizeof(double)), *z = calloc(npolys, sizeof(double)), *m = calloc(npolys, sizeof(double)); char *done = calloc(npolys, 1);
    for (c = 0; c < ncells; c++) {
        struct Cell *l = &cells[c];
        for (i = 0; i < l->nv; i++) { z[l->back[i]] += l->farz[i]; m[l->back[i]]++; }
        for (i = 0; i < l->ne; i++) w[(size_t) l->back[l->e[i].a] * npolys + l->back[l->e[i].b]] += 1;
    }
    for (i = 0; i < npolys; i++) if (m[i]) z[i] /= m[i];
    for (i = 0; i < npolys; i++) for (j = 0; j < i; j++) {
        double *p = &w[(size_t) i * npolys + j], *q = &w[(size_t) j * npolys + i], d = *p < *q ? *p : *q;
        *p -= d; *q -= d; need[j] += *p; need[i] += *q;
    }
    for (n = 0; n < npolys; n++) {
        int best = -1;
        for (i = 0; i < npolys; i++) if (!done[i] && (best < 0 || need[i] < need[best] || (need[i] == need[best] && z[i] > z[best]))) best = i;
        done[best] = 1; rank[best] = n;
        for (j = 0; j < npolys; j++) need[j] -= w[(size_t) best * npolys + j];
    }
    free(w); free(need); free(z); free(m); free(done);
}

static int little(int i) {  /* at most 130 units across */
    Poly *p = &polys[i]; int j, k;
    if (p->mark) return 0;
    for (k = 0; k < 3; k++) for (j = 1; j < p->n; j++) if (fabs(V[p->v[j]][k] - V[p->v[0]][k]) > 130) return 0;
    return 1;
}

static int *clash;          /* npolys x npolys: pixels, of all cells, that are wrong whatever the order (or are, in a ring of three and more) */
static int rounds = 2, most_cuts = 60, least_clash = 200, borrow = 0; static double ratio = 20;      /* so many pixels put right for each cell that has the polygon in its list, and more to draw */

/* The pairs that cost most: one is cut along the plane of the other. Then from each side of that plane there is one right order. */
static int cut_pairs(void) {
    int n0 = npolys, cuts = 0, i, j, k, m, t, corners = -nverts; static char was[8192]; int *seen = calloc(npolys, 4); char *used = calloc(nverts, 1); memset(was, 0, sizeof was);
    for (i = 0; i < ncells; i++) if (lists[i]) for (j = 0; j < lens[i]; j++) seen[lists[i][j] & 0xFFFF]++;
    for (i = 0; i < npolys; i++) if (polys[i].mark) corners++; else if (seen[i]) for (k = 0; k < polys[i].n; k++) if (!used[polys[i].v[k]]) used[polys[i].v[k]] = 1, corners++;
    for (t = 0; t < most_cuts && corners + nverts < (getenv("CUT_CORNERS") ? atoi(getenv("CUT_CORNERS")) : 2260); t++) { /* the renderer has room for 2336 */
        double best = ratio; int a = -1, b = -1, way, pick = -1, sides = 99, X = 0; double pd[4], gain; Poly *p, *w;
        for (i = 0; i < n0; i++) if (!was[i]) for (j = 0; j < i; j++) if (!was[j]) { int c = clash[i * n0 + j] + clash[j * n0 + i]; double q; if (c < least_clash) continue; q = (double) c / ((seen[i] < seen[j] ? seen[i] : seen[j]) + 5); if (q > best) best = q, a = i, b = j; }
        if (a < 0) break;
        gain = clash[a * n0 + b] + clash[b * n0 + a]; clash[a * n0 + b] = clash[b * n0 + a] = 0;
        if (polys[a].mark || polys[b].mark) continue;
        for (way = 0; way < 2; way++) {
            double lo = 1e9, hi = -1e9; int up = 0, down = 0, on = 0, cost; p = &polys[way ? b : a]; w = &polys[way ? a : b];
            for (k = 0; k < p->n; k++) { double *q = V[p->v[k]], d = w->nx * q[0] + w->ny * q[1] + w->nz * q[2] + w->d; if (d < lo) lo = d; if (d > hi) hi = d; if (fabs(d) < 2) on++; else if (d > 0) up++; else down++; }
            if (lo > -10 || hi < 10) continue;
            cost = (up + 2 > 4) + (down + 2 > 4) + (p->group ? 9 : 0) + (p->n == 4 && sheet(p) ? 1 : 0);
            if (cost < 9 && gain / (seen[way ? b : a] + 5) < ratio * (1 + .5 * cost)) continue;
            if (cost < sides || (cost == sides && seen[b] < seen[a])) sides = cost, pick = way;
        }
        if (pick < 0 || sides >= 9) continue;
        {
            int up[8], down[8], nu = 0, nd = 0, *list, n, id = pick ? b : a; Poly part; p = &polys[id]; w = &polys[pick ? a : b]; part = *p;
            for (k = 0; k < p->n; k++) { double *q = V[p->v[k]]; pd[k] = w->nx * q[0] + w->ny * q[1] + w->nz * q[2] + w->d; if (fabs(pd[k]) < 2) pd[k] = 0; }
            for (k = 0; k < part.n; k++) {
                int e = part.v[k], f = part.v[(k + 1) % part.n], c; double da = pd[k], db = pd[(k + 1) % part.n];
                if (da >= 0) up[nu++] = e;
                if (da <= 0) down[nd++] = e;
                if (da * db < 0) { int s = da > 0 ? e : f, g = da > 0 ? f : e; double u = da > 0 ? da / (da - db) : db / (db - da); c = corner(V[s][0] + (V[g][0] - V[s][0]) * u, V[s][1] + (V[g][1] - V[s][1]) * u, V[s][2] + (V[g][2] - V[s][2]) * u); up[nu++] = down[nd++] = c; }
            }
            if (nu < 3 || nd < 3) continue;
            was[id] = 1; cuts++;
            for (m = 0; m < 2; m++) {
                int first = 1; list = m ? down : up; n = m ? nd : nu;
                for (k = 0; k < n && n > 1; k++) if (list[k] == list[(k + 1) % n]) { memmove(list + k, list + k + 1, (n - k - 1) * sizeof(int)); n--; k--; }
                while (n >= 3) {
                    Poly q = part; int c = n > 4 ? 4 : n;
                    q.n = c; memcpy(q.v, list, c * sizeof(int));
                    if (first && !m) polys[id] = q; else polys[npolys++] = q;
                    first = 0; if (n <= 4) break;
                    memmove(list + 1, list + 3, (n - 3) * sizeof(int)); n -= 2;
                }
            }
        }
    }
    free(seen); free(used);
    return cuts;
}

/* what a cell has not seen of two that it draws, a neighbour may have */
struct Weak { int key, w; };
static int bykey(const void *a, const void *b) { return ((struct Weak *) a)->key - ((struct Weak *) b)->key; }
static void ask_neighbours(void) {
    int c, i, j, k, m, x, y, z; int *id = malloc(npolys * 4); struct Edge **add = calloc(ncells, sizeof(*add)); int *nadd = calloc(ncells, 4); struct Weak *w = malloc(sizeof(*w) << 20);
    for (c = 0; c < ncells; c++) if (wanted[c]) {
        struct Cell *l = &cells[c]; int n = 0; char *known = calloc(l->nv * l->nv + 1, 1);
        for (i = 0; i < npolys; i++) id[i] = -1;
        for (i = 0; i < l->nv; i++) id[l->back[i]] = i;
        for (i = 0; i < l->ne; i++) known[l->e[i].a * l->nv + l->e[i].b] = known[l->e[i].b * l->nv + l->e[i].a] = 1;
        for (y = -1; y < 2; y++) for (z = -1; z < 2; z++) for (x = -1; x < 2; x++) {
            int X = c % nx + x, Z = c / nx % nz + z, Y = c / nx / nz + y; struct Cell *o;
            if (X < 0 || Y < 0 || Z < 0 || X >= nx || Y >= ny || Z >= nz) continue;
            o = &cells[(Y * nz + Z) * nx + X]; if (o == l) continue;
            for (i = 0; i < o->ne; i++) { int a = id[o->back[o->e[i].a]], b = id[o->back[o->e[i].b]]; if (a < 0 || b < 0 || known[a * l->nv + b] || n == 1 << 20) continue; w[n].key = a < b ? a * l->nv + b : b * l->nv + a; w[n++].w = a < b ? o->e[i].w : -o->e[i].w; }
        }
        qsort(w, n, sizeof *w, bykey); add[c] = malloc((n + 1) * sizeof(struct Edge));
        for (i = 0; i < n; i = j) { long s = 0; for (j = i; j < n && w[j].key == w[i].key; j++) s += w[j].w; k = w[i].key / l->nv; m = w[i].key % l->nv; if (s) add[c][nadd[c]++] = s > 0 ? (struct Edge) { k, m, 1 } : (struct Edge) { m, k, 1 }; }
        free(known);
    }
    for (c = 0; c < ncells; c++) if (nadd[c]) { struct Cell *l = &cells[c]; l->e = realloc(l->e, (l->ne + nadd[c]) * sizeof(struct Edge)); memcpy(l->e + l->ne, add[c], nadd[c] * sizeof(struct Edge)); l->ne += nadd[c]; }
    for (c = 0; c < ncells; c++) free(add[c]);
    free(add); free(nadd); free(id); free(w);
}

static void order_cell(int c) { /* draw first what nothing needs to be drawn before */
    struct Cell *l = &cells[c]; int nv = l->nv, i, j, n = 0, left = nv, sec[6] = { 0 };
    long *need = calloc(nv + 1, sizeof(long)); char *done = calloc(nv + 1, 1);
    unsigned *out = malloc((nv + 1) * 4);
    for (i = j = 0; i < l->ne; i++) if (l->e[i].w >= l->few || (l->e[i].w * 2 >= l->hits[l->e[i].b] && l->e[i].w >= l->few / 3) || (l->e[i].w * 4 >= l->hits[l->e[i].b] && little(l->back[l->e[i].b])) || rank[l->back[l->e[i].a]] < rank[l->back[l->e[i].b]]) l->e[j++] = l->e[i];
    l->ne = j;
    for (i = 0; i < l->ne; i++) need[l->e[i].b] += l->e[i].w;
    while (left--) {
        int best = -1;
        for (i = 0; i < nv; i++) if (!done[i] && (best < 0 || need[i] < need[best] || (need[i] == need[best] && rank[l->back[i]] < rank[l->back[best]]))) best = i;
        if (need[best]) cycles++;
        done[best] = 1;
        if (need[best]) for (i = 0; i < l->ne; i++) if (l->e[i].b == best && !done[l->e[i].a]) clash[l->back[best] * npolys + l->back[l->e[i].a]] += l->e[i].w;
        for (i = 0; i < l->ne; i++) if (l->e[i].a == best) need[l->e[i].b] -= l->e[i].w;
        out[n++] = l->back[best] | l->mask[best] << 16;
        for (j = 0; j < 6; j++) sec[j] += l->mask[best] >> j & 1;
    }
    lists[c] = out; lens[c] = n; free(need); free(done);
    made++; sumlen += n; if (n > longest) longest = n;
    for (j = 0; j < 6; j++) { sumsector += sec[j] / 6.; if (sec[j] > longest_sector) longest_sector = sec[j]; }
}

static int gate(const Poly *p) { /* the arch round the castle's door: the sky was seen in its corners */
    int k; if (p->mark || strcmp(L->name, "castle_grounds")) return 0;
    for (k = 0; k < p->n; k++) { const double *v = V[p->v[k]]; if (fabs(v[0]) > 1000 || v[1] < 400 || v[1] > 1800 || v[2] > 400 || v[2] < -3300) return 0; }
    return 1;
}
static void one_cell(int c, Pixel *px, int *behind) {
    int cx = c % nx, cz = c / nx % nz, cy = c / nx / nz, i, j, k, f, q, points = 0, nv = 0, n = 0;
    static __thread int hits[4096], mask[4096], id[4096], back[4096];
    static __thread double farz[4096], nearz[4096];
    static __thread int most[4096], seen[4096], stamp[4096], view; static __thread char drop[4096]; static __thread double eye[256]; double from[36][3]; int places = 0, i_;
    reach_ = all_of_it[c] ? 15000 : FAR;
    memset(hits, 0, sizeof hits); memset(mask, 0, sizeof mask); memset(farz, 0, sizeof farz); memset(most, 0, sizeof most); memset(drop, 0, sizeof drop);
    for (i = 0; i < npolys; i++) nearz[i] = 1e9;
    for (k = 0; k < 3; k++) for (j = 0; j < 3; j++) for (i = 0; i < 3; i++) {
        double e[3] = { ox + ((cx * 2 + i) << S >> 1) + (i == 1 ? 7.3 : i ? -1.3 : 1.7), oy + ((cy * 2 + k) << SY >> 1) + (k == 1 ? 5.1 : k ? -1.1 : 1.3), oz + ((cz * 2 + j) << S >> 1) + (j == 1 ? 6.7 : j ? -1.9 : 2.1) }, y;
        if (below(e, &y) < 0) continue;
        for (i_ = 0; i_ < 3; i_++) from[places][i_] = e[i_];
        places++;
    }
    if (places < 4) {       /* most of it is in the ground: where in it is there air? Up to 8 of 10 x 10 x 10 points, as far apart as they are found */
        static __thread double air[1000][3]; int airs = 0;
        for (k = 0; k < 1000; k++) {
            double e[3] = { ox + (cx + (k % 10 + .5) / 10) * (1 << S) + .3, oy + (cy + (k / 100 + .5) / 10) * (1 << SY) + .7, oz + (cz + (k / 10 % 10 + .5) / 10) * (1 << S) - .4 }, y;
            if (below(e, &y) > 0 && e[1] - y > 40 && e[1] - y < 1200) { for (j = 0; j < 3; j++) air[airs][j] = e[j]; airs++; }
        }
        for (k = 0; k < 8 && k < airs; k++) for (j = 0; j < 3; j++) from[places + k][j] = air[(airs < 8 ? k : k * (airs - 1) / 7)][j];
        places += airs < 8 ? airs : 8;
        if (!places) { wanted[c] = 0; return; }     /* nobody can be here: as next door */
    }
    for (k = 0; k < places; k++) {
        const double *e = from[k];
        for (f = 0; f < 5; f++) {
            Pixel *p = px + points++ * RES * RES;
            eye[points - 1] = e[1]; look(e, f, p);
            view++;
            for (q = 0; q < RES * RES; q++) for (int s = 0; s < p[q].n && (!s || SEEN_THROUGH(&polys[p[q].h[s - 1].p], e[1])); s++) {
                int a = p[q].h[s].p; double d = p[q].h[s].z;
                if (stamp[a] != view) { stamp[a] = view; seen[a] = 0; }
                if (++seen[a] > most[a]) most[a] = seen[a];
                if (d < nearz[a]) nearz[a] = d;
            }
        }
    }
    /* far and small from everywhere here: left out, and what is behind it is seen instead */
    for (i = 0; i < npolys; i++) drop[i] = !all_of_it[c] && !gate(&polys[i]) && !polys[i].mark && most[i] && nearz[i] > lod_from && most[i] < lod_size * nearz[i] / 1000;
    /* but not where the sky, or what is much farther, would be seen in its place: a hole of so many pixels in one view (each is about 20 of the screen's). Twice: what is kept covers others' */
    if (least_hole) for (int t = 0; t < 2; t++) {
        static __thread int hole[4096]; int more = 0;
        for (f = 0; f < points; f++) {
            memset(hole, 0, sizeof hole);
            for (q = 0; q < RES * RES; q++) {
                Pixel *p = &px[f * RES * RES + q]; int a;
                if (!p->n || !drop[a = p->h[0].p]) continue;
                for (i = 1; i < p->n && (drop[p->h[i].p] || polys[p->h[i].p].mark); i++) {}
                if (i == p->n || p->h[i].z > p->h[0].z * 1.25 + 300) if (++hole[a] == least_hole) hole[a] = 1 << 20;
            }
            for (i = 0; i < npolys; i++) if (hole[i] >= 1 << 20) { drop[i] = 0; more++; }
        }
        if (!more) break;
    }
    for (f = 0; f < points; f++) for (q = 0; q < RES * RES; q++) {
        Pixel *p = &px[f * RES * RES + q]; int o = 0;
        for (i = 0; i < p->n; i++) if (!drop[p->h[i].p]) p->h[o++] = p->h[i];
        p->n = o;
        for (i = 0; i < o && (!i || SEEN_THROUGH(&polys[p->h[i - 1].p], eye[f])); i++) {
            int a = p->h[i].p;
            hits[a]++; mask[a] |= sector[f % 5][q / RES][q % RES]; if (p->h[i].z > farz[a]) farz[a] = p->h[i].z;
        }
    }
    for (i = 0; i < npolys; i++) { id[i] = -1; if (mask[i] && hits[i] >= (polys[i].mark ? polys[i].mark < 4 ? 3 : 1 : farz[i] > 3000 ? far_hits : near_hits)) { id[i] = nv; back[nv++] = i; } }
    for (k = 8; k < extra; k++) { /* and more, spread evenly */
        double r[3], e[3], y; for (i = 0; i < 3; i++) { r[i] = (k - 7) * (i ? i > 1 ? .5497004779 : .6710436067 : .8191725134); r[i] -= floor(r[i]); }
        e[0] = ox + (cx + r[0]) * (1 << S); e[1] = oy + (cy + r[1]) * (1 << SY); e[2] = oz + (cz + r[2]) * (1 << S);
        if (below(e, &y) < 0) continue;
        for (f = 0; f < 5; f++) look(e, f, px + points++ * RES * RES);
    }
    if (extra) for (k = 0; k < 8; k++) { /* from between those points: only for the order */
        double e[3] = { ox + ((cx * 4 + (k & 1 ? 3 : 1)) << S >> 2) + 3.3, oy + ((cy * 4 + (k & 2 ? 3 : 1)) << SY >> 2) + 2.1, oz + ((cz * 4 + (k & 4 ? 3 : 1)) << S >> 2) - 2.7 }, y;
        if (below(e, &y) < 0) continue;
        for (f = 0; f < 5; f++) look(e, f, px + points++ * RES * RES);
    }
    memset(behind, 0, sizeof(int) * nv * nv);
    for (q = 0; q < points * RES * RES; q++) {
        int last = -1;
        for (i = 0; i < px[q].n; i++) {
            int a = id[px[q].h[i].p];
            if (a < 0 || a == last) continue;
            if (last >= 0) behind[a * nv + last]++;   /* a is to be drawn before last */
            last = a;
        }
    }
    {
        struct Cell *l = &cells[c]; int ne = 0;
        for (i = 0; i < nv; i++) for (j = 0; j < i; j++) ne += behind[i * nv + j] || behind[j * nv + i];
        l->e = malloc((ne + 1) * sizeof(struct Edge)); l->back = malloc((nv + 1) * sizeof(int)); l->mask = malloc((nv + 1) * sizeof(int)); l->hits = malloc((nv + 1) * sizeof(int)); l->farz = malloc((nv + 1) * sizeof(double));
        for (i = 0; i < nv; i++) { l->back[i] = back[i]; l->mask[i] = mask[back[i]]; l->hits[i] = hits[back[i]]; l->farz[i] = farz[back[i]]; }
        for (i = 0; i < nv; i++) for (j = 0; j < i; j++) {
            int w = behind[i * nv + j], b = behind[j * nv + i];
            if (!w && !b) continue;
            if (w && b) __sync_fetch_and_add(&clash[back[i] * npolys + back[j]], w < b ? w : b);
            l->e[l->ne++] = b >= w ? (struct Edge) { j, i, b } : (struct Edge) { i, j, w };
        }
        l->nv = nv; l->few = few * points / 135 + 1;     /* fewer points in the open, fewer pixels */
    }
}

static void *work(void *u) {
    Pixel *px = malloc(sizeof(Pixel) * RES * RES * (36 + (all_extra > 8 ? all_extra : 8)) * 5); int *behind = malloc(sizeof(int) * 2048 * 2048), c;
    while ((c = __sync_fetch_and_add(&next_cell, 1)) < ncells) if (wanted[c]) one_cell(c, px, behind);
    return u;
}

/* CHECK=n: from n places where the camera can really be, is what is painted last the nearest? And if not, what does the cell know of the two */
static struct Tally { int kind, key, n; double z; } tal[1 << 16]; static int ntal, tell; static long zs[2][8];
static void tally(int kind, int key, double z, int u) { int i; (void) u; zs[kind][z >= 7000 ? 7 : (int) (z / 1000)]++; for (i = 0; i < ntal; i++) if (tal[i].kind == kind && tal[i].key == key) { tal[i].n++; tal[i].z += z; return; } if (ntal < 1 << 16) { struct Tally t = { kind, key, 1, z }; tal[ntal++] = t; } }
static int more(const void *a, const void *b) { return ((struct Tally *) b)->n - ((struct Tally *) a)->n; }
static double frand(void) { return rand() / (RAND_MAX + 1.); }
static void check(int n) {
    double *at = calloc(npolys + 1, 8), all = 0; int i, j, k, t, q, done = 0, some = 0, nocell = 0; long bad = 0, absent = 0, why[4] = { 0 }, pixels = 0; Pixel *px = malloc(sizeof(Pixel) * RES * RES);
    static int pos[4096], id[4096];
    for (i = 0; i < npolys; i++) { Poly *p = &polys[i]; double *a = V[p->v[0]], *b = V[p->v[1]], *c = V[p->v[2]]; if (!THROUGH(p) && p->ny > .67) all += sqrt(fabs((b[0] - a[0]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[0] - a[0]))); at[i + 1] = all; }
    srand(7); tell = getenv("TELL") != 0;
    for (t = 0; t < n; t++) {
        double r = frand() * all, s = frand(), u = frand(), e[3], yaw, y, up; int c, mine = 0; Poly *p; double *A, *B, *C;
        for (i = 0; at[i + 1] <= r; i++) {}
        p = &polys[i]; j = 1 + rand() % (p->n - 2); A = V[p->v[0]]; B = V[p->v[j]]; C = V[p->v[j + 1]]; if (s + u > 1) s = 1 - s, u = 1 - u;
        yaw = (rand() & 3) * M_PI / 2; /* he is in the middle of a face */
        up = 0;
        for (k = 0; k < 3; k++) e[k] = A[k] + s * (B[k] - A[k]) + u * (C[k] - A[k]);
        e[0] += 658 * sin(yaw + up); e[2] += 658 * cos(yaw); e[1] += 364;
        if ((k = below(e, &y)) <= 0) continue; if (e[1] < y + 140) e[1] = y + 140;
        { int X = (int) floor(e[0] - ox) >> S, Y = (int) floor(e[1] - oy) >> SY, Z = (int) floor(e[2] - oz) >> S; if (X < 0 || Y < 0 || Z < 0 || X >= nx || Y >= ny || Z >= nz || !wanted[c = (Y * nz + Z) * nx + X]) { nocell++; continue; } }
        for (i = 0; i < npolys; i++) pos[i] = id[i] = -1;
        for (i = 0; i < lens[c]; i++) pos[lists[c][i] & 0xFFFF] = i;
        for (i = 0; i < cells[c].nv; i++) id[cells[c].back[i]] = i;
        for (k = 0; k < 4; k++) if (fabs(face_axes[k][2][0] + sin(yaw)) + fabs(face_axes[k][2][2] + cos(yaw)) < .1) break;
        look(e, k, px); done++;
        for (q = RES * RES / 8; q < RES * RES * 7 / 8; q++) { /* the screen is less high */
            int w = -1, first = -1, a, b; struct Edge *g = 0; pixels++;
            for (i = 0; i < px[q].n; i++) { a = px[q].h[i].p; if (THROUGH(&polys[a])) continue; if (first < 0) first = i; if (pos[a] >= 0 && (w < 0 || pos[a] > pos[px[q].h[w].p])) w = i; }
            if (first < 0 || (w >= 0 && px[q].h[w].z <= px[q].h[first].z * 1.03 + 20)) continue;
            bad++; mine++; a = px[q].h[first].p;
            if (pos[a] < 0) { absent++; if (tell) { int m = 0; tally(0, a, px[q].h[first].z, mine); } continue; }
            b = px[q].h[w].p; /* b should be before a */
            for (i = 0; i < cells[c].ne; i++) if ((cells[c].e[i].a == id[b] && cells[c].e[i].b == id[a]) || (cells[c].e[i].a == id[a] && cells[c].e[i].b == id[b])) { g = &cells[c].e[i]; break; }
            why[!g ? 0 : g->a == id[b] ? 1 : 2]++; if (tell) tally(1, a * 4096 + b, px[q].h[first].z, mine);
        }
        some += mine >= 20;
    }
    printf("%s check: %d places (%d without a cell), wrong %.3f%%, of it absent %.3f, not known %.3f, known but not kept %.3f, the other way in most of the cell %.3f; pictures with 20 or more: %.1f%%\n", L->name, done, nocell, 100. * bad / pixels, 100. * absent / pixels, 100. * why[0] / pixels, 100. * why[1] / pixels, 100. * why[2] / pixels, 100. * some / done);
    if (tell) { int m[2] = { 0 }; qsort(tal, ntal, sizeof *tal, more); for (k = 0; k < 2; k++) { printf("%s by distance:", k ? "order" : "absent"); for (i = 0; i < 8; i++) printf(" %.3f", 100. * zs[k][i] / pixels); printf("\n"); }
        for (i = 0; i < ntal; i++) if (m[tal[i].kind]++ < 12) { int a = tal[i].kind ? tal[i].key / 4096 : tal[i].key, b = tal[i].key % 4096; printf("%s %.3f%% at %.0f:", tal[i].kind ? "order" : "absent", 100. * tal[i].n / pixels, tal[i].z / tal[i].n);
            for (k = 0; k < 1 + tal[i].kind; k++) { Poly *p = &polys[k ? b : a]; printf(" [%d n(%.2f %.2f %.2f) f%d mark%d", k ? b : a, p->nx, p->ny, p->nz, p->flags, p->mark); for (j = 0; j < p->n; j++) printf(" %.0f,%.0f,%.0f", V[p->v[j]][0], V[p->v[j]][1], V[p->v[j]][2]); printf("]"); } printf("\n"); } }
}

static void put(FILE *f, int v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); }
static FILE *out(const char *dir, const char *name, const char *ext) {
    char p[512]; FILE *f; snprintf(p, sizeof p, "%s/%s.%s", dir, name, ext); f = fopen(p, "wb"); if (!f) { perror(p); exit(1); } return f;
}

int main(int argc, char **argv) {
    int textured = 0, marks; static int order[4096];
    int level = atoi(argv[2]), i, j, k, x, y, z, changed, nt, want = 0;
    double lo[3] = { 1e9, 1e9, 1e9 }, hi[3] = { -1e9, -1e9, -1e9 };
    pthread_t th[64]; int threads = argc > 5 ? atoi(argv[5]) : 4; FILE *f;
    if (argc > 3) S = atoi(argv[3]);
    if (argc > 4) SY = atoi(argv[4]);
    if (getenv("LOD_FROM")) lod_from = atof(getenv("LOD_FROM"));
    if (getenv("LOD_SIZE")) lod_size = atof(getenv("LOD_SIZE"));
    if (getenv("MFAR")) coins_far = atof(getenv("MFAR"));
    if (getenv("MNEAR")) coins_near = atof(getenv("MNEAR"));
    if (getenv("FEW")) few = atoi(getenv("FEW"));
    if (getenv("HOLE")) least_hole = atoi(getenv("HOLE"));
    if (getenv("NEAR_HITS")) near_hits = atoi(getenv("NEAR_HITS"));
    if (getenv("FAR_HITS")) far_hits = atoi(getenv("FAR_HITS"));
    for (i = 0; i < gNumImpLevels; i++) if (!strcmp(gImpLevels[i].name, argv[2])) level = i;
    L = &gImpLevels[level]; nverts = L->numVerts; nt = L->numTris;
    V = malloc(sizeof(double) * 3 * nverts);
    for (i = 0; i < nverts; i++) for (k = 0; k < 3; k++) { V[i][k] = L->verts[i][k]; if (V[i][k] < lo[k]) lo[k] = V[i][k]; if (V[i][k] > hi[k]) hi[k] = V[i][k]; }
    for (i = 0; i < nt; i++) {
        Poly *p = &polys[npolys]; const struct ImpTri *t = &L->tris[i];
        p->n = 3; for (k = 0; k < 3; k++) p->v[k] = t->v[k];
        p->color = t->color; p->flags = t->flags & 3; p->tex = t->tex; p->room = t->room; p->group = t->group; memcpy(p->uv, t->uv, sizeof p->uv); plane(p);
        for (k = 0; k < 2; k++) if (sqrt(p->uv[k][0] * p->uv[k][0] + p->uv[k][1] * p->uv[k][1] + p->uv[k][2] * p->uv[k][2]) * (1 << 21) > 23000) p->tex = -1; /* too fine */
        if (p->nx || p->ny || p->nz) npolys++;
    }
    do {
        changed = 0;
        for (i = 0; i < npolys; i++) for (j = i + 1; j < npolys; j++) {
            Poly m;
            if (try_merge(&polys[i], &polys[j], &m)) { polys[i] = m; polys[j--] = polys[--npolys]; changed = 1; }
        }
    } while (changed);
    {   /* tools/objects.py's flat pictures */
        char q[512]; Poly *p; snprintf(q, sizeof q, "%s/%s.marks", getenv("SCENES") ? getenv("SCENES") : ".", L->name);
        f = fopen(q, "r"); marks = npolys;
        if (f) while (npolys < 4096 && (p = &polys[npolys], memset(p, 0, sizeof *p), fscanf(f, "%d%d%d%d%d%d%d%d%d", &p->obj, &p->mark, &p->at[0], &p->at[1], &p->at[2], &p->w, &p->h0, &p->h1, &p->room)) == 9) { p->tex = -1; npolys++; }
        if (f) fclose(f);
        /* coins that are near each other are one entry of the lists: the first one's */
        for (i = marks; i < npolys; i++) {
            Poly *a = &polys[i]; a->lead = i; a->many = 1;
            if (a->mark < 4) for (j = marks; j < i; j++) {
                Poly *b = &polys[j];
                double dx = a->at[0] - b->at[0], dy = a->at[1] - b->at[1], dz = a->at[2] - b->at[2];
                if (b->lead == j && b->many < 8 && b->mark < 4 && b->room == a->room && dx * dx + dy * dy + dz * dz < coins_near * coins_near) { a->lead = j; b->many++; break; }
            }
        }
        marks = npolys - marks;
    }
    if (npolys > 4096) { printf("%s: %d polygons\n", L->name, npolys); return 1; }
    sectors();

    /* where can the camera be: near something to stand on, not too high above it */
    ox = (int) floor((lo[0] - 1024) / 1024) * 1024; oz = (int) floor((lo[2] - 1024) / 1024) * 1024; oy = (int) floor((lo[1] - 100) / 512) * 512;
    if (!getenv("NOLEVEL")) {   /* a border between cells is at the largest water: seen from below, all is the other way */
        double most = 1e6; int h = 0, any = 0;
        for (i = 0; i < npolys; i++) if (sheet(&polys[i])) {
            double sum = 0; for (j = 0; j < npolys; j++) if (sheet(&polys[j]) && V[polys[j].v[0]][1] == V[polys[i].v[0]][1]) for (k = 2; k < polys[j].n; k++) { double *a = V[polys[j].v[0]], *b = V[polys[j].v[k - 1]], *c = V[polys[j].v[k]]; sum += fabs((b[0] - a[0]) * (c[2] - a[2]) - (b[2] - a[2]) * (c[0] - a[0])) / 2; }
            if (sum > most) most = sum, h = (int) V[polys[i].v[0]][1], any = 1;
        }
        if (getenv("WELD")) printf("%s: %d corners at another's place\n", L->name, weld(atoi(getenv("WELD"))));
        if (any && !getenv("NOCUT")) printf("%s: %d cut at the water, %d\n", L->name, cut_at_water(h), h);
        if ((!strcmp(argv[2], "wdw") || !strcmp(argv[2], "wdw2") || !strcmp(argv[2], "jrb2") || !strcmp(argv[2], "castle_inside3") || !strcmp(argv[2], "castle_grounds") || !strcmp(argv[2], "thi") || !strcmp(argv[2], "thi2"))) {
            char *w = calloc(npolys, 1); for (i = 0; i < npolys; i++) w[i] = sheet(&polys[i]); for (i = 0; i < npolys; i++) polys[i].moves = w[i]; free(w); }
        {   /* water that is seen through from above: game/render.c's render_clear */
            static const char *clear[] = { "jrb", "ddd", "ddd2", "hmc", "cotmc", "ssl", "ttm", "ccm", "wf" };
            if (any && !getenv("OPAQUE")) for (k = 0; k < sizeof clear / sizeof *clear; k++) if (!strcmp(argv[2], clear[k])) {
                char *w = calloc(npolys, 1); for (i = 0; i < npolys; i++) w[i] = sheet(&polys[i]) && V[polys[i].v[0]][1] == h; for (i = 0; i < npolys; i++) if (w[i]) polys[i].moves = 2; free(w); }
        }
        if (any) { oy = h + 1; while (oy > lo[1] - 100) oy -= 1 << SY; }
    }
    nx = ((int) hi[0] + 1024 - ox >> S) + 1; nz = ((int) hi[2] + 1024 - oz >> S) + 1; ny = ((int) hi[1] + 1500 - oy >> SY) + 1;
    ncells = nx * ny * nz; all_of_it = calloc(ncells, 1); wanted = calloc(ncells, sizeof(int)); cells = calloc(ncells, sizeof(*cells)); lists = calloc(ncells, sizeof(*lists)); lens = calloc(ncells, sizeof(int));
    for (z = -8192; z < 8192; z += 128) for (x = -8192; x < 8192; x += 128) {
        double e[3] = { x + 64, 20000, z + 64 }, h;
        while (below(e, &h) > 0 || h > -1e8) {
            double t[3] = { x + 64, h + 1, z + 64 }, u;
            if (below(t, &u) > 0 && fabs(u - h) < 2) {
                int a, b, c, r = 1000;
                for (a = (x - r - ox) >> S; a <= (x + r - ox) >> S; a++) for (b = (z - r - oz) >> S; b <= (z + r - oz) >> S; b++) for (c = (int) (h - oy) >> SY; c <= (int) (h + 900 - oy) >> SY; c++)
                    if (a >= 0 && a < nx && b >= 0 && b < nz && c >= 0 && c < ny) wanted[(c * nz + b) * nx + a] = 1;
            }
            e[1] = h - 1;
        }
    }
    if (getenv("EYES") && (f = fopen(getenv("EYES"), "r"))) { /* where the films' camera is: tools/eyes.py */
        char q[64]; int films = 0;
        while (fscanf(f, "%63s%d%d%d", q, &x, &y, &z) == 4) {
            int X = x - ox >> S, Y = y - oy >> SY, Z = z - oz >> S, all = strchr(q, '!') != 0; if (all) *strchr(q, '!') = 0;
            if (all && !strcmp(q, argv[2]) && X >= 0 && X < nx && Y >= 0 && Y < ny && Z >= 0 && Z < nz) all_of_it[(Y * nz + Z) * nx + X] = 1;
            if (!strcmp(q, argv[2]) && X >= 0 && X < nx && Y >= 0 && Y < ny && Z >= 0 && Z < nz && !wanted[(Y * nz + Z) * nx + X]) { wanted[(Y * nz + Z) * nx + X] = 1; films++; }
        }
        fclose(f); printf("%s: %d cells for films\n", L->name, films);
    }
    for (i = 0; i < ncells; i++) want += wanted[i];
    if (getenv("ROUNDS")) rounds = atoi(getenv("ROUNDS"));
    if (getenv("CUTS")) most_cuts = atoi(getenv("CUTS"));
    if (getenv("CLASH")) least_clash = atoi(getenv("CLASH"));
    if (getenv("RATIO")) ratio = atof(getenv("RATIO"));
    if (getenv("BORROW")) borrow = atoi(getenv("BORROW"));
    if (getenv("EXTRA")) all_extra = atoi(getenv("EXTRA"));
    for (k = 0;; k++) {
        clash = calloc((size_t) npolys * npolys, sizeof(int)); next_cell = 0; sumlen = sumsector = made = cycles = longest = longest_sector = 0;
        extra = k == rounds ? all_extra : 8;
        for (i = 0; i < threads; i++) pthread_create(&th[i], 0, work, 0);
        for (i = 0; i < threads; i++) pthread_join(th[i], 0);
        whole_order();
        if (k == rounds && borrow) ask_neighbours();
        for (i = 0; i < ncells; i++) if (wanted[i]) order_cell(i);
        if (k == rounds || !(j = cut_pairs())) break;
        printf("%s: %d more cut\n", L->name, j);
        for (i = 0; i < ncells; i++) { struct Cell *l = &cells[i]; free(l->back); free(l->mask); free(l->hits); free(l->farz); free(l->e); memset(l, 0, sizeof *l); free(lists[i]); lists[i] = 0; lens[i] = 0; }
        free(clash);
    }
    if (getenv("CHECK")) check(atoi(getenv("CHECK")));

    {   /* the polygons in the common order */
        Poly *q = malloc(npolys * sizeof(Poly));
        for (i = 0; i < npolys; i++) { q[rank[i]] = polys[i]; if (polys[i].mark) q[rank[i]].lead = rank[polys[i].lead]; }
        memcpy(polys, q, npolys * sizeof(Poly)); free(q);
    }
    {   /* lists that are the same once, starting at multiples of 8 bytes */
        int *at = calloc(ncells, sizeof(int)), used = 0, same = 0, n = 0, head[8] = { ox, oy, oz, S, SY, nx, ny, nz };
        for (i = 0; i < ncells; i++) if (lists[i]) {
            for (j = 0; j < i; j++) if (0 && lists[j] && lens[j] == lens[i] && !memcmp(lists[i], lists[j], lens[i] * sizeof(**lists))) break;
            if (j < i) { at[i] = at[j]; same++; continue; }
            at[i] = n++; used += lens[i];
        }
        for (i = 0; i < ncells; i++) if (!lists[i]) { /* the camera is not supposed to be here: as next door */
            int r, best = 0; double bd = 1e18;
            x = i % nx; z = i / nx % nz; y = i / nx / nz;
            for (j = 0; j < ncells; j++) if (lists[j]) { double a = x - j % nx, b = z - j / nx % nz, c = y - j / nx / nz, d = a * a + b * b + c * c * 1.1; if (d < bd) { bd = d; best = j; } }
            at[i] = at[best]; (void) r;
        }
        {   /* and what has to be before what there, as places in the list: tools/lists.c may order the rest as it likes */
            static int pos[4096]; f = out(argv[1], L->name, "edges");
            for (i = 0; i < ncells; i++) if (lists[i]) {
                struct Cell *l = &cells[i]; int m = 0; unsigned short e[2];
                for (j = 0; j < lens[i]; j++) pos[lists[i][j] & 0xFFFF] = j;
                for (j = 0; j < l->ne; j++) m += pos[l->back[l->e[j].a]] < pos[l->back[l->e[j].b]];
                fwrite(&m, 4, 1, f);
                for (j = 0; j < l->ne; j++) if ((e[0] = pos[l->back[l->e[j].a]]) < (e[1] = pos[l->back[l->e[j].b]])) fwrite(e, 2, 2, f);
            }
            fclose(f);
        }
        f = out(argv[1], L->name, "raw"); /* for tools/lists.c */
        fwrite(head, 4, 8, f); fwrite(at, 4, ncells, f); fwrite(&n, 4, 1, f);
        for (i = 0, k = 0; i < ncells; i++) if (lists[i] && at[i] == k) { k++; fwrite(&lens[i], 4, 1, f); for (j = 0; j < lens[i]; j++) lists[i][j] = rank[lists[i][j] & 0xFFFF] | lists[i][j] & 0xFFFF0000; fwrite(lists[i], 4, lens[i], f); }
        fclose(f);
        printf("%-5s %4d triangles, %4d polygons (%d pictures); %5d of %5d cells (%d x %d x %d), %d the same, on average %.0f polygons (%d), %.0f in a sixth (%d); %.2f%% out of order; %d + %d bytes\n",
            L->name, nt, npolys, marks, want, ncells, nx, ny, nz, same, sumlen / made, longest, sumsector / made, longest_sector, 100. * cycles / sumlen, used * 2, ncells * 2);
    }
    f = out(argv[1], L->name, "verts0"); for (i = 0; i < nverts; i++) { for (k = 0; k < 3; k++) put(f, (int) V[i][k]); put(f, 0); } fclose(f);
    f = out(argv[1], L->name, "polys0");
    for (i = 0; i < npolys; i++) {
        Poly *p = &polys[i];
        if (p->mark) { fputc(0, f); fputc(p->mark, f); for (k = 0; k < 3; k++) put(f, p->at[k] + (k == 1 ? p->h0 : 0)); put(f, p->obj); put(f, p->lead); for (k = 0; k < 6; k++) put(f, 0); continue; }
        fputc(p->n | (p->flags & IMP_FLAG_DOUBLE ? 128 : 0), f); fputc(p->color, f);
        put(f, (int) lrint(p->nx * 16384)); put(f, (int) lrint(p->ny * 16384)); put(f, (int) lrint(p->nz * 16384));
        for (k = 0; k < MAXV; k++) put(f, k < p->n ? p->v[k] * 8 : 0);
        put(f, (int) floor((lrint(p->nx * 16384) * V[p->v[0]][0] + lrint(p->ny * 16384) * V[p->v[0]][1] + lrint(p->nz * 16384) * V[p->v[0]][2]) / 65536.) - 1);
        put(f, p->v[p->n >> 1] * 8); put(f, p->n * 2);
        if (p->tex >= 0) { put(f, 1 + textured * 20); order[textured++] = i; } else put(f, 0);
    }
    fclose(f);
    f = out(argv[1], L->name, "rooms0"); for (i = 0; i < npolys; i++) { fputc(polys[i].room, f); fputc(polys[i].group, f); } fclose(f);
    f = out(argv[1], L->name, "maps0");
    for (i = 0; i < textured; i++) {
        Poly *p = &polys[order[i]]; double D = 0;
        for (k = 0; k < 2; k++) for (j = 0; j < 3; j++) put(f, (int) lrint(p->uv[k][j] * (1 << 21)));
        for (k = 0; k < 2; k++) put(f, (int) lrint((p->uv[k][3] - floor(p->uv[k][3])) * 65536));
        put(f, p->tex * 8);
        D = lrint(p->nx * 16384) * V[p->v[0]][0] + lrint(p->ny * 16384) * V[p->v[0]][1] + lrint(p->nz * 16384) * V[p->v[0]][2];
        put(f, (int) ((long long) D & 0xFFFF));
    }
    fclose(f);
    f = out(argv[1], L->name, "tex");
    {   /* the first ones with 32 x 32 texels too, as many as there is room for: 32 places, each for one 32 x 32, or four 16 x 16, or 16 of 8 x 8, or 64 of 4 x 4 */
        int n = L->numTex, whole = 32 - (n + 3) / 4 - (n + 15) / 16 - (n > 0); if (whole > n) whole = n;
        fputc(n, f); fputc(whole, f); for (i = 0; i < n; i++) { put(f, L->tex[i].id); fwrite(L->tex[i].color, 1, 16, f); }
        printf("%-5s %d textured polygons, %d textures, %d of them whole\n", L->name, textured, n, whole);
    }
    fclose(f);
    f = out(argv[1], L->name, "pal"); /* the SNES's order of the colours is the GBA's */
    for (i = 0; i < 192; i++) put(f, L->pal[i]);
    for (i = 0; i < 32; i++) put(f, gImpMarioPal[i]);
    for (i = 0; i < 16; i++) put(f, L->sky[i]);
    for (i = 0; i < 16; i++) { /* 241, 242: the letters; 243-253 the flat pictures' (tools/shapes.py): gold 3, red, blue, leaves 2, wood, skin, snow, black */
        static const int own[11] = { 31 | 30 << 5 | 14 << 10, 30 | 23 << 5 | 2 << 10, 20 | 13 << 5, 28 | 3 << 5 | 3 << 10, 5 | 9 << 5 | 29 << 10, 7 | 20 << 5 | 4 << 10, 3 | 12 << 5 | 3 << 10, 15 | 8 << 5 | 3 << 10, 28 | 21 << 5 | 14 << 10, 24 | 28 << 5 | 30 << 10, 2 | 2 << 5 | 5 << 10 };
        put(f, i == 15 ? 3 | 3 << 5 | 4 << 10 : i == 14 || i == 1 ? 0x7FFF : i == 2 ? 0x1063 : i > 2 ? own[i - 3] : 0); }
    put(f, L->groundColor); fclose(f);
    return 0;
}
