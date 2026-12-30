/* BRR, the SNES's samples: 16 in 9 bytes. Used from Python (ctypes) */
#include <stdlib.h>
static int clamp(int s) { return s > 32767 ? 32767 : s < -32768 ? -32768 : s; }
static int step(int nib, int shift, int filter, int p1, int q) { /* what the DSP makes of a nibble; p1, q: the last two samples */
    int s = (nib << shift) >> 1, p2 = q >> 1;
    if (filter == 1) s += (p1 >> 1) + (-p1 >> 5);
    else if (filter == 2) s += p1 - p2 + (p2 >> 4) + (p1 * -3 >> 6);
    else if (filter == 3) s += p1 - p2 + (p1 * -13 >> 7) + (p2 * 3 >> 4);
    return (short) (clamp(s) * 2);
}
/* n a multiple of 16; loop: the first sample of the loop, or -1. Several ways are followed at once: the best KEEP states after each block */
#define KEEP 12
struct Way { double err; int p1, p2, from; unsigned char b[9]; };
int brr_encode(const float *x, int n, int loop, unsigned char *out) {
    int blocks = n / 16, i, k, f, s, w, j; struct Way *all = calloc((blocks + 1) * KEEP, sizeof *all);
    for (k = 0; k < KEEP; k++) all[k].err = k ? 1e30 : 0;
    for (i = 0; i < blocks; i++) {
        struct Way *in = all + i * KEEP, *to = in + KEEP; int only0 = i == 0 || i * 16 == loop;
        for (k = 0; k < KEEP; k++) to[k].err = 1e30;
        for (w = 0; w < KEEP; w++) if (in[w].err < 1e29) for (f = 0; f < (only0 ? 1 : 4); f++) for (s = 0; s <= 12; s++) {
            struct Way c; int a = in[w].p1, b = in[w].p2, worst; c.err = in[w].err; c.from = w; c.b[0] = s << 4 | f << 2 | (loop >= 0) << 1 | (i == blocks - 1);
            for (j = 1; j < 9; j++) c.b[j] = 0;
            for (j = 0; j < 16; j++) {
                int base = step(0, s, f, a, b), want = (int) x[i * 16 + j], g = (1 << s), nib = g ? (want - base + (want >= base ? g / 2 : -g / 2)) / g : 0, best = 0, bv = 0, t; double be = 1e30;
                for (t = nib - 1; t <= nib + 1; t++) { int q = t < -8 ? -8 : t > 7 ? 7 : t, v = step(q, s, f, a, b); double e = (double) (v - want) * (v - want); if (e < be) { be = e; best = q; bv = v; } }
                c.b[1 + j / 2] |= (best & 15) << (j & 1 ? 0 : 4); c.err += be; b = a; a = bv;
                if (c.err >= to[KEEP - 1].err) break;
            }
            if (j < 16) continue;
            c.p1 = a; c.p2 = b;
            for (worst = KEEP - 1; worst > 0 && to[worst - 1].err > c.err; worst--) to[worst] = to[worst - 1];
            to[worst] = c;
        }
    }
    for (i = blocks, w = 0; i > 0; i--) { struct Way *c = all + i * KEEP + w; for (j = 0; j < 9; j++) out[(i - 1) * 9 + j] = c->b[j]; w = c->from; }
    free(all); return blocks * 9;
}
int brr_decode(const unsigned char *b, int blocks, short *out) {
    int i, j, p1 = 0, p2 = 0;
    for (i = 0; i < blocks; i++) for (j = 0; j < 16; j++) { int h = b[i * 9], n = b[i * 9 + 1 + j / 2] >> (j & 1 ? 0 : 4) & 15, s = h >> 4, v; n = (n ^ 8) - 8; v = step(n, s, h >> 2 & 3, p1, p2); p2 = p1; p1 = v; out[i * 16 + j] = v; }
    return 0;
}
