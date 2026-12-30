/* On the PC: lists DIR LEVEL COLLISIONDIR
 * From tools/build_world.c's LEVEL.raw, .verts0, .polys0, .maps0: the cartridge's
 *   LEVEL.verts, .polys, .maps  what can be seen from somewhere
 *   LEVEL.cells  words: origin x, y, z, size's shift xz, y, cells in x, y, z; then per cell (y, z, x) its list / 4 in .pvs
 *   LEVEL.pvs    lists as differences: words; how many polygons; which list / 4 it is like (0: none), then bits,
 *                the highest first, for one polygon of that list after the other:
 *                  same      it is here too
 *                  sixths      too, but in other sixths. Which: how likely that is after those that it had there, a place in the first table of
 *                              tools/sixths.bin (64 x 16 bytes): 0 + 1 bit: 0-1; 10 + 1: 2-3; 110 + 2: 4-7; 1110 + 3: 8-15; 1111 + 6: the sixths themselves
 *                  gone      it is not
 *                  new       before it there is a new one. Its number, from the last one's: 0 + 3 bits: + 1-8; 10 + 5 bits: + 9-40;
 *                            110 + 8 bits: + 41-296; 111 + 12 bits: the number itself. Its sixths, after the last one's, in the
 *                            second table: 0: the same; 10 + 1 bit: 1-2; 110 + 2: 3-6; 1110 + 3: 7-14; 1111 + 6
 *                  moved     before it there is one that that list has elsewhere: where, in as many bits as its length needs; then the same
 *                            for sixths, after those that it has there
 *                which bits say so depends on what was before: opcode[] below (at the start: as after moved)
 *                after the end of that list, what is still missing: 1 a new one, 0 one from elsewhere */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define DEPTH 12
#ifndef STEP
#define STEP 45            /* bits against each step of depth: less makes the lists longer too, for then many are at the end of DEPTH */
#endif
#define POLYS 2080 /* as in game/render.c */
#define CORNERS 2336
#define LONGEST 767
typedef unsigned short u16; typedef unsigned u32;
typedef unsigned long long u64;
struct List { int n, at, parent; u32 *w; u64 (*after)[12]; }; /* after: which places of the list have to come after each, by whatever way */
static struct List *L; static int nl, head[8], ncells, *cell;
static unsigned char *P, *M, *R; static short *V; static int np, nv;
static char *dir, *name; static short *water;
static u16 out[1 << 18]; static int nout = 2, nbit; /* 4 bytes are free: 0 is no list */

static void *load(const char *ext, int *n) { char p[400]; FILE *f; void *b; sprintf(p, "%s/%s.%s", dir, name, ext); f = fopen(p, "rb"); if (!f) { perror(p); exit(1); } fseek(f, 0, 2); *n = ftell(f); rewind(f); b = malloc(*n + 1); fread(b, 1, *n, f); fclose(f); return b; }
static FILE *create(const char *ext) { char p[400]; FILE *f; sprintf(p, "%s/%s.%s", dir, name, ext); f = fopen(p, "wb"); if (!f) { perror(p); exit(1); } return f; }
static void bits(int v, int n) { while (n--) { if (!(nbit & 15)) { if (nout == 1 << 18) { printf("%s: lists too long\n", name); exit(1); } out[nout++] = 0; } out[nout - 1] |= (v >> n & 1) << (15 - (nbit & 15)); nbit++; } }

