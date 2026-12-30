/* The whole game on the PC: pc_view KEYS FRAMES OUTDIR FIRST STEP: pictures and statistics */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char u8; typedef unsigned short u16; typedef short s16; typedef unsigned int u32; typedef int s32;
#include "../game/game.h"
#include "../game/rom.h"
#include "../game/objects.h"
extern long gSpans, gPixels, gDrawn, gEdges, gConsidered, gVertices, gClip2, gClip3;
const u16 *cell_list(void); void truth(const u8 *, int, const u16 *, int); void truth_report(void);
static u16 *keys; static struct { int at; short p[4]; } put[256]; static int puts_;
static void word(u16 w) { printf(" %04x", w); }
static void script(const char *name, int n) {
    FILE *f = fopen(name, "r"); char l[200]; int a, b, i, q[3]; char k[50];
    keys = calloc(n + 1, 2);
    while (fgets(l, 200, f)) if (sscanf(l, "%d @ %d %d %d %d", &a, &b, &q[0], &q[1], &q[2]) == 5) { put[puts_].at = a; put[puts_].p[0] = b; put[puts_].p[1] = q[0]; put[puts_].p[2] = q[1]; put[puts_++].p[3] = q[2]; } else if (sscanf(l, "%d %d %49s", &a, &b, k) == 3 && l[0] != '#') for (; a <= b && a < n; a++) for (i = 0; k[i]; i++) {
        const char *c = "RLXA><v^S.YB", *p = strchr(c, k[i]); if (p) keys[a] |= 0x10 << (p - c);
    }
    fclose(f);
}
int main(int argc, char **v) {
    int level = atoi(v[6]), n = atoi(v[2]), first = atoi(v[4]), step = atoi(v[5]), i, j, x, y; static u8 pic[WIDTH * HEIGHT]; char p[300]; u16 last = 0; int horizon = HEIGHT / 2; u16 turn = 0;
    static const u8 sky[] = ROM_SKY_ALL; static u8 box[11840 + 200];
#define LEVEL(n) { int k_ = sky[n] & 31; if (k_ < 11) { unpack_sky(k_ - 1); memcpy(box, ROM(0x420000), 11840); } game_level(n); render_level(n); objects_level(n); }
    static const u32 pals[] = ROM_PAL_ALL; long t[8] = { 0 }, m[8] = { 0 };
    { extern int gMock[3]; if (getenv("FINE")) sscanf(getenv("FINE"), "%d,%d,%d", &gMock[0], &gMock[1], &gMock[2]); }
    script(v[1], n);
    game_start(); LEVEL(level)
    for (i = 0; i < n; i++) {
        const u16 *pal;
        long c[8]; u16 h0 = 0, h1 = 0;
        if (keys[i] & ~last & PAD_START) { int to_ = gLevel + 1 < ROM_LEVELS ? gLevel + 1 : 0; LEVEL(to_) }
        pal = ROM(pals[gLevel]);
        last = keys[i]; for (j = 0; j < puts_; j++) if (put[j].at == i) game_place(put[j].p[0], put[j].p[1], put[j].p[2], put[j].p[3]);
        game_step(keys[i]); { int to = game_leaves(); if (to >= 0) { if (to != gLevel) { LEVEL(to) pal = ROM(pals[to]); } game_arrive(); } } game_camera(keys[i]); game_camera_place(); game_pose();
        gSpans = gPixels = gDrawn = gEdges = gConsidered = gVertices = gClip2 = gClip3 = 0;
        render_view(&gView); render_mario(); render_looks(); objects_draw();
        y = horizon; horizon = render_horizon(); /* the last picture's, as in game/main.c */
        { int s = WIDTH * (HEIGHT - y) + SKY_COLUMN(turn), deep = sky[gLevel] >> 5, k = sky[gLevel] & 31; const u8 *b = k < 11 ? box : 0; turn = gView.yaw;
          for (j = 0; j < WIDTH * HEIGHT; j++, s++) pic[j] = deep && s >= WIDTH * 93 ? 240 : 224 | (b ? b[s >> 1] >> (s & 1) * 4 & 15 : 0); }
        render_world(pic); objects_box(pic); { static const char *was; const char *s = objects_text(); if (s && s != was && getenv("TALK")) fprintf(stderr, "%d:\n%s\n", i, s); was = s; }
        if (i % 7 == 0) truth(pic, i, cell_list(), (u32) gView.yaw * 6 >> 16);
        c[0] = gConsidered; c[1] = gDrawn; c[2] = gVertices; c[3] = gEdges; c[4] = gSpans; c[5] = gPixels; c[6] = gClip2; c[7] = gClip3;
        for (j = 0; j < 8; j++) { t[j] += c[j]; if (c[j] > m[j]) m[j] = c[j]; }
        { FILE *f = i ? 0 : fopen(v[7], "wb"); static FILE *all; if (f) all = f; fwrite(pic, 1, sizeof pic, all); fflush(all); } /* tools/differ.py */
        for (j = 0; j < WIDTH * HEIGHT; j += 2) { h0 += pic[j] | pic[j + 1] << 8; h1 += h0; }
        printf("%04x %04x %d %d %d %04x %04x", h0, h1, gView.x, gView.y, gView.z, gView.yaw, gView.pitch);
        objects_log(word);
        printf("\n");
        if (getenv("FOES")) objects_foes(i);
        if (i >= first && (i - first) % step == 0) {
            FILE *f; snprintf(p, 300, "%s/%d-%04d.ppm", v[3], level, i); f = fopen(p, "wb"); fprintf(f, "P6 %d %d 255\n", WIDTH * 2, HEIGHT * 2);
            for (y = 0; y < HEIGHT * 2; y++) for (x = 0; x < WIDTH * 2; x++) { u16 q = pal[pic[y / 2 * WIDTH + x / 2]]; fputc((q & 31) << 3, f); fputc((q >> 5 & 31) << 3, f); fputc((q >> 10 & 31) << 3, f); }
            fclose(f);
        }
    }
    { extern long gFxOverflows; if (gFxOverflows) fprintf(stderr, "%ld overflows\n", gFxOverflows); } fprintf(stderr, "%-12s   mean    max\n", "a frame:");
    for (j = 0; j < 8; j++) fprintf(stderr, "%-12s %6ld %6ld\n", ((const char *[]) { "considered", "drawn", "vertices", "edges", "spans", "pixels", "clipped 2D", "clipped 3D" })[j], t[j] / n, m[j]);
    { extern long gBack, gOutside, gOut[6], gWasted; fprintf(stderr, "a frame: from behind %ld, outside %ld (left %ld right %ld top %ld bottom %ld near %ld), %ld vertices only for these\n", gBack / n, gOutside / n, gOut[0] / n, gOut[1] / n, gOut[2] / n, gOut[3] / n, gOut[4] / n, gWasted / n); }
    { extern long gTexSpans, gTexPairs, gTexPolys, gTexColumns; fprintf(stderr, "textured  a frame: %ld polygons, %ld lines, %ld pairs, %ld columns\n", gTexPolys / n, gTexSpans / n, gTexPairs / n, gTexColumns / n);
      { extern long gLevels[5]; fprintf(stderr, "a frame: %.1f %.1f %.1f %.1f polygons with 32, 16, 8, 4 texels in a row, %.1f too far for them\n", (double) gLevels[0] / n, (double) gLevels[1] / n, (double) gLevels[2] / n, (double) gLevels[3] / n, (double) gLevels[4] / n); } }
    fclose(stdout); stdout = stderr; truth_report();
    return 0;
}
