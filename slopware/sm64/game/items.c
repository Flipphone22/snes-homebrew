/* What a level has in RAM: tools/squeeze.c, tools/crunch.c */
#include "rom.h"
#include "items.h"
#include "render.h"
#ifndef ON_PC
#include "shared.h"
#endif
const u8 *gItems[ITEMS];

/* A part of a level, to where it belongs, with tools/crunch.c's tables */
#define TABLES 0x417000         /* behind Mario's rows of the second picture; only while a level is loaded */
static u8 sTables;              /* 1 + whose they are */
static __attribute__((noinline)) void tables(u8 kind) { /* they are read from here: every other byte would come from another bank */
    const u16 *l = (const u16 *) ROM(ROM_CODES + (u32) (u16) (kind * 3584u));
    u16 *to = (u16 *) ROM(TABLES), i;
    if (sTables == kind + 1) return;
#ifndef ON_PC
    while (MARIO_DONE != MARIO_REQ) {}          /* what the SNES still makes comes there too */
#endif
    sTables = kind + 1;
    for (i = 0; i < 1792; i++) to[i] = l[i];
}
#ifdef ON_PC
static void unpack(const u8 *p, u8 *o) {
    static const u16 lbase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const u8 lextra[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    const u16 *codes = (const u16 *) ROM(TABLES);
    int at = 1, back = 1;
#define NEXT(n) ((p[at >> 3] | p[(at >> 3) + 1] << 8 | p[(at >> 3) + 2] << 16) >> (at & 7) & ((1 << (n)) - 1))
#define SYMBOL(t) { v = codes[(t) + NEXT(9)]; if (v >= 0xC000) v = codes[1024 + (v & 0x3FFF) / 2 + (NEXT(12) >> 9)]; at += v >> 8 & 15; }
    for (;;) {
        u16 v; int n, d;
        SYMBOL(0)
        if (v < 0x8000) { *o++ = v; continue; }
        if (!(v & 255)) return;
        v = (v & 255) - 1; n = lbase[v] + NEXT(lextra[v]); at += lextra[v];
        SYMBOL(512)
        d = v & 255;
        if (d < 2) back = d + 1;
        else if (d < 32) { back = ((2 + (d & 1)) << (d / 2 - 1)) + 1 + NEXT(d / 2 - 1); at += d / 2 - 1; }
        for (; n--; o++) *o = o[-back];
    }
}
#else
void unpack(void);
void texture_words_go(void);
#define FROM (*(volatile u32 *) 0x000080)
#define TO (*(volatile u32 *) 0x000084)
#endif
static const u8 *unpack_to(const u8 *p) {
    const u8 *b = p + 6;
    tables(p[3]);
#ifdef ON_PC
    unpack(b, (u8 *) ROM(p[0] | (u32) p[1] << 8 | (u32) p[2] << 16));
#else
    volatile u16 *table = (volatile u16 *) 0x000088;
    FROM = (u32) b; TO = p[0] | (u32) p[1] << 8 | (u32) p[2] << 16;
    table[0] = (u16) TABLES; table[1] = (u16) TABLES + 1024; table[2] = (u16) TABLES + 2048;
    unpack();
#endif
    return b + (p[4] | (u16) p[5] << 8);
}

#ifdef ON_PC
static void texture_words(const u8 *four, int n, const u8 *colors, u8 *to, int step, int down) { /* n x n texels, two in a byte, each four times */
    int x, y;
    for (y = 0; y < n; y++) for (x = 0; x < n; x++) {
        int k = y * n + x, c = colors[four[k >> 1] >> (k & 1) * 4 & 15];
        to[y * down + x * step] = to[y * down + x * step + 256] = to[y * down + x * step + 0x8000] = to[y * down + x * step + 0x8100] = c;
    }
}
#else
static void texture_words(const u8 *four, int n, const u8 *colors, u8 *to, int step, int down) {
    FROM = (u32) four; TO = (u32) colors; *(volatile u16 *) 0x000088 = (u32) to; *(volatile u16 *) 0x00008A = n; *(volatile u16 *) 0x00008C = step; *(volatile u16 *) 0x00008E = down;
    texture_words_go();
}
#endif

/* The level's textures, to bank 42, 32, 16, 8 and 4 texels wide: tools/build_world.c's LEVEL.tex. A texel's place is v's highest bits (of 7) << 8 | u's
 * (of 8), and in the bits that they leave the texture's, but 8 and 15: all is there four times, so that two places in a line can be added.
 * render_slots: where, for each of the four; FFFF: not */
#ifdef ON_PC
u16 render_slots[64][4];
#endif
const u8 *there(u32 a) { /* what is only needed now can be in any megabyte: tools/pack.py. 0: always there */
    u8 b = a >> 24;
#ifdef ON_PC
    if (b) pc_block(b);
#else
    if (b && BLOCK != b) { BLOCK_REQ = b; while (BLOCK != b) {} }
#endif
    return ROM(a & 0xFFFFFF);
}
/* The texts are read in a moment while a level is there: then its own megabyte must come back at once */
u8 gBlock;                       /* the level's: game/collision.c */
const u8 *texts(void) { return there(ROM_TALK); }
void texts_done(void) { there((u32) gBlock << 24); }
static void load_textures(const u8 *p) {
    static const u32 packs[] = ROM_TEXTURES_ALL;
    const u16 *at = ROM(ROM_TEXTUREAT);          /* tools/pack.py: where in its pack each is */
    int n = p[0], whole = 16 - ((n + 3) >> 2) - ((n + 15) >> 4) - (n > 0), i, first, second, third;
    if (whole > n) whole = n;
    first = whole; second = whole + ((n + 3) >> 2); third = second + ((n + 15) >> 4);
    for (p += 2, i = 0; i < n; i++, p += 18) {
        const u8 *four = ROM(0x430800);         /* 32, 16, 8, 4 texels wide, 4 bits each */
        u16 *s = render_slots[i], id = p[0] | p[1] << 8;
        unpack_to(there(packs[id >> 6]) + at[id]);
#define PLACE(k) (((k) & 7) | ((k) & 8) << 6)
#define PART(k, bit) (((k) & 1) << (bit) | ((k) & 2) << ((bit) + 6))
        s[0] = i < whole ? PLACE(i) : 0xFFFF;
        s[1] = PLACE(first + (i >> 2)) | PART(i, 3);
        s[2] = PLACE(second + (i >> 4)) | PART(i >> 2, 3) | PART(i, 4);
        s[3] = PLACE(third) | PART(i >> 4, 3) | PART(i >> 2, 4) | PART(i, 5);
        if (i < whole) texture_words(four, 32, p + 2, (u8 *) ROM(0x420000) + s[0], 8, 0x400);
        texture_words(four + 512, 16, p + 2, (u8 *) ROM(0x420000) + s[1], 16, 0x800);
        texture_words(four + 640, 8, p + 2, (u8 *) ROM(0x420000) + s[2], 32, 0x1000);
        texture_words(four + 672, 4, p + 2, (u8 *) ROM(0x420000) + s[3], 64, 0x2000);
    }
}

void unpack_there(u32 where) { sTables = 0; unpack_to(there(where)); }         /* one of tools/pages.py's */
/* a sky, where the console takes it from (snes/main.s, sky): before the level's things come there */
void unpack_sky(int k) { static const u32 skies[] = ROM_SKIES_ALL; sTables = 0; unpack_to(there(skies[k])); }

void load_items(int n) {
    static const u32 packs[] = ROM_PACK_ALL, items[ITEMS][ROM_LEVELS] = ROM_ITEMS_ALL;
    const u8 *p;
    int i;
    sTables = 0;
    p = unpack_to(there(packs[n]));
    load_textures((const u8 *) ROM(0x430000));      /* the first; other things come there now */
    there(packs[n]);
    while (p[2]) p = unpack_to(p);
    for (i = 0; i < ITEMS; i++) gItems[i] = ROM(items[i][n]);
}