enum { SAME, SIXTHS, GONE, NEW, MOVED };
static const char *opcode[5][5] = { { "1", "011", "010", "001", "000" }, { "11", "10", "01", "001", "000" }, { "01", "00", "1", "", "" }, { "01", "001", "0001", "1", "0000" }, { "11", "001", "000", "01", "10" } };
static unsigned char likely[2][64][16];
static const int cbits[2][4] = { { 1, 1, 2, 3 }, { 0, 1, 2, 3 } }, cbase[2][4] = { { 0, 2, 4, 8 }, { 0, 1, 3, 7 } };
/* which sixths, after others: the bits' number; the bits in v */
static int sixths(int t, int old, int m, int *v) {
    int r, c; for (r = 0; r < 16 - t && likely[t][old][r] != m; r++) {}
    if (r == 16 - t) { *v = 15 << 6 | m; return 10; }
    for (c = 3; r < cbase[t][c]; c--) {}
    *v = ((2 << c) - 2) << cbits[t][c] | (r - cbase[t][c]); return c + 1 + cbits[t][c];
}
static long kinds[5]; static int loose = 1;
static int firstmark = 1 << 30; /* flat pictures: any sixths too many do no harm, they are looked at once more */
static int bitsof(int m) { return __builtin_popcount(m); }
/* b's bits, given a (0: none); written if put */
static int code(const struct List *a, const struct List *b, int put) {
    static int pos[POLYS], tail[LONGEST + 1], prev[LONGEST + 1], seq[LONGEST + 1]; static char keep[LONGEST + 1];
    int i, j = 0, k = 0, n = 0, total = 0, last = -1, lastm = 0, width = 0, was = MOVED;
#define OP(k) do { const char *q = opcode[was][k]; was = k; for (; *q; q++) PUT(*q == '1', 1); } while (0)
#define PUT(v, c) do { total += c; if (put) bits(v, c); } while (0)
    memset(pos, -1, sizeof pos); memset(keep, 0, sizeof keep);
    if (a) while (a->n > 1 << width) width++;
    if (a) for (i = 0; i < a->n; i++) pos[a->w[i] & 0xFFFF] = i;
    for (i = 0; i < b->n; i++) { /* the longest part that is in the same order */
        int p = pos[b->w[i] & 0xFFFF], lo = 0, hi = n;
        if ((seq[i] = p) < 0) continue;
        while (lo < hi) { int m = (lo + hi) / 2; if (seq[tail[m]] < p) lo = m + 1; else hi = m; }
        prev[i] = lo ? tail[lo - 1] : -1; tail[lo] = i; if (lo == n) n++;
    }
    if (n) for (i = tail[n - 1]; i >= 0; i = prev[i]) keep[i] = 1;
    for (i = 0; i < b->n; i++) {
        int w = b->w[i], id = w & 0xFFFF, m = w >> 16, end = !a || j >= a->n;
        if (keep[i]) {
            int x;
            while (j < seq[i]) { OP(GONE); j++; if (put) kinds[2]++; }
            x = a->w[j++] >> 16 ^ m;
            if (id >= firstmark && !(m & ~(a->w[j - 1] >> 16))) { x = 0; if (put) b->w[i] = a->w[j - 1]; }
            if (bitsof(x) == 1 && !(x & m) && loose) { x = 0; if (put) b->w[i] = a->w[j - 1]; } /* one sixth too many does no harm */
            if (!x) { OP(SAME); if (put) kinds[0]++; }
            else {
                OP(SIXTHS); if (put) kinds[1]++;
                { int v, c = sixths(0, m ^ x, m, &v); PUT(v, c); }
            }
        } else if (seq[i] >= 0) {
            int x = a->w[seq[i]] >> 16 ^ m;
            if (end) PUT(0, 1); else OP(MOVED);
            PUT(seq[i], width); if (put) kinds[4]++;
            if ((bitsof(x) == 1 && !(x & m) && loose) || (id >= firstmark && !(m & ~(a->w[seq[i]] >> 16)))) { x = 0; if (put) b->w[i] = a->w[seq[i]]; }
            { int v, o = a->w[seq[i]] >> 16, c = sixths(1, o, x ? m : o, &v); PUT(v, c); }
        }
        else {
            int d = id - last - 1, x = m ^ lastm;
            if (id >= firstmark && !(m & ~lastm)) { x = 0; if (put) b->w[i] = id | lastm << 16; }
            if (end) PUT(1, 1); else OP(NEW);
            if (d >= 0 && d < 8) { PUT(0, 1); PUT(d, 3); } else if (d >= 8 && d < 40) { PUT(2, 2); PUT(d - 8, 5); } else if (d >= 40 && d < 296) { PUT(6, 3); PUT(d - 40, 8); } else { PUT(7, 3); PUT(id, 12); }
            { int v, c = sixths(1, lastm, x ? m : lastm, &v); PUT(v, c); }
            if (put) kinds[3]++;
        }
        last = id; lastm = put ? b->w[i] >> 16 : m;
    }
    /* the rest of a does not matter: the number of polygons is known */
    return total;
}

