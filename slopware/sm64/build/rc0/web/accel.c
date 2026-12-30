/* accel.c: the few loops of the conversion that Python is too slow for. As WebAssembly in the page, as a shared library on the PC */
#include <string.h>
#include "brr.c"
/* MIO0: b at the block; returns the length. out 0: only that */
int mio0(const unsigned char *b, unsigned char *out) {
    unsigned n = b[4] << 24 | b[5] << 16 | b[6] << 8 | b[7], c = b[8] << 24 | b[9] << 16 | b[10] << 8 | b[11], r = b[12] << 24 | b[13] << 16 | b[14] << 8 | b[15], i = 0, bit = 0;
    if (!out) return n;
    while (i < n) {
        if (b[16 + (bit >> 3)] & 0x80 >> (bit & 7)) out[i++] = b[r++];
        else { unsigned v = b[c] << 8 | b[c + 1], l = (v >> 12) + 3, d = (v & 4095) + 1; c += 2; while (l-- && i < n) { out[i] = out[i - d]; i++; } }
        bit++;
    }
    return n;
}
/* VADPCM as tools/sound/samples.py: book: npred times 16 */
int vadpcm(const unsigned char *d, int len, const short *book, int npred, short *out) {
    int i, h, k, j, n = 0, p = 0, q = 0;
    for (i = 0; i + 8 < len; i += 9) {
        int scale = d[i] >> 4; const short *a = book + 16 * ((d[i] & 15) % npred), *b = a + 8; int res[16];
        for (k = 0; k < 16; k++) { int x = d[i + 1 + k / 2] >> (k & 1 ? 0 : 4) & 15; res[k] = ((x ^ 8) - 8) * (1 << scale); }
        for (h = 0; h < 16; h += 8) {
            const int *r = res + h; int o[8];
            for (k = 0; k < 8; k++) { long long s = (long long) a[k] * p + (long long) b[k] * q + ((long long) r[k] << 11); for (j = 0; j < k; j++) s += (long long) b[k - 1 - j] * r[j]; s >>= 11; o[k] = s > 32767 ? 32767 : s < -32768 ? -32768 : (int) s; }
            for (k = 0; k < 8; k++) out[n++] = o[k];
            p = o[6]; q = o[7];
        }
    }
    return n;
}
/* ---- web/fast.py: the sums in numpy's order */
#include <stdlib.h>
#include <math.h>
static double pairwise(const double *a, int n) {      /* numpy's sum of a row */
    if (n < 8) { double r = 0; int i; for (i = 0; i < n; i++) r += a[i]; return r; }
    if (n <= 128) { double r[8], s; int i, j; for (j = 0; j < 8; j++) r[j] = a[j]; for (i = 8; i < n - n % 8; i += 8) for (j = 0; j < 8; j++) r[j] += a[i + j];
        s = ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7])); for (; i < n; i++) s += a[i]; return s; }
    { int h = n / 2; h -= h % 8; return pairwise(a, h) + pairwise(a + h, n - h); }
}
void nearest(const double *p, int n, const double *c, int k, int *a) {
    int i, j; for (i = 0; i < n; i++, p += 3) { double be = INFINITY; int b = 0; for (j = 0; j < k; j++) { double x = p[0] - c[3 * j], y = p[1] - c[3 * j + 1], z = p[2] - c[3 * j + 2], d = x * x + y * y + z * z; if (d < be) { be = d; b = j; } } a[i] = b; }
}
void kmeans(const double *p, const double *w, const double *rw, int n, int k, int rounds, double *c, int *a) {
    double *d = malloc(n * 8), *u = malloc(n * 8); int *o = malloc(n * 4), i, j, m = 0, r, first = 1; for (i = 1; i < n; i++) if (w[i] > w[m]) m = i;
    for (j = 0; j < k; j++) {
        if (j) { double be = -INFINITY; for (i = 0; i < n; i++) { double e = d[i] * rw[i]; if (e > be) { be = e; m = i; } } }
        memcpy(c + 3 * j, p + 3 * m, 24);
        for (i = 0; i < n; i++) { double x = p[3 * i] - c[3 * j], y = p[3 * i + 1] - c[3 * j + 1], z = p[3 * i + 2] - c[3 * j + 2], e = x * x + y * y + z * z; if (!j || e < d[i]) d[i] = e; }
    }
    for (r = 0; r < rounds; r++) {
        nearest(p, n, c, k, a); if (!first && !memcmp(a, o, n * 4)) break; first = 0; memcpy(o, a, n * 4);
        for (j = 0; j < k; j++) { int q = 0; double s[3] = { 0, 0, 0 }, t; for (i = 0; i < n; i++) if (a[i] == j) { u[q++] = w[i]; s[0] += p[3 * i] * w[i]; s[1] += p[3 * i + 1] * w[i]; s[2] += p[3 * i + 2] * w[i]; }
            t = pairwise(u, q); if (t > 0) for (i = 0; i < 3; i++) c[3 * j + i] = s[i] / t; }
    }
    nearest(p, n, c, k, a); free(d); free(u); free(o);
}
void runs(const double *c, const double *a, int n, int m, const double *P, int np, double cost, int *out) {
    int r, x, i, k; double *best = malloc((np + 1) * 8); int *back = malloc((m + 1) * (np + 1) * 4);
    for (r = 0; r < n; r++, c += 3 * m, a += m, out += m) {
        for (i = 0; i <= np; i++) best[i] = i == np ? 0 : cost;
        for (x = 0; x < m; x++) {
            double f = a[x] * 2 < 1 ? a[x] * 2 : 1, g = (.5 - a[x] > 0 ? .5 - a[x] : 0) * 1., o = (a[x] - .42 > 0 ? a[x] - .42 : 0) * 1.;
            if (x) { double ch; k = 0; for (i = 1; i <= np; i++) if (best[i] < best[k]) k = i; ch = best[k] + cost; for (i = 0; i <= np; i++) { int *b = back + x * (np + 1) + i; if (best[i] <= ch) *b = i; else { *b = k; best[i] = ch; } } }
            for (i = 0; i < np; i++) { double d0 = c[3 * x] - P[3 * i], d1 = c[3 * x + 1] - P[3 * i + 1], d2 = c[3 * x + 2] - P[3 * i + 2], y = d0 * .3 + d1 * .59 + d2 * .11; best[i] += (y * y * 1.6 + 1.6 * ((d0 - y) * (d0 - y) + (d2 - y) * (d2 - y))) * f + g; }
            best[np] += o;
        }
        k = 0; for (i = 1; i <= np; i++) if (best[i] < best[k]) k = i;
        for (x = m - 1; x >= 0; x--) { out[x] = k; if (x) k = back[x * (np + 1) + k]; }
    }
    free(best); free(back);
}
static double mod(double a, double b) { double m = fmod(a, b); if (m) { if (m < 0) m += b; } else m = 0; return m; }
static double clip(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
static double least(double a, double b, double c) { return a < b ? a < c ? a : c : b < c ? b : c; }
static double greatest(double a, double b, double c) { return a > b ? a > c ? a : c : b > c ? b : c; }
/* tools/cutouts.py's render: 41 numbers a triangle: corners, face, mid, cull, 3 colours, 3 u v, texture, wide, high, clamps, mode, by its alpha, env, reflection, its length */
void render(const double *R, int nt, const double *px, const double *how, int n, int flat, double *img) {
    double co = how[0], si = how[1], ct = how[2], st = how[3], w = how[4], h = how[5], low = how[6], *zb = malloc(n * n * 8); int i, k, x, y;
    for (i = 0; i < n * n; i++) zb[i] = -1e9;
    for (; nt--; R += 41) {
        double p[3][3], f[3][2], d; const double *col = R + 14, *uv = R + 23, *tx = px + (int) R[29], *env = R + 36, *sh = R[39] >= 0 ? px + (int) R[39] : 0; int tw = R[30], th = R[31], cs = R[32], ctt = R[33], mode = R[34], own = R[35], ns = R[40], x0, x1, y0, y1;
        for (k = 0; k < 3; k++) { const double *q = R + 3 * k; double a, b, c;
            if (R[9]) { const double *m = R + 10; a = m[0] * co + m[2] * si + (q[0] - m[0]); b = m[1] + (q[1] - m[1]); c = m[2] * co - m[0] * si + (q[2] - m[2]); }
            else { a = q[0] * co + q[2] * si; b = q[1]; c = q[2] * co - q[0] * si; if (!flat) { double t = b * ct - c * st; c = b * st + c * ct; b = t; } }
            p[k][0] = a; p[k][1] = b; p[k][2] = c; f[k][0] = (a / w + 1) * n / 2; f[k][1] = (1 - (b - low) / h) * n; }
        d = (f[1][0] - f[0][0]) * (f[2][1] - f[0][1]) - (f[2][0] - f[0][0]) * (f[1][1] - f[0][1]);
        if (d == 0 || (d > 0 && R[13] && !flat)) continue;
        { double a = least(f[0][0], f[1][0], f[2][0]), b = greatest(f[0][0], f[1][0], f[2][0]), c = least(f[0][1], f[1][1], f[2][1]), e = greatest(f[0][1], f[1][1], f[2][1]);
          x0 = (int) (n < a ? n : a) - 2; x1 = (int) (b < 0 ? 0 : b) + 3; y0 = (int) (n < c ? n : c) - 2; y1 = (int) (e < 0 ? 0 : e) + 3; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > n) x1 = n; if (y1 > n) y1 = n; }
        for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) {
            double X = x + .5, Y = y + .5, u = ((X - f[0][0]) * (f[2][1] - f[0][1]) - (f[2][0] - f[0][0]) * (Y - f[0][1])) / d, v = ((f[1][0] - f[0][0]) * (Y - f[0][1]) - (X - f[0][0]) * (f[1][1] - f[0][1])) / d;
            double z, l, c[3], A = 1; int o = y * n + x;
            if (!(u >= -1e-9 && v >= -1e-9 && u + v <= 1 + 1e-9)) continue;
            z = p[0][2] + u * (p[1][2] - p[0][2]) + v * (p[2][2] - p[0][2]); if (!(z > zb[o])) continue;
            l = 1 - u - v; for (k = 0; k < 3; k++) c[k] = l * col[k] + u * col[3 + k] + v * col[6 + k];
            if (mode) { double U = l * uv[0] + u * uv[2] + v * uv[4], V = l * uv[1] + u * uv[3] + v * uv[5]; const double *q; int a, b;
                U = cs ? clip(U, 0, tw - .01) : mod(U, tw); V = ctt ? clip(V, 0, th - .01) : mod(V, th); a = U; b = V; if (a > tw - 1) a = tw - 1; if (b > th - 1) b = th - 1; q = tx + 4 * (b * tw + a);
                if (mode == 1) for (k = 0; k < 3; k++) c[k] = env[k] * q[0]; else if (mode == 2) for (k = 0; k < 3; k++) c[k] = q[k]; else if (mode == 3) for (k = 0; k < 3; k++) c[k] = c[k] + (q[k] - c[k]) * q[3]; else for (k = 0; k < 3; k++) c[k] = c[k] * q[k];
                if (own) A = q[3]; }
            if (!(A > .5)) continue;
            if (sh) { double m = (c[0] + c[1] + c[2]) / 3; int a = clip((m - .25) / .75 * (ns - 1), 0, ns - 1); for (k = 0; k < 3; k++) c[k] = sh[3 * a + k]; } else for (k = 0; k < 3; k++) c[k] = clip(c[k], 0, 1);
            for (k = 0; k < 3; k++) img[4 * o + k] = c[k]; img[4 * o + 3] = 1; zb[o] = z;
        }
    }
    free(zb);
}
void boxes(const double *img, int wide, const int *ys, int H, const int *xs, int W, double *out) {
    int r, x, i, j, k; for (r = 0; r < H; r++) for (x = 0; x < W; x++, out += 4) { double s[3] = { 0, 0, 0 }, a = 0; for (i = ys[r]; i < ys[r + 1]; i++) for (j = xs[x]; j < xs[x + 1]; j++) { const double *q = img + 4 * (i * wide + j); for (k = 0; k < 3; k++) s[k] += q[k] * q[3]; a += q[3]; }
        for (k = 0; k < 3; k++) out[k] = s[k] / (a > 1 ? a : 1); out[3] = a / ((ys[r + 1] - ys[r]) * (xs[x + 1] - xs[x])); }
}
/* tools/lz.py's pack */
static unsigned char *lz_long(unsigned char *o, int n) { while (n >= 255) { *o++ = 255; n -= 255; } *o++ = n; return o; }
static unsigned char *lz_part(unsigned char *o, const unsigned char *lit, int l, int back, int n) {
    int m = back ? n - 4 : 0; *o++ = (l < 15 ? l : 15) << 4 | (m < 15 ? m : 15); if (l > 14) o = lz_long(o, l - 15); memcpy(o, lit, l); o += l; *o++ = back; *o++ = back >> 8; if (m > 14) o = lz_long(o, m - 15); return o; }
