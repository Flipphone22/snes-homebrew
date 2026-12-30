/* On the PC: squeeze COLLISIONDIR WORLDDIR OUTDIR LEVEL
 * What a level has in RAM (banks 42, 43 and the end of 41), from tools/dump_levels.c's and tools/build_world.c's files:
 *   LEVEL.parts  for tools/crunch.c, which compresses all levels': address (3 bytes), kind, size (3), 0, and itself: LEVEL.tex
 *                (tools/build_world.c); its corners, for 43B700; the other things. What fits is decided by a simpler packing
 *   LEVEL.items  addresses, in the order of names[] below: as many are in RAM as there is room for, those that save the most;
 *                0: it is not, so the cartridge has it as it is: LEVEL.name
 * A grid is 16 x 16 words (z, x) for 1024 x 1024 units each: where its 4 x 4 words are, from the grid's start; those are
 * where the lists for 256 x 256 units start. The one of floors is followed by the ceilings' (200) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8; typedef unsigned short u16;
static char *in1, *in2, *outd, *name;
static u8 *load(const char *d, const char *ext, int *n) { char p[400]; FILE *f; u8 *b; sprintf(p, "%s/%s.%s", d, name, ext); if (!(f = fopen(p, "rb"))) { perror(p); exit(1); } fseek(f, 0, 2); *n = ftell(f); rewind(f); b = malloc(*n + 1); fread(b, 1, *n, f); fclose(f); return b; }
static void save(const char *ext, const void *b, int n) { char p[400]; FILE *f; sprintf(p, "%s/%s.%s", outd, name, ext); if (!(f = fopen(p, "wb"))) { perror(p); exit(1); } fwrite(b, 1, n, f); fclose(f); }

static u8 pack[600000]; static int npack;
static void squeeze(const u8 *b, int n) { /* the cheapest: from the end, at each place the best that can follow */
    int *cost = malloc((n + 2) * 4), *len = malloc((n + 2) * 4), *dist = malloc((n + 2) * 4), *prev = malloc((n + 1) * 4), *mlen = calloc(n + 1, 4), *mdist = calloc(n + 1, 4), i, j, k, start = npack; static int last[1 << 16];
    memset(last, -1, sizeof last);
    for (i = 0; i < n; i++) {
        int tries = 400, h; prev[i] = -1; if (i + 3 > n) continue;
        h = (b[i] | b[i + 1] << 8 | b[i + 2] << 16) * 2654435761u >> 16;
        for (j = last[h]; j >= 0 && tries--; j = prev[j]) { for (k = 0; k < 130 && i + k < n && b[j + k] == b[i + k]; k++) {} if (k > mlen[i]) { mlen[i] = k; mdist[i] = i - j; if (k == 130) break; } }
        prev[i] = last[h]; last[h] = i;
    }
    cost[n] = 0;
    for (i = n - 1; i >= 0; i--) {
        cost[i] = 1 << 30;
        for (k = 1; k <= 128 && i + k <= n; k++) if (cost[i + k] + k + 1 < cost[i]) { cost[i] = cost[i + k] + k + 1; len[i] = k; dist[i] = 0; }
        for (k = 3; k <= mlen[i]; k++) if (cost[i + k] + 3 < cost[i]) { cost[i] = cost[i + k] + 3; len[i] = k; dist[i] = mdist[i]; }
    }
    for (i = 0; i < n; i += len[i]) {
        if (dist[i]) { pack[npack++] = len[i] + 125; pack[npack++] = dist[i]; pack[npack++] = dist[i] >> 8; }
        else { pack[npack++] = len[i] - 1; memcpy(pack + npack, b + i, len[i]); npack += len[i]; }
    }
    pack[npack++] = 128; pack[npack++] = 0; pack[npack++] = 0;
    {   u8 *o = malloc(n + 200); const u8 *p = pack + start; int m = 0; /* and back */
        for (;;) { int c = *p++; if (c < 128) { memcpy(o + m, p, c + 1); m += c + 1; p += c + 1; } else { int d = p[0] | p[1] << 8; p += 2; if (!d) break; for (c -= 125; c--; m++) o[m] = o[m - d]; } }
        if (m != n || memcmp(o, b, n) || p != pack + npack) { printf("%s: does not come back\n", name); exit(1); }
        free(o);
    }
    free(cost); free(len); free(dist); free(prev); free(mlen); free(mdist);
}

