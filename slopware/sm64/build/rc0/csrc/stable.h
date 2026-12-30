/* stable.h: qsort as on the PC (glibc's keeps equal ones in their order; Emscripten's does not) */
#ifndef STABLE_H
#define STABLE_H
#include <stdlib.h>
#include <string.h>
static void stable_part(char *b, size_t n, size_t s, int (*cmp)(const void *, const void *), char *t)
{
    if (n < 2) return;
    size_t m = n / 2; stable_part(b, m, s, cmp, t); stable_part(b + m * s, n - m, s, cmp, t);
    char *p = b, *q = b + m * s, *o = t; size_t i = m, j = n - m;
    while (i && j) if (cmp(p, q) <= 0) { memcpy(o, p, s); o += s; p += s; i--; } else { memcpy(o, q, s); o += s; q += s; j--; }
    if (i) memcpy(o, p, i * s);
    memcpy(b, t, (n - j) * s);
}
static void stable_sort(void *b, size_t n, size_t s, int (*cmp)(const void *, const void *))
{
    char *t = malloc(n * s + 1); if (!t) abort(); stable_part(b, n, s, cmp, t); free(t);
}
#define qsort stable_sort
#endif
