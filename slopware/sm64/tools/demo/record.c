/* record K RAW YAW [REF GAIN]: REF: where the original's own code goes (ref.c): what of rounding adds up on a slide is steered against, GAIN for each unit. demo K of the title in this game, with the original's camera beside it (camlib.c): which way it looked in each step, in 256ths, to YAW */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef unsigned char u8; typedef unsigned short u16; typedef short s16; typedef unsigned int u32; typedef int s32;
#include "../../game/game.h"
#include "../../game/rom.h"
#include "../../game/objects.h"
void cam_start(int k, const int *v); int cam_step(const int *v, int *mode); void side(int *v);
extern u8 gOver;
static int way[4000][3], ways;
static int steer(int t, int x, int y, int z, int gain) { /* how much further to the left he should go */
    int i, b = -1; long long d = 1LL << 60; double vx, vz, l, e;
    for (i = t - 20; i <= t + 20; i++) if (i >= 3 && i < ways - 3) { long long q = (long long) (way[i][0] - x) * (way[i][0] - x) + (long long) (way[i][2] - z) * (way[i][2] - z) + (long long) (way[i][1] - y) * (way[i][1] - y); if (q < d) d = q, b = i; }
    if (b < 0) return 0;
    vx = way[b + 3][0] - way[b - 3][0]; vz = way[b + 3][2] - way[b - 3][2]; l = sqrt(vx * vx + vz * vz); if (l < 60) return 0;
    e = ((way[b][0] - x) * vz - (way[b][2] - z) * vx) / l * gain;
    return e > 0x1800 ? 0x1800 : e < -0x1800 ? -0x1800 : (int) e;
}
int main(int c, char **a) {
    if (c > 5) { FILE *r = fopen(a[4], "r"); char l[200]; while (fgets(l, 200, r)) if (sscanf(l, "%*d %d %d %d", &way[ways][0], &way[ways][1], &way[ways][2]) == 3) ways++; fclose(r); }
    static const u8 levels[] = { 26, 1, 2, 15, 6, 16, 29 };
    static u8 d[70000]; int k = atoi(a[1]), v[32], n, t, mode, held, at = 32768; FILE *f = fopen(a[2], "rb"), *o = fopen(a[3], "wb");
    n = fread(d + 2, 1, 30000, f); fclose(f); d[0] = at & 255; d[1] = at >> 8;
    game_start(); gAct = 1; unpack_sky(0); game_level(levels[k]); render_level(levels[k]); objects_level(levels[k]);
    demo_new(d); side(v); cam_start(k, v); held = 0;
    for (t = 0; ; t++) {
        d[at++] = 1; d[at++] = held; fputc(held, o);
        game_step(0); if (!gDemo) break;
        { int to = game_leaves(); if (to >= 0) { printf("step %d: he leaves for %d\n", t, to); break; } } game_camera(0); game_camera_place(); game_pose();
        side(v);
        { int y = cam_step(v, &mode) + (ways ? steer(t, v[0] >> 16, v[1] >> 16, v[2] >> 16, atoi(a[5])) : 0), q = (s16) (y - (held << 8)); if (q > 0xC0 || q < -0xC0) held = (u8) ((y + 128) >> 8); }        /* it stays where it is as long as that is nearly so */
        if (t % 30 == 0) printf("%d: %d %d %d  action %08x health %x  mode %x yaw %02x\n", t, v[0] >> 16, v[1] >> 16, v[2] >> 16, v[12], v[24], mode, held);
    }
    printf("over after %d, stars %d\n", t, gStarCount); fclose(o);
    return 0;
}
