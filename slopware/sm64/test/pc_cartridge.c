#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned char all[0x800000];
unsigned char gBwram[0x40000]; /* from 400000 on: tools/squeeze.c's places in it */
unsigned char gRom[0x400000]; /* what the SA-1 sees at C00000 */
__attribute__((constructor)) static void load(void) {
    char p[300]; FILE *f;
    snprintf(p, 300, "%s/sm64sa1/%s/rom.bin", getenv("HOME"), getenv("DATA") ? getenv("DATA") : "data");
    if (!(f = fopen(p, "rb"))) { perror(p); exit(1); }
    fread(all, 1, sizeof all, f); fclose(f);
    memcpy(gRom, all, sizeof gRom);
}
void pc_block(int n) { memcpy(gRom + 0x100000, all + 0x100000 * n, 0x100000); }