/* b in the order that is most like a's (0: its own) of all that keep what has to be before what: as few as possible elsewhere than in a */
#define HAS(s, i) ((s)[(i) >> 6] >> ((i) & 63) & 1)
static int newcost(int id, int m, int last, int lastm) { int d = id - last - 1, v; return (d >= 0 && d < 8 ? 4 : d >= 8 && d < 40 ? 7 : d >= 40 && d < 296 ? 11 : 15) + sixths(1, lastm, m, &v) - 1; }
static void like(const struct List *a, const struct List *b, u32 *w) {
    static int pos[POLYS], at[LONGEST + 1], bad[LONGEST + 1], seq[LONGEST + 1], own[LONGEST + 1]; static char in[LONGEST + 1]; int i, j, k, n = 0, N = b->n;
    if (!a || !b->after) { memcpy(w, b->w, N * 4); return; }
    memset(pos, -1, sizeof pos); for (i = 0; i < a->n; i++) pos[a->w[i] & 0xFFFF] = i;
    for (i = 0; i < N; i++) { at[i] = pos[b->w[i] & 0xFFFF]; bad[i] = 0; in[i] = at[i] >= 0; }
    for (i = 0; i < N; i++) if (in[i]) for (k = i >> 6; k < 12; k++) { u64 s = b->after[i][k]; while (s) { j = k * 64 + __builtin_ctzll(s); s &= s - 1; if (in[j] && at[j] < at[i]) bad[i]++, bad[j]++; } }
    for (;;) {
        int m = -1; for (i = 0; i < N; i++) if (in[i] && bad[i] && (m < 0 || bad[i] > bad[m])) m = i;
        if (m < 0) break;
        in[m] = 0;
        for (j = 0; j < N; j++) if (in[j] && ((HAS(b->after[m], j) && at[j] < at[m]) || (HAS(b->after[j], m) && at[m] < at[j]))) bad[j]--;
    }
    for (i = 0; i < a->n; i++) own[i] = -1;
    for (i = 0; i < N; i++) if (in[i]) own[at[i]] = i;
    for (i = 0; i < a->n; i++) if (own[i] >= 0) seq[n++] = own[i];
    /* the others: those from elsewhere wherever they may be, the new ones by number, behind one whose number is just below */
    for (int pass = 0; pass < 2; pass++) for (;;) {
        int x = -1, lo = 0, hi = n, best = 1 << 30, p = 0;
        for (i = 0; i < N; i++) if (!in[i] && (at[i] < 0) == pass && (x < 0 || (b->w[i] & 0xFFFF) < (b->w[x] & 0xFFFF))) x = i;
        if (x < 0) break;
        in[x] = 1;
        for (i = 0; i < n; i++) { if (HAS(b->after[seq[i]], x)) lo = i + 1; if (HAS(b->after[x], seq[i]) && hi == n) hi = i; }
        for (i = lo; i <= hi; i++) {
            int id = b->w[x] & 0xFFFF, m = b->w[x] >> 16, c = newcost(id, m, i ? (int) (b->w[seq[i - 1]] & 0xFFFF) : -1, i ? b->w[seq[i - 1]] >> 16 : 0);
            if (!pass) c = 0;
            if (i < n && at[seq[i]] < 0) c += newcost(b->w[seq[i]] & 0xFFFF, b->w[seq[i]] >> 16, id, m) - newcost(b->w[seq[i]] & 0xFFFF, b->w[seq[i]] >> 16, i ? (int) (b->w[seq[i - 1]] & 0xFFFF) : -1, i ? b->w[seq[i - 1]] >> 16 : 0);
            if (c < best) best = c, p = i;
        }
        memmove(seq + p + 1, seq + p, (n - p) * 4); seq[p] = x; n++;
    }
    for (i = 0; i < N; i++) w[i] = b->w[seq[i]];
}
static int code_like(const struct List *a, const struct List *b) { u32 w[LONGEST + 1]; struct List t = *b; t.w = w; like(a, b, w); return code(a, &t, 0); }

