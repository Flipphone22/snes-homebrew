/* The paintings wave when he comes near and more when he goes in, and the camera flies to the one that he is in: part of objects.c.
   src/game/paintings.c, cutscene_enter_painting. render.c makes the picture; this is where, when and how much */
static const struct { s16 x, y, z, size; u8 turn; } kPaint[] = { /* turn: its yaw in quarters; 4: it lies. By id; the cavern's, the mountain's */
    { -5222, 410, -154, 614, 1 }, { -2611, -307, -4352, 614, 0 }, { -51, -205, -4506, 614, 0 }, { 4301, 410, -538, 614, 3 }, { -1690, -1126, -3942, 614, 0 }, { -2611, -1178, -1075, 614, 2 },
    { 2099, -1485, -2278, 768, 4 }, { 3456, -1075, 1587, 819, 3 }, { -967, 1306, -143, 614, 0 }, { -4599, 1355, 3005, 393, 2 }, { -547, 1357, 3813, 256, 2 }, { 0, 2714, 7233, 410, 2 },
    { 3180, 1408, -271, 717, 0 }, { -5615, 1510, -3292, 1638, 0 }, { 2989, -4485, 5135, 724, 4 }, { 3072, 922, -819, 461, 1 } };
/* how high at first, * 256; what of it stays each step, of 65536; a step's part of a wave and a unit's, of 65536; how far it comes in a step */
static const struct { u16 mag, keep, rate, per, goes; } kRipple[3][2] = {
    { { 5120, 62967, 15729, 393, 40 }, { 20480, 62417, 9175, 306, 30 } },
    { { 2560, 65535, 3277, 218, 15 }, { 7680, 64225, 3277, 218, 15 } },      /* these two never stop */
    { { 10240, 62967, 7864, 98, 80 }, { 40960, 62417, 4588, 76, 60 } } };
