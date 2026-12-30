/* What can be done with the title's head, as in src/goddard: the hand (B holds; R lets nothing go back), the pulls of its seven places (joints.c), eyes that follow it,
   three distances (Y) and turning (X and the pad: the C buttons), the two stars that fly by and their sparks (particles.c). Data: tools/head2.py, tools/titles.py */
#define SPACE(type, at) ((type *) (render_space + (at)))
#define X16 SPACE(s16, 0)               /* sa1/head.S */
#define Y16 SPACE(s16, 800)
#define DEEP SPACE(u16, 1600)
#define YL SPACE(s16, 3200)
#define RECIPS SPACE(u16, 4000)         /* 1920 * 8192 / n */
struct Spark { s16 x, y, z, vx, vy, vz; u8 t, kind; };          /* 16ths */
#define SPARKS 90
#define SPARK SPACE(struct Spark, 10600)
#define PICTURES SPACE(u8, 11860)       /* 16 x 16 each: the white star 8, the red one 8; 8 x 8: sparks 5 and 5 red ones; the hand 14 x 12, twice */
#define HANDS (PICTURES + 4736)
struct Seen { s16 x, y; u8 size, what; };
#define SEEN SPACE(struct Seen, 16932)
struct Face {
    s16 at[3];                          /* the camera, quarters */
    s16 up_down, round;                 /* how far it is turned */
    s16 right[3], up[3], back[3];       /* its axes, 2^14 is 1 */
    s16 m[9];                           /* what that does to the sums, 2^12 is 1 */
    s16 far, scale, deep;               /* its distance; 2000 / that; and the head's own measure: 2^14 */
    s16 x, y, from_x, from_y, fast;     /* the hand, 16ths of the original's points */
    s16 off[7][3], by[7][3];            /* pulls, 16ths */
    s16 star[2][3];
    u16 idle, luck, pad;
    u8 zoom, turned, holds, held, hand, shown, spin;
};
#define FACE SPACE(struct Face, 17472)
static const s16 kPlaces[9][3] = { { -250, -150, 300 }, { 250, -150, 300 }, { 0, -300, 300 }, { 0, 0, 600 }, { 0, 700, 300 }, { 500, 0, -150 }, { -500, 0, -150 }, { -100, 200, 400 }, { 100, 200, 400 } };
#define NOT_HELD 255
static s16 q14(s16 a, s16 b) { return ((s32) a * b) >> 14; }
static NOINLINE u16 square_root(u32 v) {
    u32 bit = 1UL << 26, r = 0;
    while (bit) { if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1; bit >>= 2; }
    return r;
}
static NOINLINE void face_view(void) { /* what the camera's place means */
    struct Face *f = FACE;
    s16 v[3], h;
    u8 i;
    f->turned = f->at[0] != 0 || f->at[1] != 800 || f->at[2] != 8000;
    for (i = 0; i < 3; i++) v[i] = f->at[i] >> 2;
    v[1] -= 200;
    f->far = square_root((s32) v[0] * v[0] + (s32) v[1] * v[1] + (s32) v[2] * v[2]);
    h = square_root((s32) v[0] * v[0] + (s32) v[2] * v[2]);
    if (f->far < 1000) f->far = 1000; if (h < 100) h = 100;
    for (i = 0; i < 3; i++) f->back[i] = ((s32) v[i] << 14) / f->far;
    f->right[0] = ((s32) v[2] << 14) / h; f->right[1] = 0; f->right[2] = -(((s32) v[0] << 14) / h);
    f->up[0] = q14(f->back[1], f->right[2]); f->up[1] = q14(f->back[2], f->right[0]) - q14(f->back[0], f->right[2]); f->up[2] = -q14(f->back[1], f->right[0]);
    f->scale = (2000L << 14) / f->far;
    f->m[0] = q14(f->scale, f->right[0]) >> 2; f->m[1] = 0; f->m[2] = -(((s32) q14(f->scale, f->right[2]) * 989) >> 10);  /* sums of x are 115.9 a unit, of y 111, of depth 30 */
    f->m[3] = ((s32) q14(f->scale, f->up[0]) * 245) >> 10; f->m[4] = q14(f->scale, f->up[1]) >> 2; f->m[5] = -(((s32) q14(f->scale, f->up[2]) * 948) >> 10);
    f->m[6] = -(((s32) q14(f->scale, f->back[0]) * 66) >> 10); f->m[7] = -(((s32) q14(f->scale, f->back[1]) * 69) >> 10); f->m[8] = q14(f->scale, f->back[2]) >> 2;
}
#ifndef ON_PC
#pragma clang attribute pop
#endif
static NOINLINE void face_numbers(void) { /* the sums' numbers as this camera sees them */
    struct Face *f = FACE;
    volatile s16 *more = (volatile s16 *) 0x0003F0;
    s16 deep = NUMBER(NUMBERS - 1);
    u8 k, i, red = 0;
    f->deep = f->turned ? q14(f->scale, deep) : deep;
    more[0] = more[1] = more[2] = 0;
    for (i = 0; i < HEAD_REDS; i++) { s16 r = NUMBER(3 * HEAD_PATTERNS + HEAD_LIGHTS + i); if (r > 100 || r < -100) red = 1; }
    if (red != (u8) more[5]) { more[5] = red; more[6] = 0; }    /* its light is worked out at once */
    if (!f->turned) return;
    for (k = 0; k < HEAD_PATTERNS; k++) {
        s16 x = NUMBER(k), y = NUMBER(HEAD_PATTERNS + k), w = NUMBER(2 * HEAD_PATTERNS + k);
        for (i = 0; i < 3; i++) {
            const s16 *m = f->m + 3 * i;
            s32 s = ((s32) m[0] * x + (s32) m[1] * y + (s32) m[2] * w) >> 12;
            NUMBER(i * HEAD_PATTERNS + k) = s > 32767 ? 32767 : s < -32767 ? -32767 : s;
        }
    }
    more[0] = q14(q14(7416, f->deep), f->right[2]); more[1] = q14(q14(7107, f->deep), f->up[2]);
    more[2] = q14(1920, deep - q14(f->deep, f->back[2]));
}
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
static NOINLINE s16 seen_at(const s16 *p, s16 *x, s16 *y) { /* right and up of the middle; how deep */
    struct Face *f = FACE;
    s16 v = p[1] - 200;
    *x = ((s32) p[0] * f->right[0] + (s32) p[2] * f->right[2]) >> 14;
    *y = ((s32) p[0] * f->up[0] + (s32) v * f->up[1] + (s32) p[2] * f->up[2]) >> 14;
    return f->far - (s16) (((s32) p[0] * f->back[0] + (s32) v * f->back[1] + (s32) p[2] * f->back[2]) >> 14);
}
static NOINLINE void place_at(u8 j, s16 *x, s16 *y) { /* one of kPlaces in the original's points, 16ths: world_pos_to_screen_coords */
    struct Face *f = FACE;
    s16 p[3], deep;
    u8 i;
    for (i = 0; i < 3; i++) p[i] = kPlaces[j][i] + (j < 7 ? f->off[j][i] >> 4 : 0);
    deep = seen_at(p, x, y);
    if (deep < 256) deep = 256;
    *x = 160 * 16 + (s16) (((s32) *x << 12) / deep); *y = 120 * 16 - (s16) (((s32) *y << 12) / deep);
}
static s16 luck(void) { FACE->luck = FACE->luck * 25173 + 13849; return FACE->luck >> 3; }     /* 0 to 8191 */
static NOINLINE void sparks_from(const s16 *p, u8 kind, s16 push) { /* func_80182A08 */
    struct Spark *s = SPARK + 30 * kind;
    u8 i, k;
    for (k = 0; k < 30; k++, s++) {
        s16 *v = &s->vx;
        if (s->t) continue;
        s->x = p[0] << 2; s->y = p[1] << 2; s->z = p[2] << 2;
        s->t = 7 + ((u16) luck() * 5 >> 13); s->kind = kind;
        for (i = 0; i < 3; i++) v[i] = (((s32) (luck() - 4096) * 200) >> 13) + (s16) (((s32) FACE->back[i] * push) >> 12);   /* 25 to each side; quarters */
    }
}
static NOINLINE void sparks_step(void) {
    struct Spark *s = SPARK;
    u8 k;
    for (k = 0; k < SPARKS; k++, s++) {
        if (!s->t) continue;
        s->x += s->vx; s->y += s->vy; s->z += s->vz;
        s->vy -= 2;
        s->vx -= s->vx / 10; s->vy -= s->vy / 10; s->vz -= s->vz / 10;
        s->t--;
    }
}
static NOINLINE void stars_step(void) {
    struct Face *f = FACE;
    u16 n = sFrame - 1, t = n & 3;
    const s16 *a = (const s16 *) ROM(ROM_HEAD + (sHow == 1 ? HEAD_AT_OVER : HEAD_AT_PATHS)) + (n >> 2) * 6;
    u8 k, i;
    for (k = 0; k < 2; k++) {
        s16 *p = f->star[k];
        for (i = 0; i < 3; i++, a++) p[i] = a[0] + (s16) (((s32) a[6] - a[0]) * (s16) t >> 2);
        if (p[2] > -5000 && p[0] > -5000 && p[0] < 5000 && p[1] > -5000 && p[1] < 5000) sparks_from(p, k, -20);
    }
    f->spin++;
}
static NOINLINE void face_camera(u16 pad, u16 now) { /* move_camera */
    static const s16 kAt[3][2] = { { 800, 8000 }, { 1200, 12000 }, { 1600, 16000 } };
    struct Face *f = FACE;
    s16 goal[3], y, z;
    u8 i;
    if (now & PAD_Y) { if (++f->zoom > 2) f->zoom = 0; sound_on(f->zoom ? SND_CAMERA_ZOOM_OUT : SND_CAMERA_ZOOM_IN, 255); }
    if (pad & PAD_X) {
        if (pad & PAD_LEFT) f->round += 728;
        if (pad & PAD_RIGHT) f->round -= 728;
        if (pad & PAD_UP && f->up_down < 14563 - 728) f->up_down += 728;
        if (pad & PAD_DOWN && f->up_down > 728 - 14563) f->up_down -= 728;
    }
    y = kAt[f->zoom][0]; z = kAt[f->zoom][1];
    goal[0] = 0; goal[1] = y; goal[2] = z;
    if (f->up_down || f->round) {
        s16 s = sine(f->up_down), c = cosine(f->up_down);
        goal[1] = ((s32) y * c - (s32) z * s) >> 15; z = ((s32) y * s + (s32) z * c) >> 15;
        goal[0] = ((s32) z * sine(f->round)) >> 15; goal[2] = ((s32) z * cosine(f->round)) >> 15;
    }
    for (i = 0; i < 3; i++) { s16 d = goal[i] - f->at[i]; f->at[i] = d < 4 && d > -4 ? goal[i] : f->at[i] + d / 4; }
    face_view();
}
static NOINLINE void face_hand(u16 pad, u8 first) { /* gd_copy_p1_contpad's, update_cursor, check_grabbable_click */
    struct Face *f = FACE;
    u16 way = pad & PAD_X ? 0 : pad & (PAD_LEFT | PAD_RIGHT | PAD_UP | PAD_DOWN);
    s16 x, y;
    u8 j;
    if (way) { if (f->fast < 128) f->fast += 16; } else f->fast = 0;     /* a stick would say how fast */
    if (way & PAD_LEFT) f->x -= f->fast; if (way & PAD_RIGHT) f->x += f->fast;
    if (way & PAD_UP) f->y -= f->fast; if (way & PAD_DOWN) f->y += f->fast;
    if (f->x < 256) f->x = 256; if (f->x > 272 * 16) f->x = 272 * 16;
    if (f->y < 256) f->y = 256; if (f->y > 208 * 16) f->y = 208 * 16;
    if (!f->holds) f->held = NOT_HELD;
    if (first) {
        f->from_x = f->x; f->from_y = f->y;
        for (j = 0; j < 7; j++) {
            place_at(j, &x, &y);
            if (f->from_x - x < 320 && x - f->from_x < 320 && f->from_y - y < 320 && y - f->from_y < 320) { f->held = j; f->x = x; f->y = y; }
        }
        if (f->held != NOT_HELD) { s16 p[3]; f->from_x = f->x; f->from_y = f->y; for (j = 0; j < 3; j++) p[j] = kPlaces[f->held][j] + (f->off[f->held][j] >> 4); sparks_from(p, 2, 50); }
    }
    if (f->holds) f->idle = 0; else if (f->idle < 400) f->idle++;
    j = f->idle < 300;
    if (j != f->shown) { f->shown = j; sound_on(j ? SND_HAND_APPEAR : SND_HAND_DISAPPEAR, 255); }
}
static NOINLINE void face_pull(void) { /* drag_picked_object */
    struct Face *f = FACE;
    s16 *o = f->off[f->held], far = square_root(((s32) f->at[0] * f->at[0] >> 4) + ((s32) f->at[1] * f->at[1] >> 4) + ((s32) f->at[2] * f->at[2] >> 4));
    s16 dx = ((s32) (f->x - f->from_x) * far) / 1000, dy = -(((s32) (f->y - f->from_y) * far) / 1000);
    u8 i;
    if (f->hand != 2) { f->hand = 2; sound_on(SND_PINCH_MARIO_FACE, 255); }
    for (i = 0; i < 3; i++) o[i] += q14(dx, f->right[i]) + q14(dy, f->up[i]);
}
static NOINLINE void face_places(u8 keep) { /* grabbable_joint_update_func; keep: R */
    struct Face *f = FACE;
    u8 j, i;
    for (j = 0; j < 7; j++) {
        s16 *o = f->off[j], *v = f->by[j];
        if (j == f->held) {
            for (i = 0; i < 3; i++) { v[i] = -(o[i] / 4); o[i] += v[i]; }
            f->x -= (f->x - f->from_x) / 5; f->y -= (f->y - f->from_y) / 5;
        } else if (keep) v[0] = v[1] = v[2] = 0;
        else if (o[0] | o[1] | o[2] | v[0] | v[1] | v[2]) {
            u16 most = 0;
            for (i = 0; i < 3; i++) { v[i] -= o[i] / 2; v[i] = ((s32) v[i] * 205) >> 8; most += (v[i] < 0 ? -v[i] : v[i]) + (o[i] < 0 ? -o[i] : o[i]); }
            for (i = 0; i < 3; i++) if (most < 24) o[i] = v[i] = 0; else o[i] += v[i];
        }
    }
    if (f->held == NOT_HELD && f->hand == 2 && !keep) { f->hand = 0; sound_on(SND_LET_GO_MARIO_FACE, 255); }
}
static NOINLINE void face_step(u16 pad) { /* a frame */
    struct Face *f = FACE;
    u16 now = pad & ~f->pad;
    f->pad = pad;
    f->holds = (pad & (PAD_B | PAD_A)) != 0;
    face_hand(pad, (now & (PAD_B | PAD_A)) != 0);
    if (f->held != NOT_HELD) face_pull();
    face_places((pad & PAD_R) != 0);
    face_camera(pad, now);
    stars_step(); sparks_step();
}
#ifndef ON_PC
#pragma clang attribute pop
#endif
static NOINLINE void pull(const u16 *a, const s16 *o) { /* the corners that go with a place */
    struct Face *f = FACE;
    u16 n = *a++;
    s16 x = (s32) (s16) (((s32) o[0] * f->right[0] + (s32) o[2] * f->right[2]) >> 14) * f->deep >> 14;
    s16 y = (s32) (s16) (((s32) o[0] * f->up[0] + (s32) o[1] * f->up[1] + (s32) o[2] * f->up[2]) >> 14) * f->deep >> 14;
    x = ((s32) x * 949) >> 10; y = ((s32) y * 910) >> 10;       /* 115.9 / 2000 points a unit in the middle of the head: 256ths of a point */
    for (; n; n--, a += 2) {
        u16 k = a[0], g = DEEP[k] >> 1;
        g = ((u32) a[1] * RECIPS[g > 1535 ? 1535 : g]) >> 13;
        X16[k] += ((s32) x * (s16) g) >> 12;
        Y16[k] -= ((s32) y * (s16) g) >> 12;
        YL[k] = (Y16[k] + 7) >> 4;
    }
}
static NOINLINE void face_pulls(void) { /* after head_sums */
    struct Face *f = FACE;
    const u16 *a = (const u16 *) ROM(ROM_HEAD + HEAD_AT_PULLS);
    u8 j;
    for (j = 0; j < 9; j++) {
        if (j < 7) { const s16 *o = f->off[j]; if (o[0] | o[1] | o[2]) pull(a, o); }
        else if (sHow == 7) { /* eye_joint_update_func */
            s16 o[3], x, y;
            u16 l;
            place_at(j, &x, &y);
            o[0] = (f->x - x) * 2; o[1] = (y - f->y) * 2; o[2] = 0;
            l = square_root((s32) o[0] * o[0] + (s32) o[1] * o[1]);
            if (l > 480) { o[0] = (s32) o[0] * 480 / l; o[1] = (s32) o[1] * 480 / l; }
            pull(a, o);
        }
        a += 1 + 2 * a[0];
    }
}
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
static NOINLINE void stamp(u8 *to, const u8 *from, s16 x, s16 y, u16 size, u8 many) { /* many x many points, 16 or 8, so large */
    u16 step, u = 0, v = 0, i;
    s16 x1 = x + size, y1 = y + size;
    if (size < 1 || size > 120 || x >= WIDTH || y >= HEIGHT || x1 <= 0 || y1 <= 0) return;
    step = (u16) (many << 8) / size;
    if (x < 0) { u = step * (u16) -x; x = 0; }
    if (y < 0) { v = step * (u16) -y; y = 0; }
    if (x1 > WIDTH) x1 = WIDTH; if (y1 > HEIGHT) y1 = HEIGHT;
    to += WIDTH * y + x; size = x1 - x;
    for (; y < y1; y++, v += step, to += WIDTH) {
        const u8 *f = from + (many == 16 ? (v >> 4) & 0xF0 : (v >> 5) & 0x38);
        u16 a = u;
        for (i = 0; i < size; i++, a += step) { u8 c = f[a >> 8]; if (c) to[i] = c; }
    }
}
static NOINLINE u8 spot(const s16 *p, struct Seen *s, u8 wide) { /* where a star (64) or a spark (32) is; 0: nowhere */
    s16 x, y, deep = seen_at(p, &x, &y);
    u16 r;
    if (deep < 300 || deep > 12000) return 0;
    s->what = deep > FACE->far;                 /* behind the head */
    while (deep > 3000) { deep >>= 1; x >>= 1; y >>= 1; wide >>= 1; }
    r = RECIPS[deep >> 1];
    x = ((s32) x * r) >> 15; y = ((s32) y * r) >> 15;           /* 960ths */
    s->size = ((u16) ((u32) wide * r >> 14) * 247u + 1024) >> 11;
    s->x = 64 + (s16) (((s32) x * 247) >> 11) - (s->size >> 1); s->y = 46 - (s16) (((s32) y * 237) >> 11) - s->size;
    return 1;
}
static NOINLINE void sparks_seen(void) {
    struct Spark *s = SPARK;
    struct Seen *e = SEEN;
    u8 k;
    for (k = 0; k < SPARKS; k++, s++, e++) {
        s16 p[3];
        e->size = 0;
        if (!s->t) continue;
        p[0] = s->x >> 2; p[1] = s->y >> 2; p[2] = s->z >> 2;
        if (!spot(p, e, 32)) { e->size = 0; continue; }
        e->what |= ((s->kind == 1 ? 5 : 0) + (s->t >= 10 ? 4 : 4 - (s->t >> 1))) << 1;
    }
}
static NOINLINE void sparks_drawn(u8 *to, u8 behind) {
    struct Seen *e = SEEN, s;
    u8 k;
    for (k = 0; k < SPARKS; k++, e++) if (e->size && (e->what & 1) == behind) stamp(to, PICTURES + 4096 + ((u16) (e->what >> 1) << 6), e->x, e->y, e->size, 8);
    for (k = 0; k < 2; k++) if (FACE->star[k][2] > -8000 && spot(FACE->star[k], &s, 64) && s.what == behind) stamp(to, PICTURES + ((u16) (8 * k + (FACE->spin & 7)) << 8), s.x, s.y, s.size, 16);
}
static NOINLINE void hand_drawn(u8 *to) {
    struct Face *f = FACE;
    const u8 *h = HANDS + (f->holds ? 14 * 12 : 0);
    s16 x = ((s32) f->x * 1638) >> 16, y = ((s32) f->y * 1570) >> 16;
    u8 i, k;
    if (!f->shown) return;
    for (to += WIDTH * y + x, k = 0; k < 12 && y < HEIGHT; k++, y++, to += WIDTH, h += 14) for (i = 0; i < 14; i++) if (h[i]) to[i] = h[i];
}
static NOINLINE void nibbles(u8 *to, const u8 *from, const u8 *colours, u16 n) { u16 i; for (i = 0; i < n; i++) { u8 v = from[i]; ((u16 *) to)[i] = colours[v & 15] | colours[v >> 4] << 8; } }
static NOINLINE void face_new(void) {
    struct Face *f = FACE;
    const u8 *own = (const u8 *) ROM(T(TITLE_OWN));
    u16 i;
    for (i = 0; i < sizeof(struct Face); i++) ((u8 *) f)[i] = 0;
    for (i = 0; i < SPARKS; i++) SPARK[i].t = 0;
    f->at[1] = 800; f->at[2] = 8000; f->x = 160 * 16; f->y = 120 * 16; f->idle = 400; f->held = NOT_HELD; f->luck = 7;
    ((volatile s16 *) 0x0003F0)[5] = 0;
    nibbles(PICTURES, own + 80, own, 1024); nibbles(PICTURES + 2048, own + 80 + 1024, own + 16, 1024);
    nibbles(PICTURES + 4096, own + 80 + 2048, own + 32, 160); nibbles(PICTURES + 4416, own + 80 + 2048, own + 48, 160);
    nibbles(HANDS, own + 80 + 2208, own + 64, 168);
    face_view();
}