#define LEAD(i) ((u16 *) (P + 24 * (i)))[5]
static int bit(int *p) { int v = out[*p >> 4] >> (15 - (*p & 15)) & 1; ++*p; return v; }
static int get(int *p, int n) { int v = 0; while (n--) v = v * 2 + bit(p); return v; }
static int gets(int *p, int t, int old) { int c = 0; while (c < 4 && bit(p)) c++; return c == 4 ? get(p, 6) : likely[t][old][cbase[t][c] + get(p, cbits[t][c])]; }
static int decode(int at, u32 *w) { /* as game/render.c */
    u32 a[LONGEST + 1]; int na = 0, n = out[at * 2] & 0xFFF, p = (at * 2 + 2) * 16, i = 0, j = 0, last = -1, lastm = 0, width = 0, was = MOVED;
    if (out[at * 2 + 1]) na = decode(out[at * 2 + 1], a);
    while (na > 1 << width) width++;
    while (i < n) {
        int kind;
        if (j >= na) kind = bit(&p) ? 3 : 4;
        else { char got[8] = ""; int m = 0; for (kind = 5; kind == 5;) { got[m++] = '0' + bit(&p); for (kind = 0; kind < 5 && strcmp(got, opcode[was][kind]); kind++) {} } was = kind; }
        if (kind == 0) w[i] = a[j++];
        else if (kind == 1) { int x = a[j++]; w[i] = x & 0xFFFF | gets(&p, 0, x >> 16) << 16; }
        else if (kind == 2) { j++; continue; }
        else if (kind == 4) { int x = a[get(&p, width)]; w[i] = x & 0xFFFF | gets(&p, 1, x >> 16) << 16; }
        else {
            int id = !bit(&p) ? last + 1 + get(&p, 3) : !bit(&p) ? last + 9 + get(&p, 5) : !bit(&p) ? last + 41 + get(&p, 8) : get(&p, 12), m = gets(&p, 1, lastm);
            w[i] = id | m << 16;
        }
        lastm = w[i] >> 16; last = w[i++] & 0xFFFF;
    }
    return n;
}

/* 32: below the water, so not seen from above it; 16: a water surface like that */
/* a river that the original draws from above only (Metal Cap Cavern's): level, and longer than any floor at a water's height */
static int river(int i) { u16 *w = (u16 *) (P + 24 * i); int k, a = 32767, b = -32768; for (k = 0; k < (P[24 * i] & 15); k++) { int z = V[w[4 + k] / 8 * 4 + 2]; if (z < a) a = z; if (z > b) b = z; } return b - a > 8000; }
static int surface(int i) { u16 *w = (u16 *) (P + 24 * i); int k; if ((P[24 * i] & 128 || river(i)) && w[2] == 16384) for (k = 0; k < water[0]; k++) if (water[1 + 6 * k] < 50 && water[6 + 6 * k] == V[w[4] / 8 * 4 + 1]) return 1; return 0; }
static int under(int i) {
    static int h = -99999; int j, k, m, n = P[24 * i] & 15; u16 *w = (u16 *) (P + 24 * i); double x = 0, z = 0, most = 0;
    if (h == -99999) for (h = -99998, j = 0; j < np; j++) if (P[24 * j] && surface(j)) { /* the largest water's height */
        u16 *q = (u16 *) (P + 24 * j); double a = 0; int c = P[24 * j] & 15;
        for (k = 0; k < c; k++) { short *p = V + q[4 + k] / 2, *o = V + q[4 + (k + 1) % c] / 2; a += (double) p[0] * o[2] - (double) p[2] * o[0]; }
        if (a < 0) a = -a;
        if (a > most) most = a, h = V[q[4] / 2 + 1];
    }
    if (h == -99998) return 0;
    if (surface(i)) return V[w[4] / 2 + 1] == h ? 16 : 0;
    for (k = 0; k < n; k++) { short *p = V + w[4 + k] / 2; if (p[1] > h) return 0; x += p[0]; z += p[2]; }
    x /= n; z /= n;
    for (j = 0; j < np; j++) if (P[24 * j] && surface(j)) {
        u16 *q = (u16 *) (P + 24 * j); int c = P[24 * j] & 15, a = 0, b = 0;
        if (V[q[4] / 2 + 1] != h || (R[2 * i] && R[2 * i] != R[2 * j])) continue;
        for (m = 0; m < c; m++) { short *p = V + q[4 + m] / 2, *o = V + q[4 + (m + 1) % c] / 2; if ((o[0] - p[0]) * (z - p[2]) - (o[2] - p[2]) * (x - p[0]) > 0) a = 1; else b = 1; }
        if (!a || !b) return 32;
    }
    return 0;
}