u8 render_black;
#define W WAVES
static u8 ripple_kind(void) { return W->id == 6 || W->id == 7 || W->id == 14 ? 1 : W->id == 13 ? 2 : 0; }
#ifndef ON_PC
extern u16 render_skip[];
struct Waves *render_waves;
static void waves_at(void) { static const u32 hole[] = ROM_HOLE_ALL; render_waves = (struct Waves *) (gLevel == 20 ? (u32) (render_skip + 2080 - sizeof(struct Waves) / 2) : hole[gLevel]); }
#else
#define waves_at()
#endif
static void paint_none(void) { waves_at();  if (paintings()) { W->state = 0; W->floor = 0; W->quads = 0; W->film = 0; } }
static s16 kept(s16 v, s16 size) { return v < 0 ? 0 : v > size ? size : v; }
static void paint_at(s16 *at) { const s16 *p = &kPaint[W->id].x; at[0] = p[0]; at[1] = p[1]; at[2] = p[2]; if (W->id == 7 && W->back) at[0] = 5530; }
static NOINLINE void ripples(u8 state, u8 id, u8 third, u8 again) {
    const u16 *pal = (const u16 *) ROM(((const u32 []) ROM_PAL_ALL)[gLevel]);
    s16 at[3], size = kPaint[id].size, ru = size >> 1, rv = ru;
    u16 i, least = 0xFFFF;
    if (W->state && W->id != id) { render_wave_over(); W->quads = 0; }
    if (!W->state) W->quads = 0;
    W->id = id; W->state = state; W->mag = kRipple[ripple_kind()][state - 1].mag; if (again) W->time = 0;
    W->back = id == 7 && sStars[9] & 1;
    paint_at(at);
    if (kPaint[id].turn == 4) { if (state == 2) { ru = kept(mx - at[0], size); rv = kept(at[2] - mz, size); } }
    else if (state == 2 || ripple_kind() != 1) { ru = third == 0 ? size >> 2 : third == 1 ? size >> 1 : (size >> 1) + (size >> 2); rv = kept(my - at[1] + 50, size); }
    W->ru = ru; W->rv = rv;
    render_wave_new(at, size, kPaint[id].turn, ru, rv);
    for (i = 1; i < 256; i++) { u16 c = pal[i], s = (c & 31) + (c >> 5 & 31) + (c >> 10 & 31); if (s < least) { least = s; render_black = i; } }
}
static NOINLINE void paint_step(u16 type) { /* the floor's */
    u8 was, now, on = 0, id = 0, k;
    if (!paintings()) return;
    if (type >= 0xA6 && type <= 0xFC) { on = 1 + (type - 0xA6) % 3; if (type >= 0xD3) on += 3; id = (type - (type >= 0xD3 ? 0xD3 : 0xA6)) / 3; if (gLevel == 20) id = 15; }
    if (id >= sizeof kPaint / sizeof kPaint[0]) on = 0;
    was = W->floor; now = W->floor = on;
    k = W->state;
    if (k) { /* painting_update_ripple_state */
        u8 r = ripple_kind();
        W->mag = (u32) W->mag * kRipple[r][k - 1].keep >> 16; W->time++;
        if (r == 1) { if (k == 1) W->mag = 2560; else if (W->mag <= 2560) W->state = 1; }
        else if (W->mag <= 256) { render_wave_over(); W->state = 0; }
    }
    if (kPaint[id].turn == 4) { /* he must have gone under */
        if (now && now < 4 && now != was && !k) ripples(1, id, 1, 1);
        else if (now > 3 && k == 1 && my < kPaint[id].y) ripples(2, id, 1, 0);
    } else if (now && now != was && (!k || W->id != id || (k == 1 && now > 3))) ripples(now > 3 ? 2 : 1, id, (now - 1) % 3, id != 7 || !k);
}
static NOINLINE u8 paint_drawn(void) {
    s16 at[3];
    if (!paintings() || !W->state) return 0;
    { const u8 r = ripple_kind(), k = W->state - 1, id = W->id; u32 reach = (u32) W->time * kRipple[r][k].goes;
      paint_at(at);
      render_wave(at, kPaint[id].size, kPaint[id].turn, W->time * kRipple[r][k].rate, W->mag, kRipple[r][k].per, reach > 30000 ? 30000 : reach); }
    return 1;
}
/* the camera, from where it is to before the picture's middle */
static NOINLINE void paint_film(void) {
    W->film = 1; FILM->fov = 45 * 256;
    if (W->id == 13) objects_reach(8);      /* the largest: from further away than textures go */
    W->eye[0] = (s32) gView.x << 16; W->eye[1] = (s32) gView.y << 16; W->eye[2] = (s32) gView.z << 16;
    W->look[0] = RAW(gMarioState->pos[0]); W->look[1] = RAW(gMarioState->pos[1]) + (125L << 16); W->look[2] = RAW(gMarioState->pos[2]);
}
static NOINLINE u8 paint_view(void) {
    static const s16 kSide[4][2] = { { 1, 0 }, { 0, -1 }, { -1, 0 }, { 0, 1 } };       /* where its right is: x, z */
    s16 at[3], half = kPaint[W->id].size >> 1, off = mul_32(half, 834) >> 8, y;
    const s16 *r = kSide[kPaint[W->id].turn & 3];
    struct Surface *s;
    s32 to;
    u8 i;
    if (!paintings() || !W->film) return 0;
    paint_at(at);
    at[0] += r[0] * half; at[1] += half; at[2] += r[1] * half;
    for (i = 0; i < 3; i++) W->look[i] += (((s32) at[i] << 16) - W->look[i]) / 10;
    at[0] -= r[1] * off; at[2] += r[0] * off;
    y = (s16) (s32) find_floor(at[0], at[1] + 500, at[2], &s) + 125;
    if (s && at[1] < y) at[1] = y;
    for (i = 0; i < 3; i++) { to = ((s32) at[i] << 16) - W->eye[i]; W->eye[i] += to / (i == 1 ? 10 : 5); }
    if (FILM->fov > 20 * 256) FILM->fov -= 77;
    looks(W->eye, W->look);
    render_zoom = film_zoom();
    return 1;
}
void objects_paint(u8 id) { ripples(2, id, 1, 1); paint_film(); }
#undef W