static int grid(const u16 *g, int tables, u8 *out) { /* the size */
    u16 *o = (u16 *) out; int n = tables * 256, t, x, z, i, k;
    for (t = 0; t < tables; t++) for (z = 0; z < 16; z++) for (x = 0; x < 16; x++) {
        u16 b[16]; for (i = 0; i < 16; i++) b[i] = g[t * 4096 + (z * 4 + i / 4) * 64 + x * 4 + i % 4];
        for (k = tables * 256; k + 16 <= n; k += 4) if (!memcmp(o + k, b, 32)) break;     /* also across two others */
        if (k + 16 > n) { k = n; memcpy(o + n, b, 32); n += 16; }
        o[t * 256 + z * 16 + x] = k * 2 - t * 512;
    }
    for (t = 0; t < tables; t++) for (z = 0; z < 64; z++) for (x = 0; x < 64; x++) if (*(u16 *) (out + t * 512 + o[t * 256 + z / 4 * 16 + x / 4] + z % 4 * 8 + x % 4 * 2) != g[t * 4096 + z * 64 + x]) { printf("%s: grid is not right\n", name); exit(1); }
    return n * 2;
}

/* tools/dump_levels.c's records without what the game does not need (game/collision.c, struct Floor and Wall): floors and ceilings 48 + 12 -> 44 bytes, walls 52 -> 34 */
static u8 *small_records(const u8 *b, const u8 *h, int *n, u16 *list, int nlist, int walls) {
    int old = walls ? 52 : 48, size = walls ? 34 : 44, m = *n / old, i, k, had; u8 *out = calloc(m, size);
    for (i = 1; i < m; i++) {
        const u8 *r = b + i * old; u8 *o = out + i * size; const short *s = (const short *) r; short *t = (short *) o; const int *f = (const int *) (r + 28);
        if (!walls) {
            memcpy(o, r, 6); t[3] = f[1] > 0 ? s[3] : s[4]; memcpy(o + 8, f, 12);
            for (k = 0; k < 3; k++) { t[10 + 2 * k] = s[5 + 3 * k]; t[11 + 2 * k] = s[7 + 3 * k]; }
            memcpy(o + 32, h + 12 * i, 12);
        } else {
            int x = r[4] & 8 ? 2 : 0, q[3] = { s[1], s[24], s[25] };
            if (r[4] & 0x40) exit(1);
            t[0] = s[0]; t[1] = s[1]; o[4] = r[4] | 0x40; t[3] = s[3]; t[4] = s[4]; t[5] = s[22]; t[6] = s[23]; t[7] = s[24]; t[8] = s[25]; memcpy(o + 18, r + 40, 4);
            for (k = 0; k < 3; k++) { int c = f[k] - 2 * q[k] + 1; if (c < 0 || c > 3) { printf("%s: wall %d's normal\n", name, i); exit(1); } o[5] |= c << 2 * k; t[11 + 2 * k] = s[5 + 3 * k + x]; t[12 + 2 * k] = s[6 + 3 * k]; }
        }
    }
    for (i = 0; i < nlist; i++) if (list[i]) {
        had = walls ? list[i] : list[i] & 0xFFFC;
        if (had % old || had / old >= m) { printf("%s: list %d\n", name, i); exit(1); }
        list[i] = had / old * size | (walls ? 0 : list[i] & 3);
    }
    *n = m * size; return out;
}

#define ITEMS 10
static const char *names[ITEMS] = { "gridf", "gridw", "cells", "list", "listw", "objs", "maps", "polys", "surf", "surfw" }; /* as in game/items.h */
#define A0 0x430000
#define A1 0x43B700
#define B0 0x41C800
#define B1 0x420000
#define E1 0x440000 /* and behind the corners, from A1 on */

