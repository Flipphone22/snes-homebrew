#include <stdio.h>
#include <stdlib.h>
int ref(int k, const char *in, const char *out);
int raw_read(const char *name, unsigned char *to) { FILE *f = fopen(name, "rb"); int n = fread(to, 1, 30000, f); fclose(f); return n; }
void raw_out(const char *name, int t, const int *v) { static FILE *f; if (!f) f = fopen(name, "w"); fprintf(f, "%d %d %d %d %08x %x %04x %04x %d\n", t, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]); fflush(f); }
int main(int c, char **a) { printf("ref %s: over after %d\n", a[1], ref(atoi(a[1]), a[2], a[3])); return 0; }
