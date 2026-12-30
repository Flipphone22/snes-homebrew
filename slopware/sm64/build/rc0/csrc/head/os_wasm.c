#include <stdint.h>
#include <math.h>
#include <string.h>
typedef float M[4][4];
uintptr_t osVirtualToPhysical(void *p) { return (uintptr_t) p; }
int osRecvMesg(void *a, void *b, int c) { return 0; } void osUnmapTLBAll(void) {} void osCreateMesgQueue(void *a, void *b, int c) {} void osViSwapBuffer(void *a) {} void osViSetSpecialFeatures(unsigned a) {} void osSetEventMesg(int a, void *b, void *c) {} int osPiStartDma() { return 0; } void osMapTLB() {}
unsigned long long osGetTime(void) { static unsigned long long t; return t += 1000; }
int osContStartReadData(void *q) { return 0; } int osContInit(void *q, void *a, void *b) { return 0; }
static void tomtx(M f, int32_t *m) { int i, j; for (i = 0; i < 4; i++) for (j = 0; j < 2; j++) { int32_t a = f[i][2 * j] * 65536.f, b = f[i][2 * j + 1] * 65536.f; m[i * 2 + j] = (a & 0xffff0000) | ((uint32_t) b >> 16); m[8 + i * 2 + j] = ((uint32_t) a << 16) | (b & 0xffff); } }
static void one(M m) { int i; memset(m, 0, sizeof(M)); for (i = 0; i < 4; i++) m[i][i] = 1; }
void guTranslate(int32_t *o, float x, float y, float z) { M m; one(m); m[3][0] = x; m[3][1] = y; m[3][2] = z; tomtx(m, o); }
void guRotate(int32_t *o, float a, float x, float y, float z) { M m; float s, c, t, n = sqrtf(x * x + y * y + z * z); a *= 3.14159265f / 180; s = sinf(a); c = cosf(a); x /= n; y /= n; z /= n; one(m);
    t = (1 - c); m[0][0] = x * x * t + c; m[0][1] = x * y * t + z * s; m[0][2] = x * z * t - y * s; m[1][0] = x * y * t - z * s; m[1][1] = y * y * t + c; m[1][2] = y * z * t + x * s; m[2][0] = x * z * t + y * s; m[2][1] = y * z * t - x * s; m[2][2] = z * z * t + c; tomtx(m, o); }
void guPerspective(int32_t *o, uint16_t *pn, float fovy, float asp, float n, float f, float sc) { M m; float c; int i, j; one(m); fovy *= 3.14159265f / 180; c = cosf(fovy / 2) / sinf(fovy / 2); m[0][0] = c / asp; m[1][1] = c; m[2][2] = (n + f) / (n - f); m[2][3] = -1; m[3][2] = 2 * n * f / (n - f); m[3][3] = 0; for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) m[i][j] *= sc; if (pn) *pn = 65535; tomtx(m, o); }
void guOrtho(int32_t *o, float l, float r, float b, float t, float n, float f, float sc) { M m; int i, j; one(m); m[0][0] = 2 / (r - l); m[1][1] = 2 / (t - b); m[2][2] = -2 / (f - n); m[3][0] = -(r + l) / (r - l); m[3][1] = -(t + b) / (t - b); m[3][2] = -(f + n) / (f - n); for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) m[i][j] *= sc; tomtx(m, o); }
#undef sinf
#undef cosf
float sinf_d(float x) { return (float) sin((double) x); }
float cosf_d(float x) { return (float) cos((double) x); }