int main(int argc, char **argv) {
    static u8 grids[2][40000]; u8 *item[ITEMS], *b, *tex; int size[ITEMS], small[ITEMS], at[ITEMS], where[ITEMS] = { 0 }, best[ITEMS], most = -1, i, j, k, n, ntex, texn, nv, a, c, e, base, spare, free_ = 0, crowd = 0; u16 *g;
    in1 = argv[1]; in2 = argv[2]; outd = argv[3]; name = argv[4];
    spare = !strcmp(name, "castle_grounds") ? 0x780 : 0;      /* game/ending.inc: Peach and the Toads */
    g = (u16 *) load(in1, "grid", &n); size[0] = grid(g, 2, item[0] = grids[0]); size[1] = grid(g + 8192, 1, item[1] = grids[1]);
    for (i = 2; i < ITEMS; i++) item[i] = load(i == 6 || i == 7 ? outd : i == 2 ? in2 : in1, i == 5 ? "heights" : i == 6 ? "maps1" : i == 7 ? "polys1" : names[i], &size[i]);
    for (i = 0; i < size[7]; i += 20) { u16 *m = (u16 *) (item[7] + i + 18); if (item[7][i] & 15 && *m && *(u16 *) (item[6] + *m - 1 + 16) == 8 * 44) *m = 0; }        /* tools/skins.py */
    item[8] = small_records(item[8], item[5], &size[8], (u16 *) item[3], size[3] / 2, 0); item[9] = small_records(item[9], 0, &size[9], (u16 *) item[4], size[4] / 2, 1);
    item[5] = load(outd, "objs", &size[5]);       /* the heights are with the floors; tools/objects.py's table has their place */
    { static const struct { const char *name; int n; } need[] = { "castle_inside", 0x5C0, "castle_inside2", 0x5C0, "castle_inside3", 0x5C0, "hmc", 0x5C0, "jrb", 0x320 }; for (i = 0; i < 5; i++) if (!strcmp(name, need[i].name)) free_ = need[i].n; }      /* for a painting's waves, the ship's corners: game/render.c */
    { static const struct { const char *name; int n; } many[] = { "castle_grounds", 0x488, "ddd", 0x488, "sa", 0x488, "castle_inside", 0x62C, "jrb", 0x2D0, "ddd2", 0x1B0, "bowser_1", 0x200, "bowser_2", 0x200, "bowser_3", 0x200 /* his flames: game/bosses.inc */ }; for (i = 0; i < 9; i++) if (!strcmp(name, many[i].name)) crowd = many[i].n; }      /* fish, bubbles: pool() in game/people.inc, game/render.h: SPECKS_THERE */
    tex = load(outd, "tex1", &texn); ntex = tex[0];
    for (i = 0; i < ITEMS; i++) { npack = 0; squeeze(item[i], size[i]); small[i] = npack + 3; size[i] += size[i] & 1; }
    b = load(in2, "verts", &nv); npack = 0; squeeze(tex, texn); squeeze(b, nv); base = npack; free(b);
    for (;;) { /* each: not in RAM, in the first place, in the second, in the third */
        int s = 0, p = base + 3; a = A0; c = B0; e = A1 + nv;
        for (i = 0; i < ITEMS; i++) if (where[i]) { s += size[i] - small[i]; p += small[i]; if (where[i] == 1) a += size[i]; else if (where[i] == 2) c += size[i]; else e += size[i]; }
        if (!where[7] && (!strcmp(name, "wdw") || !strcmp(name, "wdw2") || !strcmp(name, "jrb2") || !strcmp(name, "castle_inside3") || !strcmp(name, "castle_grounds"))) s = -2;      /* render_water changes them */
        if (A1 - a < free_ && B1 - crowd - c < free_ && E1 - e < free_) s = -2;
        if (a <= A1 && c <= B1 - crowd && e <= E1 - spare && p < 65536 && s > most) { most = s; memcpy(best, where, sizeof best); }
        for (i = 0; i < ITEMS && ++where[i] == 4; i++) where[i] = 0;
        if (i == ITEMS) break;
    }
    npack = 0;
#define PART(at, kind, b, n) { int n_ = n; u8 h[8] = { (at) & 255, (at) >> 8 & 255, (at) >> 16, kind, n_ & 255, n_ >> 8 & 255, n_ >> 16, 0 }; memcpy(pack + npack, h, 8); memcpy(pack + npack + 8, b, n_); npack += 8 + n_; }
    PART(A0, ITEMS, tex, texn);
    b = load(in2, "verts", &n); nv = n / 8; PART(A1, ITEMS + 1, b, n);
    a = A0; c = B0; e = A1 + n;
    for (i = 0; i < ITEMS; i++) {
        at[i] = 0;
        if (best[i] == 1) { at[i] = a; a += size[i]; } else if (best[i] == 2) { at[i] = c; c += size[i]; } else if (best[i] == 3) { at[i] = e; e += size[i]; }
        if (at[i]) PART(at[i], i, item[i], size[i])
        else save(names[i], item[i], size[i]);
    }
    { /* a place that is left, for a painting's waves: struct Waves in game/render.h */
int hole = !free_ ? 0 : A1 - a >= free_ ? A1 - free_ : B1 - crowd - c >= free_ ? B1 - crowd - free_ : E1 - free_; char s[40];
        save("hole", s, sprintf(s, "%d\n", hole));
    }
    { char s[40]; save("textures", s, sprintf(s, "%d %d %d\n", ntex, nv, size[7] / 20)); }
    save("parts", pack, npack); save("items", at, sizeof at);
    printf("%-16s %d textures, in RAM %d; parts %d; in the cartridge:", name, ntex, a - A0 + c - B0 + e - A1, npack);
    for (i = 0; i < ITEMS; i++) if (!at[i]) printf(" %s %d", names[i], size[i]);
    printf("\n");
    return 0;
}