/* Polygons that come one after the other as new ones get numbers one after the other: LEVEL.order, for the next time. From the lists as they are now */
static void renumber(const int *source, int n) { /* source: by number, which of .polys0 */
    typedef struct { int o, w; } E; int i, j, k, m = 0, *w = calloc(n * n, 4), *deg = calloc(n + 1, 4), *at = malloc(4 * n), *of = malloc(4 * n); E *e; unsigned rnd = 1; long t, gain = 0, steps = getenv("STEPS") ? atol(getenv("STEPS")) : 40000000; double heat;
    for (i = 0; i < nl; i++) { static char in[POLYS]; const struct List *b = &L[i], *a = b->parent < 0 ? 0 : &L[b->parent]; memset(in, 0, sizeof in); if (a) for (j = 0; j < a->n; j++) in[a->w[j] & 0xFFFF] = 1;
        for (j = 1; j < b->n; j++) { int x = b->w[j - 1] & 0xFFFF, y = b->w[j] & 0xFFFF; if (!in[y] && x < n && y < n) w[x * n + y]++; } }
    for (i = 0; i < n; i++) for (j = 0; j < n; j++) if (w[i * n + j]) deg[i]++, deg[j]++;
    for (i = k = 0; i <= n; i++) { int d = i < n ? deg[i] : 0; deg[i] = k; k += d; }
    e = malloc((k + 1) * sizeof(E)); { int *p = malloc(4 * n); memcpy(p, deg, 4 * n); for (i = 0; i < n; i++) for (j = 0; j < n; j++) if ((m = w[i * n + j])) { e[p[i]].o = j; e[p[i]++].w = m; e[p[j]].o = i; e[p[j]++].w = -m; } }
    for (i = 0; i < n; i++) at[i] = of[i] = i;
#define LONG(d) ((d) >= 1 && (d) < 9 ? 4 : (d) >= 9 && (d) < 41 ? 7 : (d) >= 41 && (d) < 297 ? 11 : 15)
    for (t = 0; t < steps && n > 2; t++) { /* two change places */
        int a, b, d = 0, pa, pb; rnd = rnd * 1664525 + 1013904223;
        a = (rnd >> 8) % n; rnd = rnd * 1664525 + 1013904223;
        if (deg[a] == deg[a + 1]) continue;
        { E *q = &e[deg[a] + (rnd >> 8) % (deg[a + 1] - deg[a])]; int near; rnd = rnd * 1664525 + 1013904223; near = 1 + (rnd >> 10) % 8; b = at[q->o] + (q->w < 0 ? near : -near); if (b < 0 || b >= n) continue; b = of[b]; }
        if (a == b) continue;
        pa = at[a]; pb = at[b];
        for (k = deg[a]; k < deg[a + 1]; k++) { int o = e[k].o, v = e[k].w, q = o == b ? pa : at[o]; d += v > 0 ? v * (LONG(q - pb) - LONG(at[o] - pa)) : -v * (LONG(pb - q) - LONG(pa - at[o])); }
        for (k = deg[b]; k < deg[b + 1]; k++) { int o = e[k].o, v = e[k].w; if (o == a) continue; d += v > 0 ? v * (LONG(at[o] - pa) - LONG(at[o] - pb)) : -v * (LONG(pa - at[o]) - LONG(pb - at[o])); }
        heat = (getenv("HEAT") ? atof(getenv("HEAT")) : 40.) * (1 - (double) t / steps) * (1 - (double) t / steps);
        rnd = rnd * 1664525 + 1013904223;
        if (d <= 0 || d < heat * -log(((rnd >> 8) + 1) / 16777217.)) { at[a] = pb; at[b] = pa; of[pb] = a; of[pa] = b; gain -= d; }
    }
    { FILE *f = create("order"); for (i = 0; i < n; i++) fwrite(&source[of[i]], 4, 1, f); fclose(f); }
    printf("%s: other numbers, %ld KB less\n", name, gain >> 13);
    free(w); free(deg); free(at); free(of); free(e);
}

