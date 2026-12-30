/* His own cap when it is not on his head: part of objects.c. behaviors/cap.inc.c: bhvNormalCap; object_step */
static u8 sAway[2];                 /* bits: where it is: 1 Klepto has it, 2 Ukiki, 4 it lies in the level sHat.level, 8 Mr. Blizzard wears it */
static struct { u8 on, level, sinks, t; s16 at[3], vy, v; u16 yaw; s32 x, y, z; } sHat;     /* speeds in 1/256; at: where it was when it last moved */

u32 save_file_get_flags(void) { return sAway[0] ? SAVE_FLAG_CAP_ON_GROUND : 0; }        /* init_mario: is he without it? */
static u8 wears(void) { return (gMarioState->flags & (MARIO_CAPS | MARIO_CAP_ON_HEAD)) == (MARIO_NORMAL_CAP | MARIO_CAP_ON_HEAD); }  /* does_mario_have_normal_cap_on_head */
static u8 lose_cap(u8 to) { if (!wears()) return 0; sAway[0] = to; gMarioState->flags &= ~(MARIO_NORMAL_CAP | MARIO_CAP_ON_HEAD); return 1; }

static void hat_new(s16 x, s16 y, s16 z, u16 yaw, s16 v) {
    sHat.on = 1; sHat.level = gLevel; sHat.sinks = 0; sHat.v = v; sHat.vy = 0; sHat.yaw = yaw;
    sHat.x = (s32) x << 16; sHat.y = (s32) y << 16; sHat.z = (s32) z << 16; sHat.at[0] = x; sHat.at[1] = y; sHat.at[2] = z;
    sAway[0] = 4;
}
void mario_blow_off_cap(struct MarioState *m, UNUSED f32 speed) {
    if (!gObjects || !lose_cap(4)) return;
    hat_new(WHOLE(m->pos[0]), WHOLE(m->pos[1]) + (m->action & ACT_FLAG_SHORT_HITBOX ? 120 : 180), WHOLE(m->pos[2]), m->faceAngle[1] + (RAW(m->forwardVel) < 0 ? 0x8400 : 0x400), 50 * 256);
}
static u8 hat_goes(u8 none) { /* who finds it: normal_cap_set_save_flags, save_file_move_cap_to_default_location */
    u8 n = sHat.level;
    return n >= 17 && n <= 19 ? 1 : n == 5 || n == 38 ? 8 : n == 20 || (n >= 41 && n <= 43) ? 2 : none;
}
static void hat_begins(void) { /* a level begins: does it lie here? */
    sHat.on = 0;
    if (sAway[0] & 4 && sHat.level == gLevel) hat_new(sHat.at[0], sHat.at[1], sHat.at[2], 0, 0);
}
static u16 off(u16 yaw, const struct Surface *s) { u16 n = atan2s(s->normal.z, s->normal.x); return 2 * n - yaw + 0x8000; }
static NOINLINE void hat_step(void) {
    struct MarioState *m = gMarioState;
    struct Surface *s;
    struct WallCollisionData c;
    s16 x, y, z, vx, vz, h, dx, dy, dz;
    if (!sHat.on) return;
    x = sHat.x >> 16; y = sHat.y >> 16; z = sHat.z >> 16; dx = x - mx; dy = y - my; dz = z - mz;
    if (touches(dx, dy, dz, 117, 80) && m->action != ACT_GETTING_BLOWN && !(m->action & ACT_FLAG_INTANGIBLE)) { /* interact_cap */
        sHat.on = 0; sAway[0] = 0;
        m->flags &= ~(MARIO_CAP_ON_HEAD | MARIO_CAP_IN_HAND); m->flags |= MARIO_NORMAL_CAP;
        if ((m->action & ACT_FLAG_IDLE) || m->action == ACT_WALKING) { m->flags |= MARIO_CAP_IN_HAND; set_mario_action(m, ACT_PUTTING_ON_CAP, 0); }
        else m->flags |= MARIO_CAP_ON_HEAD;
        sound_on(SND_STAR_SOUND, 230); sound_on(SND_HERE_WE_GO, 230);
        return;
    }
    if (sHat.sinks) { /* cap_sink_quicksand */
        u8 k = sHat.sinks;
        sHat.t++;
        if (k > 11 || sHat.t < 10) sHat.y -= (k == 11 ? 3L : k == 13 ? 6L : 1L) << 16;
        if (k > 11 && sHat.t > 20) { sHat.on = 0; sAway[0] = hat_goes(1); }
        if (k != 11) return;
        sHat.x += (s32) q15(sHat.v, sine(sHat.yaw)) << 8; sHat.z += (s32) q15(sHat.v, cosine(sHat.yaw)) << 8;
        sHat.at[0] = sHat.x >> 16; sHat.at[2] = sHat.z >> 16;
        return;
    }
    if (!sHat.v && !sHat.vy && (sTime & 15)) return;        /* it lies still */
    vx = q15(sHat.v, sine(sHat.yaw)); vz = q15(sHat.v, cosine(sHat.yaw));
    if (sHat.v) {
        c.x = x + (vx >> 8); c.y = y; c.z = z + (vz >> 8); c.offsetY = 40.0f; c.radius = 80.0f;
        if (find_wall_collisions(&c)) { sHat.x = RAW(c.x); sHat.z = RAW(c.z); sHat.yaw = off(sHat.yaw, c.walls[0]); vx = q15(sHat.v, sine(sHat.yaw)); vz = q15(sHat.v, cosine(sHat.yaw)); }
    }
    h = WHOLE(*(f32 []) { find_floor((s16) (sHat.x >> 16) + (vx >> 8), y, (s16) (sHat.z >> 16) + (vz >> 8), &s) });
    if (!s) sHat.yaw += 0x8000;
    else if (RAW(s->normal.y) < 0x8000 && h > y) sHat.yaw = off(sHat.yaw, s);
    else {
        s16 w = WHOLE(*(f32 []) { find_water_level(x, z) });
        u8 wet = w > y;
        sHat.vy += wet ? 18 : -179;                         /* gravity .7; buoyancy .9 */
        sHat.y += (s32) sHat.vy << 8; y = sHat.y >> 16;
        if (y < h || (y == h && sHat.vy < 0)) { y = h; sHat.y = (s32) h << 16; sHat.vy = sHat.vy < -4480 ? -sHat.vy >> 1 : 0; }
        if (wet && sHat.v > 3200 && y - w < 30 && w - y < 30) sHat.vy = -sHat.vy;
        if (y < h + 37) { /* on the ground: slopes and friction */
            s16 nx = RAW(s->normal.x) >> 1, nz = RAW(s->normal.z) >> 1, k = q15(q15(nx, nx) + q15(nz, nz), wet ? -36 : 358);
            vx += q15(nx, k); vz += q15(nz, k);
            if (vx | vz) sHat.yaw = turn_to(vz, vx);
            sHat.v = dist3(vx >> 4, 0, vz >> 4) << 4;
            if (!wet) sHat.v -= (sHat.v >> 3) - (sHat.v >> 6) + (sHat.v ? 1 : 0);       /* .89 */
            if (y == h && !wet) {
                u16 t = s->type;
                if (t == SURFACE_DEATH_PLANE) { sHat.on = 0; sAway[0] = hat_goes(1); return; }
                if (t == SURFACE_SHALLOW_QUICKSAND || t == SURFACE_DEEP_QUICKSAND || t == SURFACE_QUICKSAND) { sHat.sinks = 10; sHat.v = 0; }
                else if (t == SURFACE_DEEP_MOVING_QUICKSAND || t == SURFACE_SHALLOW_MOVING_QUICKSAND || t == SURFACE_MOVING_QUICKSAND) { sHat.sinks = 11; sHat.yaw = (u16) s->force << 8; sHat.v = 256 * (8 - 2 * (s16) ((u16) s->force >> 8)); }
                else if (t == SURFACE_INSTANT_QUICKSAND) { sHat.sinks = 12; sHat.v = 0; }
                else if (t == SURFACE_INSTANT_MOVING_QUICKSAND) { sHat.sinks = 13; sHat.yaw = (u16) s->force << 8; sHat.v = 256 * (8 - 2 * (s16) ((u16) s->force >> 8)); }
                sHat.t = 0;
            }
        }
        if (wet) { sHat.v = q15(sHat.v, 26214); sHat.vy = q15(sHat.vy, 26214); }
        vx = q15(sHat.v, sine(sHat.yaw)); vz = q15(sHat.v, cosine(sHat.yaw));
    }
    sHat.x += (s32) vx << 8; sHat.z += (s32) vz << 8;
    if (sHat.v > 255) { sHat.at[0] = sHat.x >> 16; sHat.at[1] = y; sHat.at[2] = sHat.z >> 16; }
}
static void hat_drawn(void) {
    s16 x = sHat.x >> 16, y = sHat.y >> 16, z = sHat.z >> 16;
    if (sHat.on && !render_behind(x, y, z, 80)) render_actor_flat(x, y, z, SHAPE_CAP + 2, 256, 0);
}