static unsigned lz_hash(const unsigned char *b) { return (b[0] | b[1] << 8 | b[2] << 16 | (unsigned) b[3] << 24) * 2654435761u >> 16; }
static int lz_best(const unsigned char *b, int len, const int *last, const int *prev, int i, int *at) {
    int top = 0, tries = 600, j, n;
    *at = 0; for (j = last[lz_hash(b + i)]; j >= 0 && tries; j = prev[j]) { if (memcmp(b + j, b + i, 4)) continue; tries--; n = 4; while (i + n < len && b[j + n] == b[i + n] && n < 20000) n++; if (n > top) { top = n; *at = j; if (n > 200) break; } }
    return top; }
int lz(const unsigned char *b, int len, unsigned char *out) {
    int *last = malloc(65536 * 4), *prev = malloc((len + 4) * 4), i, k, start = 0, j, x; unsigned char *o = out; memset(last, -1, 65536 * 4);
#define LEARN(q) { unsigned h_ = lz_hash(b + (q)); prev[q] = last[h_]; last[h_] = q; }
    for (i = 0; i < len - 4;) { int n = lz_best(b, len, last, prev, i, &j); LEARN(i);
        if (n >= 4) { if (n < 200 && lz_best(b, len, last, prev, i + 1, &x) > n + 1) { i++; continue; } o = lz_part(o, b + start, i - start, i - j, n); for (k = i + 1; k < i + n && k < len - 4; k++) LEARN(k); i += n; start = i; }
        else i++; }
    o = lz_part(o, b + start, len - start, 0, 0); free(last); free(prev); return o - out; }