int main(int argc, char **argv) {
    int *order, *source;
    int i, j, k, n, *raw, *q, *map, *mapv, *wet, wets; FILE *fm, *fr, *f; long before = 0, longest = 0, depth = 0; int rawn, av = 0, ap = 0, at = 0; if (getenv("LOOSE")) loose = atoi(getenv("LOOSE"));
    dir = argv[1]; name = argv[2];
    { FILE *q = fopen("tools/sixths.bin", "rb"); if (!q || fread(likely, 1, 2048, q) != 2048) { perror("tools/sixths.bin"); return 1; } fclose(q); }
    { char *d = dir; dir = argv[3]; water = load("water", &n); dir = d; }
    raw = load("raw", &rawn); memcpy(head, raw, 32); ncells = head[5] * head[6] * head[7]; cell = raw + 8; q = cell + ncells; nl = *q++;
    L = calloc(nl, sizeof(*L)); for (i = 0; i < nl; i++) { L[i].n = *q++; L[i].w = (u32 *) q; q += L[i].n; before += L[i].n * 2 + 2; if (L[i].n > longest) longest = L[i].n; }
    P = load("polys0", &n); np = n / 24; V = load("verts0", &n); nv = n / 8; M = load("maps0", &n); R = load("rooms0", &n);
    if (!getenv("ASIS")) { int en, *e = load("edges", &en); for (i = 0; i < nl; i++) { /* they are in the lists' order, so from the end */
        int m = *e++; u16 *p = (u16 *) e; u64 (*s)[12] = L[i].after = calloc(L[i].n, sizeof(*s)); if (L[i].n > 767) { printf("%s: a list of %d\n", name, L[i].n); return 1; }
        for (j = 0; j < m; j++) s[p[2 * j]][p[2 * j + 1] >> 6] |= 1ull << (p[2 * j + 1] & 63);
        for (j = L[i].n - 1; j >= 0; j--) for (k = j + 1; k < L[i].n; k++) if (HAS(s[j], k)) for (n = 0; n < 12; n++) s[j][n] |= s[k][n];
        e += m; } }
    if (longest > LONGEST) { printf("%s: a list of %ld\n", name, longest); return 1; }
    /* what is seen from somewhere, and its corners */
    map = calloc(np, 4); mapv = calloc(nv, 4); wet = calloc(nv, 4); wets = !strcmp(name, "wdw") || !strcmp(name, "wdw2") || !strcmp(name, "jrb2") || !strcmp(name, "castle_inside3") || !strcmp(name, "castle_grounds");    /* their water sinks or rises: it has corners of its own (game/render.c, render_water) */
    for (i = 0; i < nl; i++) for (j = 0; j < L[i].n; j++) map[L[i].w[j] & 0xFFFF] = 1;
    for (i = 0; i < np; i++) if (map[i]) for (k = 0; k < (P[24 * i] & 15); k++) (wets && surface(i) ? wet : mapv)[((u16 *) (P + 24 * i + 8))[k] / 8] = 1;
    for (i = 0; i < np; i++) if (P[24 * i] == 0 && (P[24 * LEAD(i)] || LEAD(LEAD(i)) != LEAD(i) || (map[i] && LEAD(i) != i))) { printf("%s: FAILED picture %d has no leader\n", name, i); return 1; }
    f = create("verts"); for (i = 0; i < nv; i++) if (mapv[i]) { mapv[i] = av++ * 8; fwrite(V + 4 * i, 2, 4, f); }
    for (i = 0; i < nv; i++) if (wet[i]) { wet[i] = av++ * 8; fwrite(V + 4 * i, 2, 4, f); }
    for (i = 0; i < np; i++) if (P[24 * i] == 0 && map[i] && LEAD(i) == i) for (k = -1; k < np; k++) if (j = k < 0 ? i : k, k != i && P[24 * j] == 0 && LEAD(j) == i) { u16 *w = (u16 *) (P + 24 * j), q[4] = { w[1], w[2], w[3], 0 }; fwrite(q, 2, 4, f); av++; } /* the flat pictures' places, last */
    fclose(f);
    order = malloc(4 * np); source = malloc(4 * np); for (i = 0; i < np; i++) order[i] = i;
    { char p[400]; FILE *q; int m = 0; sprintf(p, "%s/%s.order", dir, name); for (i = 0; i < np; i++) m += map[i] && P[24 * i];
      if (!getenv("ASIS") && (q = fopen(p, "rb"))) { int *o = malloc(4 * np), c = fread(o, 4, np, q); fclose(q); char *had = calloc(np, 1); /* of these polygons, each once? */
        for (i = 0; i < c && c == m; i++) if (o[i] < 0 || o[i] >= np || !map[o[i]] || !P[24 * o[i]] || had[o[i]]++) c = -1;
        if (c == m) { for (i = 0; i < np; i++) if (!had[i]) o[c++] = i; order = o; } } }
    f = create("polys"); fm = create("maps"); fr = create("rooms"); /* 2 bytes for each polygon: see tools/build_world.c */
    for (j = 0; j < np; j++) if (i = order[j], map[i] && P[24 * i]) {
        unsigned char r[24]; u16 *w = (u16 *) r; memcpy(r, P + 24 * i, 24); source[ap] = i; map[i] = ap++;
        if ((r[0] & 128 || river(i)) && w[2] == 16384) for (k = 0; k < water[0]; k++) if (water[1 + 6 * k] < 50 && water[6 + 6 * k] == V[w[4] / 8 * 4 + 1]) r[0] |= 64; /* Mario is seen through it */
        r[0] |= under(i);
        for (k = 0; k < (r[0] & 15); k++) w[4 + k] = (wets && surface(i) ? wet : mapv)[w[4 + k] / 8];
        if (w[11]) { /* pieces of one plane whose texture goes on have one map: the renderer keeps its sums */
            static short own[4096][14]; short n[14]; int m;
            memcpy(n, M + w[11] - 1, 20); n[10] = w[1]; n[11] = w[2]; n[12] = w[3]; n[13] = w[8];
            for (m = 0; m < at; m++) {
#define NEAR(k, d) (abs((short) (own[m][k] - n[k])) <= (d))
                for (k = 0; k < 6 && NEAR(k, 1); k++) {}
                if (k == 6 && NEAR(6, 96) && NEAR(7, 96) && n[8] == own[m][8] && NEAR(10, 2) && NEAR(11, 2) && NEAR(12, 2) && NEAR(13, 1)) break;
            }
            if (m == at) { memcpy(own[at++], n, 28); fwrite(n, 1, 20, fm); }
            w[11] = 1 + 20 * m;
        }
        w[9] = w[11]; fwrite(r, 1, 20, f); /* struct Poly in game/render.c */ fwrite(R + 2 * i, 1, 2, fr);
    }
    fclose(f); fclose(fm); firstmark = ap;
    /* the flat pictures have the numbers after the polygons', and no records; in .rooms 12 bytes: room, 255, x, y, z, kind, object */
    for (i = 0; i < np; i++) if (P[24 * i] == 0 && map[i] && LEAD(i) == i) for (map[i] = ap, k = -1; k < np; k++) if (j = k < 0 ? i : k, k != i && P[24 * j] == 0 && LEAD(j) == i) { u16 *w = (u16 *) (P + 24 * j), q[6] = { R[2 * j] | 0xFF00, w[1], w[2], w[3], P[24 * j + 1] | (j != i) << 8, w[4] }; fwrite(q, 2, 6, fr); ap++; } /* those after it with 256 are drawn with it */
    fclose(fr);
    if (ap > POLYS || av > CORNERS) { printf("%s: %d polygons, %d corners: more than the renderer has room for\n", name, ap, av); return 1; }
    for (i = 0; i < nl; i++) for (j = 0; j < L[i].n; j++) L[i].w[j] = map[L[i].w[j] & 0xFFFF] | L[i].w[j] & 0xFFFF0000;
    {   /* which list each is like: the cheapest tree, DEPTH deep at most */
        int m = nl, *best = malloc(4 * m), *dep = calloc(m, 4), *by = calloc(m + 1, 4), *where = malloc(4 * ncells); char *done = calloc(m, 1); struct List *l = L; double *key = malloc(8 * m); long total = 0;
        out[0] = 0;
        for (i = 0; i < ncells; i++) by[cell[i] + 1]++;
        for (i = 0; i < m; i++) by[i + 1] += by[i];
        for (i = ncells - 1; i >= 0; i--) where[--by[cell[i] + 1]] = i;
        for (i = 0; i < m; i++) { l[i].parent = -1; best[i] = code(0, &l[i], 0); key[i] = (getenv("ROOT") ? atof(getenv("ROOT")) : 300) + best[i]; }
        {   /* the first is one in the middle: from there the ways to all are short */
            int *far = malloc(4 * m), *todo = malloc(4 * m), s, n, r, least = 1 << 30, mid = 0, t, start = getenv("START") ? atoi(getenv("START")) : 0; long sum, small = 1L << 60;
            for (s = 0; s < m; s++) {
                for (i = 0; i < m; i++) far[i] = -1;
                far[s] = 0; todo[0] = s; n = 1; sum = 0;
                for (r = 0; r < n; r++) for (sum += far[todo[r]], i = by[todo[r] + 1]; i < (todo[r] + 2 <= m ? by[todo[r] + 2] : ncells); i++) { int c = where[i], x = c % head[5], zz = c / head[5] % head[7], y = c / head[5] / head[7], dx, dy, dz;
                    for (dy = -1; dy <= 1; dy++) for (dz = -1; dz <= 1; dz++) for (dx = -1; dx <= 1; dx++) { int X = x + dx, Y = y + dy, Z = zz + dz, o;
                        if (X < 0 || Y < 0 || Z < 0 || X >= head[5] || Y >= head[6] || Z >= head[7]) continue;
                        o = cell[(Y * head[7] + Z) * head[5] + X]; if (far[o] < 0) far[o] = far[todo[r]] + 1, todo[n++] = o; } }
                sum += (long) (m - n) * 1000;
                if (sum < small) small = sum, mid = s;
            }
            if (start == 1) for (mid = i = 0; i < m; i++) if (best[i] < best[mid]) mid = i;
            if (start > 1) mid = start % m;
            key[mid] = 0; free(far); free(todo);
        }
        for (k = 0; k < m; k++) {
            int b = -1; for (i = 0; i < m; i++) if (!done[i] && (b < 0 || key[i] < key[b])) b = i;
            done[b] = 1; nout += nout & 1; l[b].at = nout / 2; out[nout++] = l[b].n ; out[nout++] = l[b].parent < 0 ? 0 : l[l[b].parent].at; nbit = 0; total += best[b]; depth += dep[b];
            { u32 w[LONGEST + 1]; like(l[b].parent < 0 ? 0 : &l[l[b].parent], &l[b], w); memcpy(l[b].w, w, l[b].n * 4); }
            code(l[b].parent < 0 ? 0 : &l[l[b].parent], &l[b], 1);
            if (dep[b] < DEPTH) for (i = by[b + 1]; i < (b + 2 <= m ? by[b + 2] : ncells); i++) { int c = where[i], x = c % head[5], zz = c / head[5] % head[7], y = c / head[5] / head[7], dx, dy, dz;
                for (dy = -1; dy <= 1; dy++) for (dz = -1; dz <= 1; dz++) for (dx = -1; dx <= 1; dx++) { int X = x + dx, Y = y + dy, Z = zz + dz, o, c;
                    if (X < 0 || Y < 0 || Z < 0 || X >= head[5] || Y >= head[6] || Z >= head[7]) continue;
                    o = cell[(Y * head[7] + Z) * head[5] + X]; if (done[o]) continue;
                    c = code_like(&l[b], &l[o]); if (c + STEP * dep[b] < key[o]) { best[o] = c; key[o] = c + STEP * dep[b]; l[o].parent = b; dep[o] = dep[b] + 1; } } }
        }
        if (nout > 131072) { printf("%s: lists too long, %d KB\n", name, nout >> 9); return 1; }
        for (i = 0; i < m; i++) { u32 w[LONGEST + 1]; if (decode(l[i].at, w) != l[i].n || memcmp(w, l[i].w, l[i].n * 4)) { printf("%s: list %d does not come back\n", name, i); return 1; } }
        if (getenv("RENUMBER")) renumber(source, firstmark);
        printf("%-16s %4d corners, %d polygons (of %d, %d); %d lists, longest %ld, %ld KB -> %d KB, mean depth %.1f; same %ld sixths %ld gone %ld new %ld moved %ld\n",
               name, av, ap, nv, np, m, longest, before >> 10, nout >> 9, depth / (double) m, kinds[0], kinds[1], kinds[2], kinds[3], kinds[4]);
    }
    f = create("pvs"); fwrite(out, 2, nout, f); fclose(f);
    f = create("cells"); for (i = 0; i < 8; i++) { u16 v = head[i]; fwrite(&v, 2, 1, f); } for (i = 0; i < ncells; i++) { u16 v = L[cell[i]].at; fwrite(&v, 2, 1, f); } fclose(f);
    return 0;
}
