/* sa1/fixed.S against test/fixed_pc.c: test/fx.sh. Blocks of 128 operations; the first wrong ones are shown on a second run */
#ifdef ON_PC
#include <stdio.h>
#include <stdlib.h>
static void hex(unsigned v, int n) { printf("%0*x", n, v); }
static void ch(int c) { putchar(c); }
#else
static void hex(unsigned v, int n) { while (n--) DEBUG_PORT(0) = "0123456789abcdef"[v >> (4 * n) & 15]; }
static void ch(int c) { DEBUG_PORT(0) = c; }
#endif
int fx_mul(int, int); int fx_div(int, int); int fx_sqrt(int);
static unsigned seed = 1;
static unsigned rnd(void) { return seed = seed * 1664525u + 1013904223u; }
static int number(void) { /* all sizes, some of them round */
    unsigned r = rnd() >> 7, s = r & 31, v = (rnd() & 0x7FFFFFFF) >> s;
    if (!(r >> 5 & 7)) v &= 0x7FFF0000;
    if (!(r >> 8 & 31)) v = (v & 0xFFFF0000) | 0xFFFF;
    return r >> 13 & 1 ? -(int) v : (int) v;
}
int main(void) {
    int n, k, i;
#ifdef SHOW
    static const int show[] = { SHOW };
#endif
    for (n = 0; n < 512; n++) {
        unsigned h = 0;
        for (i = 0; i < 128; i++) {
            int a = number(), b = number(), r;
            k = n % 3;
            r = k == 0 ? fx_mul(a, b) : k == 1 ? fx_div(a, b) : fx_sqrt(a);
            h = (h << 5 | h >> 27) ^ r;
#ifdef SHOW
            if (n == show[0] || n == show[1]) { ch('s'); hex(k, 1); ch(' '); hex(a, 8); ch(' '); hex(b, 8); ch(' '); hex(r, 8); ch('\n'); }
#endif
        }
        ch('b'); hex(n, 4); ch(' '); hex(h, 8); ch('\n');
    }
#ifndef ON_PC
    { const char *s = "FATAL done\n"; while (*s) DEBUG_PORT(0) = *s++; }
#endif
    return 0;
}
