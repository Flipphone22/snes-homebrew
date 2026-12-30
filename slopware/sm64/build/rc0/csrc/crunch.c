/* On the PC: crunch OUTDIR LEVEL...: compresses tools/squeeze.c's LEVEL.parts to LEVEL.pack, for game/items.c; codes.bin: the tables to read them with.
 * LEVEL.pack: for each part its address (3 bytes), its kind, how many bytes follow (2) and its bits, the lowest of a byte first, the very first is nothing; then 4 bytes of 0.
 * A symbol of the first tree: a byte; 256: the end; more: so many bytes from before, how far back is the second tree's: 32: as the last time.
 * The trees are the same for all levels: for each kind of part a pair (or TREES of them, whichever is better).
 * codes.bin, 1792 words for each kind: 512 and 512 by the next 9 bits: length of the code << 8 | symbol; first tree's from 256 on: 8000 | length << 8 | symbol - 256;
 * longer codes: C000 | where, behind all of these, are 8 more by the 3 bits after them */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <pthread.h>
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32;
#define LITS 288
#define DISTS 33
#define KINDS 15 /* the last: skies (test/world.sh): sky0 to sky9 as levels; and textures, 64 of them as a level; 14: tools/pages.py's */
#define TREES 1
#define LONGEST 12
#define MOST 258
static const u16 lbase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 }; static const u8 lextra[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
static int dbase(int s) { return s < 2 ? s + 1 : ((2 + (s & 1)) << (s / 2 - 1)) + 1; } static int dextra(int s) { return s < 2 ? 0 : s / 2 - 1; }
struct Part { u8 *b; int n, kind, tree, at, level; int *run, *mlen, *mdist, *sdist; double bits[TREES]; long lit[LITS], dist[DISTS]; u8 *out; int nout; } P[1000]; static int nP;
static float lcost[KINDS][TREES][LITS], dcost[KINDS][TREES][DISTS]; static u8 llen[KINDS][TREES][LITS], dlen[KINDS][TREES][DISTS];
static u8 lsym[MOST + 1]; static int dsym(int d) { int s = 0; while (s < 31 && dbase(s + 1) <= d) s++; return s; }

#define WAYS 24
struct Match { u16 len; int dist; };
static struct Match *M[1000]; static u32 *At[1000]; /* only those that there are: 24 for each byte are more than 2 GB */
static void matches(struct Part *p) { /* for each place: the nearest for each length, a few */
    int i, j, k, n = p->n, *prev = malloc((n + 1) * sizeof(int)); static __thread int last[1 << 16]; memset(last, -1, sizeof last);
    struct Match way[WAYS + 1]; u32 m = 0, room = 4 * n + 100; M[p - P] = malloc(room * sizeof(struct Match)); At[p - P] = malloc((n + 2) * sizeof(u32)); if (!M[p - P] || !At[p - P]) { printf("no memory\n"); exit(1); }
    for (i = 0; i + 3 <= n; i++) {
        u32 h = (p->b[i] | p->b[i + 1] << 8 | p->b[i + 2] << 16) * 2654435761u >> 16; int tries = 4000, most = 2, w = 0;
        for (j = last[h]; j >= 0 && tries--; j = prev[j]) if (i + most < n && p->b[j + most] == p->b[i + most]) {
            for (k = 0; k < MOST && i + k < n && p->b[j + k] == p->b[i + k]; k++) {}
            if (k > most) { most = k; if (w == WAYS) { memmove(way, way + 1, (WAYS - 1) * sizeof(struct Match)); w--; } way[w].len = k; way[w++].dist = i - j; if (k == MOST || i + k == n) break; }
        }
        prev[i] = last[h]; last[h] = i;
        At[p - P][i] = m; if (m + w > room) { room += room / 2 + WAYS; if (!(M[p - P] = realloc(M[p - P], room * sizeof(struct Match)))) { printf("no memory\n"); exit(1); } } memcpy(M[p - P] + m, way, w * sizeof(struct Match)); m += w;
    }
    for (; i <= n + 1; i++) At[p - P][i] = m;
    free(prev);
}
struct Bits { u8 *b; int n; };
static void put(struct Bits *o, u32 v, int n) { while (n--) { o->b[o->n >> 3] |= (v & 1) << (o->n & 7); o->n++; v >>= 1; } }
static void codes(const u8 *len, int n, u16 *code) { int l, i, c = 0; for (l = 1; l <= LONGEST; l++) { for (i = 0; i < n; i++) if (len[i] == l) { int r = 0, k; for (k = 0; k < l; k++) r |= (c >> k & 1) << (l - 1 - k); code[i] = r; c++; } c <<= 1; } }
/* the cheapest way with a tree's costs, forward, with the last distance as each place's best way has it; write: also the bits */
static double parse(struct Part *p, int t, int count, int write) {
    int n = p->n, i, k, w; float *cost = malloc((n + 1) * sizeof(float)); int *from = malloc((n + 1) * sizeof(int)), *dist = malloc((n + 1) * sizeof(int)), *rep = malloc((n + 1) * sizeof(int)); const float *L = lcost[p->kind][t], *D = dcost[p->kind][t]; double all;
    for (i = 1; i <= n; i++) cost[i] = 1e30; cost[0] = 0; rep[0] = 1;
#define WAY(len, d, c) { float c_ = c; if (c_ < cost[i + (len)]) { cost[i + (len)] = c_; from[i + (len)] = i; dist[i + (len)] = d; rep[i + (len)] = (d) ? abs(d) : rep[i]; } }
    for (i = 0; i < n; i++) {
        WAY(1, 0, cost[i] + L[p->b[i]]);
        if (i >= rep[i]) { int r = rep[i]; for (k = 0; k < MOST && i + k < n && p->b[i + k] == p->b[i + k - r]; k++) if (k >= 2) WAY(k + 1, -r, cost[i] + L[257 + lsym[k + 1]] + lextra[lsym[k + 1]] + D[32]); }
        k = 3;
        for (w = At[p - P][i]; w < At[p - P][i + 1]; w++) { int d = M[p - P][w].dist, s = dsym(d); float c = cost[i] + D[s] + dextra(s); for (; k <= M[p - P][w].len; k++) WAY(k, d, c + L[257 + lsym[k]] + lextra[lsym[k]]); }
    }
    all = cost[n] + L[256];
    if (count) { memset(p->lit, 0, sizeof p->lit); memset(p->dist, 0, sizeof p->dist); p->lit[256]++; for (i = n; i; i = from[i]) if (!dist[i]) p->lit[p->b[i - 1]]++; else { p->lit[257 + lsym[i - from[i]]]++; p->dist[dist[i] < 0 ? 32 : dsym(dist[i])]++; } }
    if (write) {
        u16 lc[LITS], dc[DISTS]; const u8 *ll = llen[p->kind][t], *dl = dlen[p->kind][t]; int *way = malloc((n + 1) * sizeof(int)), m = 0; struct Bits o; o.b = calloc(n * 2 + 100, 1); o.n = 0; codes(ll, LITS, lc); codes(dl, DISTS, dc); put(&o, 0, 1);
        for (i = n; i; i = from[i]) way[m++] = i;
        while (m--) { i = way[m];
            if (!dist[i]) put(&o, lc[p->b[i - 1]], ll[p->b[i - 1]]);
            else { int len = i - from[i], s = lsym[len], d = dist[i]; put(&o, lc[257 + s], ll[257 + s]); put(&o, len - lbase[s], lextra[s]); if (d < 0) put(&o, dc[32], dl[32]); else { s = dsym(d); put(&o, dc[s], dl[s]); put(&o, d - dbase(s), dextra(s)); } }
        }
        put(&o, lc[256], ll[256]); p->out = o.b; p->nout = (o.n + 7) >> 3; free(way);
    }
    free(cost); free(from); free(dist); free(rep); return all;
}
/* lengths of at most LONGEST: package-merge */
static void lengths(const long *f, int n, u8 *len) {
    static __thread double w[LONGEST][1200]; static __thread short l[LONGEST][1200], r[LONGEST][1200]; int o[LITS], i, j, k, m = n, c[LONGEST], stack[4000], sp;
    for (i = 0; i < n; i++) o[i] = i;
    for (i = 1; i < n; i++) for (j = i; j && f[o[j]] < f[o[j - 1]]; j--) { k = o[j]; o[j] = o[j - 1]; o[j - 1] = k; }
    for (k = 0; k < LONGEST; k++) { int a = 0, b = 0, q = k ? c[k - 1] / 2 : 0; c[k] = 0; while (a < m || b < q) { double x = a < m ? f[o[a]] : 1e300, y = b < q ? w[k - 1][2 * b] + w[k - 1][2 * b + 1] : 1e300; if (x <= y) { w[k][c[k]] = x; l[k][c[k]] = -1; r[k][c[k]++] = o[a++]; } else { w[k][c[k]] = y; l[k][c[k]] = 2 * b; r[k][c[k]++] = 0; b++; } } }
    memset(len, 0, n); sp = 0; for (i = 0; i < 2 * m - 2; i++) { stack[sp++] = (LONGEST - 1) << 16 | i; while (sp) { int e = stack[--sp], q = e >> 16, z = e & 0xFFFF; if (l[q][z] < 0) len[r[q][z]]++; else { stack[sp++] = (q - 1) << 16 | l[q][z]; stack[sp++] = (q - 1) << 16 | (l[q][z] + 1); } } }
}
static int job, phase; static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static void *work(void *x) { (void) x; for (;;) { int i, t, b; pthread_mutex_lock(&mu); i = job++; pthread_mutex_unlock(&mu); if (i >= nP) return 0;
    if (phase == 0) { matches(&P[i]); continue; }
    for (t = 0; t < TREES; t++) P[i].bits[t] = parse(&P[i], t, 0, 0);
    if (phase == 1 || phase == 2) { for (b = 0, t = 1; t < TREES; t++) if (P[i].bits[t] < P[i].bits[b]) b = t; P[i].tree = b; parse(&P[i], b, 1, phase == 2); } } }
#ifdef NOTHREADS
static void all(int ph) { job = 0; phase = ph; work(0); }
#else
static void all(int ph) { pthread_t t[12]; int i; job = 0; phase = ph; for (i = 0; i < 12; i++) pthread_create(&t[i], 0, work, 0); for (i = 0; i < 12; i++) pthread_join(t[i], 0); }
#endif

static int unpack(const u8 *p, const u8 *ll, const u8 *dl, u8 *o) { /* and back, bit by bit */
    u16 lc[LITS], dc[DISTS]; int at = 1, n = 0, rep = 1; codes(ll, LITS, lc); codes(dl, DISTS, dc);
#define BITS(k) ({ int v_ = 0, i_; for (i_ = 0; i_ < (k); i_++, at++) v_ |= (p[at >> 3] >> (at & 7) & 1) << i_; v_; })
#define SYM(len, code, n) ({ int l_, s_ = -1, c_ = 0; for (l_ = 1; s_ < 0; l_++) { c_ |= BITS(1) << (l_ - 1); for (int q_ = 0; q_ < n; q_++) if (len[q_] == l_ && code[q_] == c_) { s_ = q_; break; } } s_; })
    for (;;) { int s = SYM(ll, lc, LITS), k, d; if (s < 256) { o[n++] = s; continue; } if (s == 256) return n; s -= 257; k = lbase[s] + BITS(lextra[s]); d = SYM(dl, dc, DISTS); if (d != 32) rep = dbase(d) + BITS(dextra(d)); while (k--) { o[n] = o[n - rep]; n++; } }
}
int main(int c, char **v) {
    int i, j, k, t, it, raw = 0, packed = 0; char s[500]; FILE *f; static u16 table[KINDS * TREES * 2 * 512 + 8000]; int more = KINDS * TREES * 2 * 512;
    for (i = 3; i <= MOST; i++) { for (k = 28; lbase[k] > i; k--) {} lsym[i] = k; }
    for (i = 2; i < c; i++) { u8 *b; long n; sprintf(s, "%s/%s.parts", v[1], v[i]); if (!(f = fopen(s, "rb"))) { perror(s); return 1; } fseek(f, 0, 2); n = ftell(f); rewind(f); b = malloc(n); fread(b, 1, n, f); fclose(f);
        for (j = 0; j < n; j += 8 + P[nP - 1].n) { struct Part *p = &P[nP++]; p->at = b[j] | b[j + 1] << 8 | b[j + 2] << 16; p->kind = b[j + 3]; p->n = b[j + 4] | b[j + 5] << 8 | b[j + 6] << 16; p->b = b + j + 8; p->level = i; } }
    for (k = 0; k < KINDS; k++) for (t = 0; t < TREES; t++) { for (i = 0; i < LITS; i++) lcost[k][t][i] = i < 256 ? 7 + (t && i > 32) : 7 + (i - 257) * .15; for (i = 0; i < DISTS; i++) dcost[k][t][i] = 5; }
    all(0);
    if (getenv("LENGTHS")) { /* the codes that 9 rounds over all of the game found: each level by itself then */
        if (!(f = fopen(getenv("LENGTHS"), "rb")) || fread(llen, 1, sizeof llen, f) != sizeof llen || fread(dlen, 1, sizeof dlen, f) != sizeof dlen) { printf("no lengths\n"); return 1; } fclose(f);
        for (k = 0; k < KINDS; k++) { for (i = 0; i < LITS; i++) lcost[k][0][i] = llen[k][0][i] ? llen[k][0][i] : 30; for (i = 0; i < DISTS; i++) dcost[k][0][i] = dlen[k][0][i]; }
        all(2);
    } else for (it = 0; it < 9; it++) {
        double sum = 0; all(it == 8 ? 2 : 1);
        for (i = 0; i < nP; i++) sum += P[i].bits[P[i].tree] / 8;
        fprintf(stderr, "%.0f ", sum); if (it == 8) break;
        for (k = 0; k < KINDS; k++) for (t = 0; t < TREES; t++) {
            long l[LITS], d[DISTS]; double sl = 0, sd = 0; for (i = 0; i < LITS; i++) l[i] = i < 286; for (i = 0; i < DISTS; i++) d[i] = 1;
            for (i = 0; i < nP; i++) if (P[i].kind == k && P[i].tree == t) { for (j = 0; j < LITS; j++) l[j] += 8 * P[i].lit[j]; for (j = 0; j < DISTS; j++) d[j] += 8 * P[i].dist[j]; }
            for (i = 0; i < LITS; i++) sl += l[i]; for (i = 0; i < DISTS; i++) sd += d[i];
            lengths(l, LITS, llen[k][t]); lengths(d, DISTS, dlen[k][t]);
            for (i = 0; i < LITS; i++) lcost[k][t][i] = it < 5 ? -log2((l[i] + .1) / sl) : llen[k][t][i] ? llen[k][t][i] : 30; for (i = 0; i < DISTS; i++) dcost[k][t][i] = it < 5 ? -log2(d[i] / sd) : dlen[k][t][i];
        }
    }
    if (getenv("TELL_LENGTHS")) { f = fopen(getenv("TELL_LENGTHS"), "wb"); fwrite(llen, 1, sizeof llen, f); fwrite(dlen, 1, sizeof dlen, f); fclose(f); }
    for (k = 0; k < KINDS; k++) for (t = 0; t < TREES; t++) for (j = 0; j < 2; j++) {
        u16 code[LITS], *to = table + ((k * TREES + t) * 2 + j) * 512; int n = j ? DISTS : LITS; const u8 *len = j ? dlen[k][t] : llen[k][t]; codes(len, n, code);
        for (i = 0; i < n; i++) if (len[i]) { int e = len[i] << 8 | (!j && i >= 256 ? 0x8000 | (i - 256) : i), q;
            if (len[i] <= 9) for (q = code[i]; q < 512; q += 1 << len[i]) to[q] = e;
            else { u16 *first = &to[code[i] & 511]; if (!*first) { *first = 0xC000 | (more - KINDS * TREES * 1024) * 2; more += 8; } for (q = code[i] >> 9; q < 8; q += 1 << (len[i] - 9)) table[KINDS * TREES * 1024 + (*first & 0x3FFF) / 2 + q] = e; } } }
    sprintf(s, "%s/codes.bin", v[1]); f = fopen(s, "wb");
    for (k = 0; k < KINDS; k++) { /* 512 words by the next 9 bits of a length or a byte, 512 of a distance; then what is longer: 8 by the 3 bits after them, in 96 places */
        static u16 t[1792]; int more = 1024, q; u16 code[LITS];
        memset(t, 0, sizeof t);
        for (j = 0; j < 2; j++) {
            const u8 *len = j ? dlen[k][0] : llen[k][0]; u16 *to = t + 512 * j;
            codes(len, j ? DISTS : LITS, code);
            for (i = 0; i < (j ? DISTS : LITS); i++) {
                u16 e = len[i] << 8 | (!j && i >= 256 ? 0x8000 | (i - 256) : i), *first = &to[code[i] & 511];
                if (!len[i]) continue;
                if (len[i] <= 9) { for (q = code[i]; q < 512; q += 1 << len[i]) to[q] = e; continue; }
                if (!*first) { if (more >= 1792) { printf("kind %d: too many long codes\n", k); return 1; } *first = 0xC000 | (more - 1024) << 1; more += 8; }
                for (q = code[i] >> 9; q < 8; q += 1 << (len[i] - 9)) t[1024 + ((*first & 0x3FFF) >> 1) + q] = e;
            }
        }
        fwrite(t, 1, sizeof t, f);
    }
    fclose(f);
    f = 0;
    for (i = 0; i < nP; i++) { struct Part *p = &P[i]; u8 *o = malloc(p->n + 600), h[6] = { p->at, p->at >> 8, p->at >> 16, p->kind * TREES + p->tree, p->nout, p->nout >> 8 };
        if (!getenv("LENGTHS") && (unpack(p->out, llen[p->kind][p->tree], dlen[p->kind][p->tree], o) != p->n || memcmp(o, p->b, p->n))) { printf("%s, part %d: does not come back\n", v[p->level], p->kind); return 1; } free(o);
        if (!i || p->level != p[-1].level) { sprintf(s, "%s/%s.pack", v[1], v[p->level]); f = fopen(s, "wb"); }
        fwrite(h, 1, 6, f); fwrite(p->out, 1, p->nout, f); packed += 6 + p->nout; raw += p->n;
        if (i == nP - 1 || p[1].level != p->level) { fwrite("\0\0\0\0", 1, 4, f); if (ftell(f) > 65535) { printf("%s: too large\n", v[p->level]); return 1; } fclose(f); } }
    printf("%d KB of levels in %d KB\n", raw >> 10, packed >> 10); return 0;
}
