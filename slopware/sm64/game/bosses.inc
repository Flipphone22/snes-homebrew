/* The bosses: part of objects.c. The large numbers are the decomp's. Here speed: 16 is 1, vy: 256 is 1. 
   walk: how often they must still be hit; row->b: the row of the star they leave */
static void foe_to(struct Enemy *e, u8 state) { e->state = state; e->timer = 0; }
static s16 foe_turn(struct Enemy *e, u16 to, s16 by) { s16 d = to - e->yaw; e->yaw += d > by ? by : d < -by ? -by : d; return to == e->yaw; }
enum { G_WALL = 1, G_EDGE = 2, G_DOWN = 4, G_LANDED = 8, G_LAVA = 16 };
static void boss_song(void) { if (!sBoss) { sBoss = 1; song(SONG_BOSS); } sBossHere = 10; }
static __attribute__((noinline)) void leaves_star(const struct Placed *p) { if (p->b < 0 || star_flies(p->b, 0, sAtX, sAtY, sAtZ)) return; show(p->b, 1); sound_on(SND_STAR_APPEARS, 255); jingle(SND_JINGLE_APPEARS); }

/* one step of something heavy: r: how wide it is for walls, 0: it goes through; stays: it does not go over an edge or into lava */
static __attribute__((noinline)) u8 heavy(struct Enemy *e, u16 yaw, s16 r, u8 stays) {
    struct Surface *s;
    f32 fx, fy, fz, h;
    s32 x = e->x + ((s32) q15(e->speed, sine(yaw)) << 12), z = e->z + ((s32) q15(e->speed, cosine(yaw)) << 12);
    s16 f, y = e->y >> 16;
    u8 is = 0, up = y > e->floor || e->vy > 0, bad;
    if (r && e->speed) {
        RAW(fx) = x; RAW(fy) = e->y; RAW(fz) = z;
        if (f32_find_wall_collision(&fx, &fy, &fz, 60.0f, (f32) r)) { x = RAW(fx); z = RAW(fz); is = G_WALL; }
    }
    RAW(fx) = x; RAW(fy) = e->y + (100L << 16); RAW(fz) = z;
    h = find_floor(fx, fy, fz, &s);
    f = s ? WHOLE(h) : -11000;
    bad = !s || s->type == SURFACE_BURNING || s->type == SURFACE_DEATH_PLANE;
    if (stays && !up && (bad || f < y - 60)) is |= G_EDGE;
    else { e->x = x; e->z = z; e->floor = f; if (bad) is |= G_LAVA; }
    if (e->vy > -75 * 256) e->vy -= e->falls;
    e->y += (s32) e->vy << 8;
    if ((s16) (e->y >> 16) <= e->floor) { e->y = (s32) e->floor << 16; e->vy = 0; is |= G_DOWN | (up ? G_LANDED : 0); }
    else is &= ~G_LAVA;
    return is;
}
static void keep_off(struct Enemy *e, s16 r) { away_from(e->x >> 16, e->z >> 16, r); }
static void bounce_off(s16 y) { struct MarioState *m = gMarioState; RAW(m->pos[1]) = (s32) y << 16; m->vel[1] = 30.0f; m->flags &= ~MARIO_UNKNOWN_08; sound_on(SND_BOUNCE, 220); }

/* ---------- Big Boo: 0 not there yet, 1 comes, 2 he was on it, 3 it is hit, 4 dies, 5 its cage; the one in the castle 6, 7. size: 0 of the ghost hunt, 1 of the merry-go-round, 2 on the balcony, 3 the one with the cage, 4 the one in the castle */
static __attribute__((noinline)) void bigboo(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    const struct Placed *p = &sRows[e->row];
    static const s16 kTurn[4] = { 0, 0x300, 0x240, 0x180 }, kPart[4] = { 0, 205, 154, 128 };
    s16 full = e->size > 2 ? 512 : 384 + 128 * e->walk, d = gMarioState->faceAngle[1] - turn_to(dz, dx), t = e->timer++;
    u8 seen = d > -0x3000 && d < 0x3000, hit;
    if (e->size < 3 && e->state && e->state < 5) boss_song();
    switch (e->state) {
        case 0:
            e->scale = 0;
            if (e->size == 4) { e->scale = 512; if (far < 1000) { foe_to(e, 7); sound_at(SND_BOO_LAUGH_LONG, dx, dz); } return; }
            if (e->size < 2 && (sGhosts < 5 || !say(107 + (e->size == 0)))) return;
            e->walk = e->size == 3 ? 1 : 3; e->scale = 512; foe_to(e, 1); sound_on(SND_BOO, 230);
            return;
        case 7: /* off into the picture */
            if (e->speed < 32 * 16) e->speed += 16;
            foe_turn(e, turn_to(-9000 - (s16) (e->z >> 16), -1000 - (s16) (e->x >> 16)), 0x5A8);
            e->x += (s32) q15(e->speed, sine(e->yaw)) << 12; e->z += (s32) q15(e->speed, cosine(e->yaw)) << 12;
            if ((s16) (e->z >> 16) < -5000) { e->scale -= 40; if (e->scale < 40) { e->on = 0; sGone[e->row >> 3] |= 1 << (e->row & 7); } }
            return;
        case 2: /* it slips away, or shakes */
        case 3:
            e->speed = t < 32 ? (32 - t) * (e->state == 3 ? 40 : 20) : 0;
            if (e->state == 3 && t < 32) e->yaw += (32 - t) * 0x90;
            if (t >= (e->state == 3 ? 48 : 32)) foe_to(e, 1);
            e->x += (s32) q15(e->speed, sine(e->target)) << 12; e->z += (s32) q15(e->speed, cosine(e->target)) << 12;
            return;
        case 4:
            e->yaw += 0x800; e->run = t < 5 ? 255 : t < 18 ? 255 - (t - 5) * 20 : 0; e->scale = mul_8(full, 153 + (e->run * 2 / 5));
            e->x += (s32) q15(640, sine(e->target)) << 12; e->z += (s32) q15(640, cosine(e->target)) << 12; e->y += 5L << 16;
            if (t < 30) return;
            puff(e->x >> 16, e->y >> 16, e->z >> 16);
            if (e->size == 3) { e->scale = 256; foe_to(e, 5); e->wall = 0; e->vy = 60 * 256; e->falls = 4 * 256; e->speed = 0; jingle(SND_JINGLE_PUZZLE); return; }
            sound_on(SND_DYING_ENEMY, 240);
            sGone[e->row >> 3] |= 1 << (e->row & 7); e->on = 0;
            leaves_star(p);
            if (e->size == 0) { u16 i; for (i = 0; i < sCount; i++) if (sRows[i].kind == SOLID && (sRows[i].b & 255) == 6) { show(i, 1); door_shown(sRows[i].param, 1); } jingle(SND_JINGLE_PUZZLE); } /* the stairs to the cellar */
            return;
        case 5: /* boo_cage.inc.c: it falls and bounces, then he may jump in, interact_bbh_entrance */
            if (!e->wall) {
                s16 was = e->vy;
                sparkle(e->x >> 16, e->y >> 16, e->z >> 16);
                if (heavy(e, 0, 0, 0) & G_LANDED) { sound_at(SND_SOFT_LANDING, dx, dz); if (was < -10 * 256) e->vy = -(was >> 1); else e->wall = 1; }
                return;
            }
            if (touches(dx, dy, dz, 157, 300) && p->a >= 0 && !sJustWarped && gMarioState->action != ACT_BBH_ENTER_JUMP && gMarioState->action != ACT_BBH_ENTER_SPIN) {
                struct MarioState *m = gMarioState;
                mario_stop_riding_and_holding(m);
                use(e->row, e->x >> 16, e->y >> 16, e->z >> 16, 0); m->interactObj = m->usedObj = &sUsed; sDoor.to = p->a; sDoor.arg = 0;
                set_mario_action(m, m->action & ACT_FLAG_AIR ? ACT_BBH_ENTER_SPIN : ACT_BBH_ENTER_JUMP, 0);
            }
            return;
    }
    if (e->scale > full) e->scale = full;
    slow_to(&e->scale, seen ? mul_8(full, 169) : full, full >> 5);
    if (seen) { e->run = 0; return; }
    if (!e->run) { e->run = 1; sound_at(SND_BOO_LAUGH_LONG, dx, dz); }   /* it shows itself again */
    foe_turn(e, mag(mx - p->x) > 1500 || mag(mz - p->z) > 1500 ? turn_to(p->z - (s16) (e->z >> 16), p->x - (s16) (e->x >> 16)) : turn_to(-dz, -dx), kTurn[e->walk]);
    d = kPart[e->walk];
    { s16 v = (s16) (s32) gMarioState->forwardVel; e->speed = (v * 16 < 160 ? mul_8(160, d) : mul_8(v * 16, d)); }
    e->x += (s32) q15(e->speed, sine(e->yaw)) << 12; e->z += (s32) q15(e->speed, cosine(e->yaw)) << 12;
    if (!(gMarioState->action & ACT_FLAG_AIR) && dy > 100 && dy < 500) e->y -= 2L << 16; else if (dy < 40 && dy > -300) e->y += 2L << 16;
    { s16 w = e->size > 2 ? 256 : e->scale; if (!touches(dx, dy, dz, mul_8(140, w) + 37, mul_8(80, w))) return;
    hit = attack(dx, e->y >> 16, dz);
    if (hit == 2) { sound_on(SND_BOO_BOUNCE_TOP, 230); bounce_off((s16) (e->y >> 16) + mul_8(80, w)); e->target = e->yaw + 0x8000; foe_to(e, 2); return; }
    if (hit) {
        e->target = gMarioState->faceAngle[1]; sound_on(SND_BOO, 240); sound_on(e->size < 3 ? SND_THWOMP : SND_HIT, 230);
        gMarioState->forwardVel = -16.0f;
        puff(e->x >> 16, e->y >> 16, e->z >> 16);
        foe_to(e, --e->walk ? 3 : 4);
        return;
    }
    if (touches(dx, dy, dz, mul_8(40, w) + 37, mul_8(60, w))) hurt(e->x >> 16, e->y >> 16, e->z >> 16, 3); }
}

/* ---------- Wiggler: 0 waits for him, 1 walks, 2 a kick stopped it, 3 he jumped on it, 4 it shrinks, 5 falls through the floor, 6 small, below. Its body comes after it. h2: how high it is, of 1024; run: how fast that changes */
static __attribute__((noinline)) void wiggler(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    const struct Placed *p = &sRows[e->row];
    static const s16 kSpeed[4] = { 2 * 16, 40 * 16, 30 * 16, 16 * 16 };
    s16 x, y, z, t = e->timer++;
    u8 i, is, hit;
    if (e->state == 0) {
        e->walk = 4; e->scale = e->h2 = 1024; e->falls = 4 * 256; e->speed = 0;
        if (dy > 100 || far > 1400) e->timer = 1;
        else if (t > 8) { e->timer = 9; if (say(150)) foe_to(e, 1); }
    } else if (e->state < 5) boss_song();
    if (e->state == 1 || e->state == 6) {
        s16 to = kSpeed[e->walk - 1], ax = p->x - (s16) (e->x >> 16), az = p->z - (s16) (e->z >> 16);
        slow_to(&e->speed, to, 16);
        if (e->wall) e->wall--;
        else if (mag(ax) > 1000 || mag(az) > 1000) e->target = turn_to(az, ax);
        else if (e->walk < 4) e->target = turn_to(-dz, -dx);
        else if (e->run > 0) e->run--;
        else { e->target = e->yaw + (chance() & 1 ? 0x4000 : 0xC000); e->run = 30 + chance() % 50; }
        foe_turn(e, e->target, (u16) (e->speed * 15) >> 3);
        if (e->state == 1 && (t % 13) == 0) sound_at(e->walk == 4 ? SND_WIGGLER_LOW_PITCH : SND_WIGGLER_HIGH_PITCH, dx, dz);
    } else if (e->state == 2) { slow_to(&e->speed, 0, 16); if (!e->speed) { foe_to(e, 1); e->run = 0; } }
    else if (e->state == 3) { /* flatter and flatter, slower and slower; up again; 31 steps later it speaks */
        e->speed = 0;
        slow_to(&e->run, 0, 13);
        if (e->run) e->h2 -= e->run; else slow_to(&e->h2, 1024, 51);
        if (e->h2 < 1024) e->timer = 0;
        else if (t > 30 && say(e->walk == 4 ? 151 : e->walk == 3 ? 168 : 152)) {
            e->run = 0;
            if (--e->walk == 1) foe_to(e, 4);
            else { foe_to(e, 1); if (e->walk == 2) { sound_on(SND_WIGGLER_JUMP, 240); e->speed = 160; e->vy = 70 * 256; } }
        }
    } else if (e->state == 4) {
        e->speed = 0;
        if (t == 20) sound_on(SND_SHRINKS, 240);
        if (t >= 20) { e->scale -= 26; if (e->scale <= 256) { e->scale = 256; foe_to(e, 5); leaves_star(p); } }
    } else if (e->state == 5 && t >= 60) { /* through the floor, down to 1700, and as much further as heavy() looks up */
        if (t == 60) { song(0); e->vy = 0; }
        else { e->vy -= 1024; e->y += (s32) e->vy << 8; if ((e->y >> 16) < 1660) { foe_to(e, 6); sGone[e->row >> 3] |= 1 << (e->row & 7); e->floor = -11000; e->vy = 0; } }
    }
    if (e->state != 5 || t < 60) {
    is = heavy(e, e->state == 2 ? e->target : e->yaw, 60, 1);
    if (is & (G_WALL | G_EDGE) && e->state != 2) { e->target = e->yaw + 0x8000 + (chance() & 0x1FFF) - 0x1000; e->wall = 30 + (chance() & 31); }
    }
    x = e->x >> 16; y = e->y >> 16; z = e->z >> 16;
    {   /* each part keeps its distance from the one before it */
        s16 px = x, py = y, pz = z, r = mul_8(35, e->scale);
        for (i = 0; i < 3; i++) {
            s16 ax = sWorm[i].x - px, az = sWorm[i].z - pz;
            u16 a = turn_to(az, ax);
            if (mag(ax) > 2 || mag(az) > 2) { px += q15(r, sine(a)); pz += q15(r, cosine(a)); } else pz -= r;
            sWorm[i].x = px; sWorm[i].z = pz;
            sWorm[i].y += sWorm[i].y > py + 30 ? -30 : sWorm[i].y < py - 30 ? 30 : py - sWorm[i].y; py = sWorm[i].y;
        }
    }
    if (e->state == 0 || e->state >= 3) return;
    dx = x - mx; dy = y - my; dz = z - mz;
    if (touches(dx, dy, dz, 277, 200)) {
        hit = attack(dx, y, dz);
        if (hit == 2 || hit == 3) {
            if (hit == 2) bounce_off(y + 200);
            if (e->state == 1 && t < 60 && e->walk < 4) return;     /* not at once again */
            sound_on(SND_WIGGLER_HIT, 240); foe_to(e, 3); e->run = 102; e->speed = 0; e->vy = 0;
            return;
        }
        if (hit && e->state == 1) { sound_on(SND_HIT, 230); gMarioState->forwardVel = -16.0f; if (t < 60 && e->walk < 4) return; foe_to(e, 2); e->target = turn_to(dz, dx); e->speed = (hit == 4 ? 20 : 50) * 16; e->vy = (hit == 4 ? 50 : 30) * 256; e->wall = 0; return; }
        if (!hit && touches(dx, dy, dz, 157, 160)) { hurt(x, y, z, 3); return; }
    }
    for (i = 0; i < 3; i++) {
        dx = sWorm[i].x - mx; dy = sWorm[i].y - my; dz = sWorm[i].z - mz;
        if (!touches(dx, dy, dz, 117, 80)) continue;
        hit = attack(dx, sWorm[i].y, dz);
        if (hit == 2 || hit == 3) { bounce_off(sWorm[i].y + 80); return; }
        if (!hit) { hurt(sWorm[i].x, sWorm[i].y, sWorm[i].z, 3); return; }
    }
}

/* ---------- Eyerok's two hands, eyerok.inc.c. size: 0 the left one, 1 the right one; side: -1, 1 */
enum { E_SLEEP, E_IDLE, E_OPEN, E_EYE, E_CLOSE, E_RETREAT, E_TARGET, E_SMASH, E_PUSH, E_SWEEP, E_BEGIN, E_DOUBLE, E_HIT, E_RECOVER, E_ACTIVE, E_DIES };
static u8 hand_is(const struct Enemy *e) { return e->state == E_DIES ? 0 : e->state == E_EYE || e->state == E_HIT || (e->state == E_OPEN && e->timer > 14) ? 2 : 1; }
static void eyerok_mind(s16 px, s16 pz) { /* once a step */
    sEye.at = sTime; sEye.timer++;
    if (sEye.state == 0) { if (mag(mx - px) < 500 && mag(mz - pz) < 700) { sEye.state = 1; sEye.timer = 0; sound_on(SND_EYEROK_EXPLODE, 240); } return; }
    boss_song();
    if (sEye.state == 1) { if (sEye.hands < 2) sEye.timer = 0; else if (sEye.timer > 20 && say(117)) sEye.state = 2; return; }
    if (sEye.state != 2 || !sEye.hands || sEye.open || sEye.active) return;
    if (sEye.pound) {
        if (sEye.part < 256) { sEye.part += 5; if (sEye.part > 256) sEye.part = 256; return; }
        if (sEye.pound < 0) { if (mz - pz >= 400 && ++sEye.pound == 0) sEye.pound = 1; } else sEye.pound--;
        if (sEye.pound != 0 && sEye.pound != 1) { sEye.round++; sEye.active = sEye.round & 1 ? 1 : -1; }
        return;
    }
    sEye.round++;
    if (mz - pz < 400) { sEye.pound = -8; sEye.part = 256; sEye.dir = 0; }
    else if (sEye.hands == 2 && sEye.round % 6 == 0) {
        sEye.pound = 8; sEye.part = 0; sEye.dir = chance() & 1 ? -1 : 1; sEye.round = sEye.dir < 0;
        sEye.z = mz < pz + 400 ? pz + 400 : mz > pz + 1600 ? pz + 1600 : mz;
    } else sEye.active = sEye.round & 1 ? 1 : -1;
}
static __attribute__((noinline)) void eyerok(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    const struct Placed *p = &sRows[e->row];
    s16 side = e->size ? 1 : -1, px = p->x + 500 * side, pz = p->z - 300, x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, t, d;
    u16 to = turn_to(-dz, -dx);
    u8 is = 0;
    if (e->state == E_SLEEP && e->timer == 0) { if (!sEye.state || sEye.state == 3) { sEye.hands = sEye.state = sEye.round = 0; sEye.active = sEye.open = sEye.pound = 0; sEye.part = 0; } e->walk = 4; e->falls = 4 * 256; e->floor = p->y; }
    if (sEye.at != sTime) eyerok_mind(px, pz);
    t = e->timer++;
    /* walk: its health; run: which way it goes; falls: its weight */
    switch (e->state) {
        case E_SLEEP:
            if (sEye.state == 0) { e->timer = 1; e->x = (s32) (p->x + 724 * side) << 16; return; }
            slow_to(&x, p->x, 15); e->x = (s32) x << 16;
            d = mag(x - p->x);
            e->y = (s32) (p->y + q15(200 * side + 400, sine(d * 45))) << 16;
            if (d == 0) { sEye.hands++; foe_to(e, E_IDLE); e->y = (s32) p->y << 16; }
            return;
        case E_IDLE:
            if (sEye.state != 2) return;
            if (sEye.pound) { if (sEye.pound != 1) { foe_to(e, E_BEGIN); e->falls = 0; } }
            else if (!sEye.open && sEye.active) {
                if (sEye.active == side) {
                    if (mz - pz < 400 || (chance() & 1)) { foe_to(e, E_TARGET); e->run = to; e->falls = 0; }
                    else { foe_to(e, E_PUSH); e->run = to + (px < mx ? -0x800 : 0x800); e->falls = 4 * 256; }
                    e->speed = 0;
                } else foe_to(e, E_OPEN);
            }
            return;
        case E_OPEN:
            sEye.open = side;
            if (t > 28) { foe_to(e, E_EYE); sound_at(SND_EYE, dx, dz); if (sEye.hands != 2) { e->run = (s16) to > 0x3000 ? 0x3000 : (s16) to < -0x3000 ? -0x3000 : to; e->speed = 50 * 16; } else e->run = 0; }
            return;
        case E_EYE: {
            u8 hit = touches(dx, dy, dz, 262, 150) ? attack(dx, y, dz) : 0;
            d = to - e->yaw;
            if (hit && d < 0x3000 && d > -0x3000) {
                sound_on(SND_EYEROK, 240); sound_on(SND_HIT, 230);
                gMarioState->forwardVel = -16.0f;
                e->run = e->yaw + 0x8000; e->speed /= 5; e->falls = 4 * 256;
                if (--e->walk >= 2) { foe_to(e, E_HIT); e->vy = 30 * 256; } else { sEye.hands--; foe_to(e, E_DIES); e->vy = 50 * 256; }
                break;
            }
            if (!sEye.active) { if (t > 29) foe_to(e, E_CLOSE); break; }
            if (sEye.hands != 2) {
                foe_turn(e, e->run, 0x800);
                is = heavy(e, e->run, 0, 1);
                if (t > 10 && (z > mz || (is & G_EDGE))) { sEye.active = 0; e->speed = 0; e->timer = 0; }
                goto pushes;
            }
            break;
        }
        case E_CLOSE:
            if (t < 29) break;
            if (sEye.hands != 2) { foe_to(e, E_RETREAT); sEye.active = side; } else if (!sEye.active) { foe_to(e, E_IDLE); sEye.open = 0; }
            break;
        case E_RETREAT: {
            s16 ax = p->x - x, az = p->z - z, left;
            u16 a = turn_to(az, ax);
            left = root(mul_32(ax, ax) + mul_32(az, az));
            if (left > 40) { x += q15(40, sine(a)); z += q15(40, cosine(a)); } else { x = p->x; z = p->z; }
            slow_to(&y, p->y, 20);
            e->x = (s32) x << 16; e->y = (s32) y << 16; e->z = (s32) z << 16; e->vy = 0; e->speed = 0; e->floor = p->y;
            if (foe_turn(e, 0, 400) && x == p->x && z == p->z && y == p->y) { foe_to(e, E_IDLE); sEye.active -= side; if (sEye.open == side) sEye.open = 0; }
            goto pushes;
        }
        case E_TARGET:
            if (mz - pz < 400 || z > mz || z - pz > 1700 || mag(x - px) > 900) { e->speed = 0; slow_to(&y, p->y + 300, 20); if (y == p->y + 300) foe_to(e, E_SMASH); }
            else { slow_to(&e->speed, 50 * 16, 5 * 16); slow_to(&y, p->y + 300, 20); d = to - (u16) e->run; e->run += d > 4000 ? 4000 : d < -4000 ? -4000 : d; }
            e->y = (s32) y << 16;
            e->x += (s32) q15(e->speed, sine(e->run)) << 12; e->z += (s32) q15(e->speed, cosine(e->run)) << 12;
            return;
        case E_SMASH:
            if (t <= 20) return;
            e->falls = 20 * 256;
            is = heavy(e, 0, 0, 0);
            if (is & G_LANDED) {
                sound_at(SND_POUNDING_LOUD, dx, dz); ring(0, x, p->y, z);
                if (touches(dx, dy, dz, 220, 150)) hurt(x, y, z, 2);
            } else if (is & G_DOWN) {
                e->falls = 4 * 256;
                d = mag((s16) (e->yaw - to));
                if (far < 300 && d > 0x2000 && d < 0x6000) { foe_to(e, E_SWEEP); e->run = (s16) (e->yaw - to) < 0 ? 0x4000 : -0x4000; e->speed = 80; } else foe_to(e, E_RETREAT);
            }
            goto pushes;
        case E_PUSH:
            e->speed = 50 * 16;
            is = heavy(e, e->run, 0, 1);
            if (t > 5 && (z > mz || (is & G_EDGE))) { foe_to(e, E_SWEEP); e->speed = 80; e->run = x < mx ? 0x4000 : -0x4000; }
            goto pushes;
        case E_SWEEP:
            is = heavy(e, e->run, 0, 1);
            if (z - pz < 1000 || (is & G_EDGE) || t > 90) { foe_to(e, E_RETREAT); e->speed = 0; } else { e->speed += (e->speed >> 4) + 1; if (e->speed > 60 * 16) e->speed = 60 * 16; }
            goto pushes;
        case E_BEGIN:
            if (sEye.pound < 0 || sEye.active == side) { foe_to(e, E_DOUBLE); e->run = e->yaw - 0x4000 * sEye.dir; e->floor = p->y; }
            else {
                s16 q = sEye.part;
                e->x = (s32) (p->x + mul_8(px + 400 * sEye.dir - 180 * side - p->x, q)) << 16; e->y = (s32) (p->y + mul_8(300, q)) << 16; e->z = (s32) (p->z + (sEye.dir ? mul_8(sEye.z - p->z, q) : 0)) << 16;
            }
            return;
        case E_DOUBLE:
            if (sEye.hands != 2) sEye.active = side;
            if (sEye.pound == 1) { foe_to(e, E_RETREAT); sEye.open = side; return; }
            if (sEye.active != side) return;
            if (!e->wall) { e->wall = 1; e->speed = sEye.dir ? 30 * 16 : 0; e->vy = (s16) (y - p->y) > 200 ? 0 : 100 * 256; e->floor = p->y; }
            e->falls = e->vy > 0 ? 15 * 256 : 20 * 256;
            is = heavy(e, e->run, 0, 0);
            if (is & G_LANDED) { e->wall = 0; e->speed = 0; sEye.active = 0; sound_at(SND_POUNDING_LOUD, dx, dz); ring(0, x, p->y, z); if (touches(dx, dy, dz, 220, 150)) hurt(x, y, z, 2); }
            goto pushes;
        case E_HIT: case E_RECOVER:
            is = heavy(e, e->run, 0, 1);
            if (is & G_DOWN) e->speed = 0;
            if (t > (e->state == E_HIT ? 24 : 14)) foe_to(e, e->state + 1);
            break;
        case E_ACTIVE: if (!sEye.active || sEye.hands != 2) { foe_to(e, E_RETREAT); sEye.active = side; } break;
        case E_DIES:
            is = heavy(e, e->run, 0, 0);
            if (is & G_LANDED) { sound_at(SND_POUNDING_LOUD, dx, dz); e->speed = 0; }
            if (t < 39) return;
            if (!sEye.hands && !say(118)) return;
            sEye.open = 0; if (sEye.active == side) sEye.active = 0;
            sound_on(SND_EYEROK_SOUND_LONG, 240); puffs(x, y, z, 150); breaks(x, y, z); coins_fly(1, x, y, z);
            sGone[e->row >> 3] |= 1 << (e->row & 7); e->on = 0;
            if (!sEye.hands) { sEye.state = 3; leaves_star(p); }
            return;
    }
pushes:
    if (dy < 200 && dy > -300) keep_off(e, 200);
}

/* ---------- Bowser, bowser.inc.c. size: 0 in the Dark World, 1 in the Fire Sea, 2 in the Sky. wall: the part of a state; walk: his health; run: counts; r: how much of him is to be seen, of 255;
   h: whether he has just done something; jump: bits: 1 he has spat fire at the sky, 2 he jumps back; target: where he flies to */
enum { B_WAIT, B_THROWN, B_ONTO, B_DANCE, B_DEAD, B_DEFAULT, B_WALK, B_CHARGE, B_SKY, B_FLOOR, B_EDGE, B_TURN, B_MINE, B_BIGJUMP, B_BREATH, B_TELEPORT, B_QUICK, B_TILT, B_HELD, B_KEY, B_TAKEN };
static void bowser_to(struct Enemy *e, u8 state) { e->state = state; e->timer = 0; e->wall = 0; e->run = 0; }
static void bowser_thinks(struct Enemy *e, s16 far, s16 off) {
    u16 q = chance() & 1023;
    u8 sees = mag(off) < 0x2000;
    s16 x = e->x >> 16, z = e->z >> 16, mid = mag(x) > mag(z) ? mag(x) : mag(z);
    e->speed = 0; e->h ^= 1;
    if (!e->h) { bowser_to(e, e->size == 0 && q < 102 ? B_DANCE : B_WALK); return; }
    if (!sees) { bowser_to(e, B_WALK); return; }
    if (e->size == 0) bowser_to(e, far < 1500 ? B_BREATH : B_QUICK);
    else if (e->size == 1) bowser_to(e, far < 1300 ? (q < 512 ? B_TELEPORT : B_FLOOR) : mid > 500 && mid < 1500 && q < 512 ? B_BIGJUMP : B_CHARGE);
    else bowser_to(e, far < 1000 ? (q < 410 ? B_FLOOR : q < 820 ? B_SKY : B_BREATH) : q < 512 ? B_BIGJUMP : B_CHARGE);
}
/* His fire: bowser_flame.inc.c, and the shot that follows, fire_piranha_plant.inc.c. yaw: 256 is all round; v: 2 is 1; size: 8 is 1; vy: of what grows, and of the shot, its pitch, 64 is 1; t: steps */
struct Fire { u8 on, yaw; s16 x, y, z, floor; s8 vy; u8 v, size, t; };
#define FIRES 36
#ifdef ON_PC
static struct Fire sFlame[FIRES];
#else
#define sFlame ((struct Fire *) 0x41FE00)      /* 504 bytes that tools/squeeze.c leaves free in his arenas */
_Static_assert(FIRES * sizeof(struct Fire) <= 512, "fires");
#endif
enum { FI_GROWS = 1, FI_UP, FI_LARGE, FI_LIES, FI_SKY, FI_FLOATS, FI_GROUP, FI_BOUNCES, FI_SHOT, FI_SLOWER = 32, FI_BLUE = 64 };
static u8 sFires;               /* one is there */
static void fires_none(void) { u8 i; sFires = 0; for (i = 0; i < FIRES; i++) sFlame[i].on = 0; }
static NOINLINE struct Fire *fire(u8 on, const struct Fire *at, u8 yaw, u8 v, s8 vy, u8 size) {
    u8 i;
    struct Fire *f = sFlame;
    for (i = 0; i < FIRES; i++, f++) if (!f->on) {
        sFires = 1; f->on = on; f->yaw = yaw; f->x = at->x; f->y = at->y; f->z = at->z; f->floor = at->floor; f->vy = vy; f->v = v; f->size = size; f->t = 0;
        return f;
    }
    return 0;
}
static s16 near_by(void) { return (s16) (wild() & 63) + (wild() & 15) - 39; }      /* 40 either way */
static NOINLINE void spits(const struct Enemy *e, u8 on, s16 ahead, s16 up, u8 yaw, u8 v, s8 vy, u8 size) {
    struct Fire at;
    at.x = (s16) (e->x >> 16) + q15(ahead, sine(e->yaw)); at.y = (s16) (e->y >> 16) + up; at.z = (s16) (e->z >> 16) + q15(ahead, cosine(e->yaw)); at.floor = e->floor;
    if (on != FI_SHOT) { at.x += near_by(); at.z += near_by(); }
    fire(on, &at, (e->yaw >> 8) + yaw, v, vy, size);
}
static NOINLINE void breathes(const struct Enemy *e, u8 n) { /* flames_data.inc.c, every other one: how high above 200, how far before him, where to, how steep */
    static const u8 k[20][4] = { { 29, 139, 0, 80 }, { 22, 147, 0, 84 }, { 21, 149, 0, 88 }, { 21, 150, 0, 91 }, { 22, 150, 0, 94 }, { 23, 149, 5, 94 }, { 26, 147, 10, 93 }, { 28, 144, 13, 91 }, { 32, 140, 13, 89 }, { 36, 136, 12, 85 }, { 39, 132, 11, 81 }, { 44, 128, 9, 77 }, { 48, 122, 7, 73 }, { 53, 117, 4, 69 }, { 56, 111, 2, 68 }, { 61, 105, 1, 68 }, { 64, 100, 0, 72 }, { 68, 95, 0, 82 }, { 72, 90, 0, 97 }, { 74, 86, 0, 114 } };
    const u8 *q = k[n];
    spits(e, FI_GROWS, q[1], 200 + q[0], q[2], 60, q[3], 24);
}
static NOINLINE void fire_lands(struct Fire *f, u8 what) {
    f->y = f->floor; f->t = 0;
    if (what == FI_GROWS) { f->on = FI_UP; f->yaw = wild(); f->v = 20; f->vy = wild() % 5 ? 20 : 80; f->size = 8 + (wild() & 7); }
    else if (what == FI_FLOATS) { if (f->on & FI_BLUE) { f->on = FI_GROUP | FI_BLUE; f->yaw = (u16) turn_to(mz - f->z, mx - f->x) >> 8; } else { f->on = FI_LARGE; f->v = 0; f->vy = 10; f->size = 56; } }
    else { f->on = FI_LIES; f->v = 0; f->vy = 0; f->size = what == FI_LARGE ? 64 : 48 + (wild() & 15); }
}
static NOINLINE void fire_splits(struct Fire *f) {
    u8 i;
    f->on &= FI_BLUE;
    if (f->on) for (i = 0; i < 2; i++) fire(FI_FLOATS | FI_BLUE | (i ? FI_SLOWER : 0), f, wild(), wild() % 10, wild() % 20, 64);
    else for (i = 0; i < 3; i++) fire(FI_FLOATS, f, wild(), wild() % 140, wild() % 20, 40);
    f->on = 0;
}
static NOINLINE void fire_step(struct Fire *f, u8 i, s16 bx, s16 bz) {
    u8 what = f->on & 15, hot = 0;
    s16 ahead = f->v << 2, dy = 0, sink;
    f->t++;
    if ((sTime + i & 7) == 0 || f->t == 1) {
        struct Surface *s;
        f32 h = find_floor(f->x, f->y + 100, f->z, &s);
        f->floor = s && s->type != SURFACE_BURNING && s->type != SURFACE_DEATH_PLANE ? WHOLE(h) : -11000;
    }
    if (what == FI_LIES) {
        hot = 1;
        if (f->t > 5 + (f->size * 5 >> 2)) {
            u8 less = f->t % 5 ? 1 : 2;
            if (f->size <= less) { f->on = 0; { u8 k; for (k = 0; k < 4; k++) { u16 a = wild(); bit(0, B_BLACK, f->x, f->y - 8 * k, f->z, q15(3, sine(a)), 8, q15(3, cosine(a)), 256); } } if (wild() % 10 == 0) loot(f->x, f->y, f->z); return; }
            f->size -= less;
        }
    } else if (what == FI_GROUP) {
        if (f->t & 1) { u8 k; for (k = 0; k < 3; k++) fire(FI_BOUNCES | FI_BLUE, f, f->yaw + k * 85, 30, 30, 42 - 2 * f->t); }
        if (f->t >= 15) f->on = 0;
        return;
    } else {
        s16 vy = f->vy;
        if (what == FI_GROWS || what == FI_SHOT) {
            u16 pitch = vy << 6;
            hot = 1; vy = -q15(f->v >> 1, sine(pitch)); ahead = q15(ahead, cosine(pitch));
            if (what == FI_GROWS) { if (f->vy > 32) f->vy -= 8; if (f->size >= 236) { f->on = 0; return; } f->size += 4; dy = -20; }
            else {
                if (f->v > 20) f->v -= f->t % 5 ? 1 : 2; else { s8 d = ((u16) turn_to(mz - f->z, mx - f->x) >> 8) - f->yaw; f->yaw += d > 2 ? 2 : d < -2 ? -2 : d; }
                if (f->t > 117) { f->on = 0; return; }
            }
        } else {
            if (what == FI_SKY) { hot = 1; f->vy++; if (f->size < 128) f->size += 4; if (f->t > 20) { fire_splits(f); return; } }
            else if (what == FI_BOUNCES) { hot = 1; f->vy -= 4; if (f->t >= 150) { f->on = 0; return; } if (sTime & 1) f->t--; if (mag(f->x - bx) < 300 && mag(f->z - bz) < 300) { f->on = 0; return; } }
            else { s8 low = what != FI_FLOATS ? -4 : f->on & FI_SLOWER ? -3 : f->on & FI_BLUE ? -6 : -8; if (--f->vy < low) f->vy = low; ahead += q15(32, sine((sTime & 63) << 10)); }
            vy = f->vy;
            if (f->v && what != FI_BOUNCES) f->v -= (u16) (f->v * f->v + (wild() << 3 & 2047)) >> 11;
        }
        { u16 yaw = f->yaw << 8; u8 r = wild() & 7; f->x += q15(ahead, sine(yaw)) + r >> 3; f->z += q15(ahead, cosine(yaw)) + r >> 3; }
        f->y += vy;
        if (f->y < f->floor) {
            if (what == FI_BOUNCES) { f->y = f->floor; f->vy = -f->vy; }
            else if (what == FI_SHOT) f->y = f->floor;
            else if (what != FI_SKY) { fire_lands(f, what); return; }
        } else if (f->y < -9000) { f->on = 0; return; }
    }
    if (!hot) return;
    ahead = f->size * 5 >> 2; sink = dy ? f->size * 5 >> 1 : 0;
    if (touches(f->x - mx, f->y - sink - my, f->z - mz, 37 + ahead, what == FI_SHOT ? ahead * 2 : ahead * 4)) burn();
}
static NOINLINE void fires(const struct Enemy *e) {
    u8 i, any = 0;
    s16 bx = e->state == B_HELD ? 16000 : e->x >> 16, bz = e->z >> 16;
    if (!sFires) return;
    for (i = 0; i < FIRES; i++) if (sFlame[i].on) { any = 1; fire_step(&sFlame[i], i, bx, bz); }
    sFires = any;
}
static NOINLINE void fires_drawn(s16 bx, s16 bz) { /* in heaps: behind him and Bowser, between them, before both */
    s16 vs = sine(gView.yaw) >> 8, vc = cosine(gView.yaw) >> 8;
    s32 his = mul_32(bx - mx, vs) + mul_32(bz - mz, vc);
    u8 heap, i;
    if (!sFires) return;
    for (heap = 0; heap < 3; heap++) {
        const struct Fire *f = sFlame;
        s16 cx = 0, cy = 0, cz = 0; u8 n = 0;
        for (i = 0; i < FIRES; i++, f++) if (f->on && (f->on & 15) != FI_GROUP) {
            s32 d = mul_32(f->x - mx, vs) + mul_32(f->z - mz, vc);
            s16 size = f->size * 9 >> 1;
            if ((d < 0) + (d < his) != heap) continue;
            if (!n) { n = 1; cx = f->x; cy = f->y; cz = f->z; }
            render_speck(f->x, f->y, f->z, render_flames[f->on >= FI_BLUE], size);
            if ((f->on & 15) == FI_SHOT && !(sTime & 1)) render_speck(f->x - q15(f->v >> 1, sine(f->yaw << 8)), f->y, f->z - q15(f->v >> 1, cosine(f->yaw << 8)), render_flames[0], size * 2 / 5);
        }
        if (n) render_cloud(cx, cy, cz);
    }
}
static int bowser_mine(struct Enemy *e) { /* did he hit one of the bombs? */
    u16 i;
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16;
    for (i = 0; i < sCount; i++) if (sRows[i].kind == MINE && !gone(i) && mag(sRows[i].x - x) < 800 && mag(sRows[i].z - z) < 800 && mag(sRows[i].y - y) < 800) {
        show(i, 0); bit(0, B_BIGBLAST, sRows[i].x, sRows[i].y, sRows[i].z, 0, 0, 0, 256);
        sound_on(SND_BIG_BOMB, 255);
        return 1;
    }
    return 0;
}
static void bowser_landed(struct Enemy *e, s16 far) {
    e->speed = 0; e->vy = 0; puffs(e->x >> 16, e->y >> 16, e->z >> 16, 60); sound_on(SND_KING_HIT, 240);
    if (e->size == 0) gMarioState->marioObj->oInteractStatus |= far < 850 ? INT_STATUS_MARIO_KNOCKBACK_DMG : INT_STATUS_MARIO_STUNNED;
    if (e->size == 2) { sWave.x = e->x >> 16; sWave.y = e->floor; sWave.z = e->z >> 16; sWave.time = 1; }
}
static void tilt(struct Enemy *e, s16 t) { /* how fast its platform turns: up and down, and faster and faster, away from the middle where he stands */
    static const struct { s8 way; s16 speed, time; } k[] = { { 1, 10, 40 }, { 0, 0, 74 }, { -1, -10, 114 }, { 1, -20, 134 }, { -1, 20, 154 }, { 1, 40, 164 }, { -1, -40, 174 }, { 1, -80, 179 }, { -1, 80, 184 }, { 1, 160, 186 } };
    u16 a = turn_to((s16) (e->z >> 16), (s16) (e->x >> 16));
    u8 i;
    for (i = 0; i < 10; i++) if (t < k[i].time) {
        s16 v = k[i].way > 0 ? (k[i].time - t - 1) * k[i].speed : i ? (t - k[i - 1].time) * k[i].speed : 0;
        sTiltX += q15(v, cosine(a)); sTiltZ -= q15(v, sine(a));
        if (v) sound_on(SND_MOVING_BIG_PLATFORM, 200);
        return;
    }
    sTiltX = sTiltZ = 0;
    bowser_to(e, B_DEFAULT);
}
static __attribute__((noinline)) void bowser(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    const struct Placed *p = &sRows[e->row];
    struct MarioState *m = gMarioState;
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, t = e->timer++, was = e->vy;
    u16 to = turn_to(-dz, -dx), mid = turn_to(-z, -x), go_to = e->yaw;
    s16 off = to - e->yaw;
    u8 is, stays = 1, fades = 255;
    if (e->state != B_WAIT) fires(e);
    switch (e->state) {
        case B_WAIT:
            if (t == 0) { e->walk = e->size == 2 ? 3 : 1; e->r = 255; e->h = 1; e->jump = 0; e->falls = 4 * 256; e->scale = 256; sTiltX = sTiltZ = 0; sWave.time = 0; fires_none(); }
            if (t > 20 && (gDemo || say(e->size == 0 ? 67 : e->size == 1 ? 92 : 93))) bowser_to(e, e->size == 1 ? B_BIGJUMP : B_DEFAULT);
            break;
        case B_DEFAULT: bowser_thinks(e, far, off); break;
        case B_WALK: /* looks up and goes, goes, looks down and stops */
            foe_turn(e, to, e->size == 1 || e->walk >= 3 ? 0x400 : e->walk == 2 ? 0x300 : 0x200);
            if (e->wall == 0) { if (t == 21) e->speed = 48; if (t > 43) { e->wall = 1; e->timer = 0; } }
            else if (e->wall == 1) {
                e->speed = 48;
                if (t && t % 42 == 0) { e->run++; if (e->jump & 1) { if (e->run > 4) e->jump &= ~1; } else if (mag(off) < 0x2000) { e->wall = 2; e->timer = 0; } }
            } else { if (t == 20) e->speed = 0; if (t > 21) bowser_to(e, B_DEFAULT); }
            if (e->speed && (t % 20) == 8) sound_at(SND_BOWSER_WALK, dx, dz);
            break;
        case B_BREATH:
            if (t == 0) sound_on(SND_BOWSER_INHALES, 240);
            if (t > 45 && t < 85) {
                sound_on(SND_SPIT_FIRE, 230);
                if (!(t & 1)) breathes(e, (u8) (t - 46) >> 1);
            }
            if (t > 91) bowser_to(e, B_DEFAULT);
            break;
        case B_SKY:
            e->jump |= 1;
            if (t > 24 && t < 36) { sound_on(SND_SPIT_FIRE, 230); spits(e, t == 35 ? FI_SKY | FI_BLUE : FI_SKY, 100, 400, 0, 70, 7, 24); }
            if (t > 59) bowser_to(e, B_DEFAULT);
            break;
        case B_FLOOR:
            if (t == 0 && !e->run) e->run = m->health < 0x400 ? 3 : 1 + chance() % 3;
            if (t == 5) { sound_on(SND_SPIT_FIRE, 230); spits(e, FI_SHOT, 180, 200, 0, 60, 64, 56); }
            if (t > 19) { if (--e->run > 0) e->timer = 0; else bowser_to(e, B_DEFAULT); }
            break;
        case B_TELEPORT:
            if (e->wall == 0) { fades = 0; if (t == 0) sound_on(SND_BOWSER_TELEPORT, 240); if (!e->r) { e->wall = 1; e->yaw = to; e->timer = 0; } }
            else if (e->wall == 1) {
                fades = 0; e->speed = 100 * 16;
                if (t > 30 || (mag(off) > 0x4000 && far > 500)) { e->wall = 2; e->yaw = to; sound_on(SND_BOWSER_TELEPORT, 240); e->speed = 0; }
            } else { e->speed = 0; if (e->r == 255) bowser_to(e, B_DEFAULT); }
            go_to = e->yaw;
            break;
        case B_CHARGE:
            if (e->wall == 0) { e->speed = 0; if (t > 22) { e->wall = 1; e->timer = 0; } }
            else if (e->wall == 1) {
                e->speed = 50 * 16;
                if (t % 9 == 8) sound_at(SND_BOWSER_WALK, dx, dz);
                if (t % 19 == 18) { e->run++; if (e->run >= 6 || (e->run >= 2 && mag(off) > 0x2000)) { e->wall = 2; e->timer = 0; } }
                foe_turn(e, to, 0x200);
            } else if (e->wall == 2) { u16 a = e->yaw + (t & 1 ? 0x4000 : 0xC000); smoke((e->x >> 16) + q15(100, sine(a)), (e->y >> 16) - 50, (e->z >> 16) + q15(100, cosine(a)), 768); e->speed -= 16; if (e->speed <= 0) { e->speed = 0; e->wall = 3; e->timer = 0; } }
            else if (t > (e->size == 2 ? 28 : 48)) bowser_to(e, B_DEFAULT);
            go_to = e->yaw;
            break;
        case B_EDGE: e->speed = 0; if (t > 41) bowser_to(e, B_TURN); break;
        case B_TURN: e->yaw += 0x200; if (t >= 63) bowser_to(e, B_DEFAULT); break;
        case B_DANCE: if (e->size == 2 && e->walk == 1 && !sFalling) sFalling = 1; if (t == 24 || t == 42 || t == 60) sound_at(SND_KING_STEP, dx, dz); if (t > 69) bowser_to(e, B_DEFAULT); break;
        case B_BIGJUMP: case B_QUICK:
            stays = 0;
            if (e->wall == 0) {
                if (t < 11) break;
                e->vy = e->state == B_QUICK ? 60 * 256 : e->jump & 2 ? 70 * 256 : 80 * 256;
                e->speed = e->state == B_QUICK ? 50 * 16 : (e->jump & 2) && (mag(x) > 1000 || mag(z) > 1000) ? 60 * 16 : 0;
                e->wall = 1; sound_on(SND_KING_JUMP, 230);
            } else if (e->wall == 2 && t > 19) bowser_to(e, B_DEFAULT);
            break;
        case B_ONTO: /* back from the lava */
            stays = 0; e->jump |= 2;
            if (e->wall == 0) { fades = 0; e->speed = 0; e->vy = 0; e->y = (s32) (p->y - 1000) << 16; e->floor = -11000; if (t > 43) { e->wall = 1; e->yaw = mid; e->vy = 150 * 256; e->r = 255; sound_on(SND_KING_JUMP, 230); } else return; }
            else if (e->wall == 1) {
                if (y > p->y) { if (mag(x) < 2000 && mag(z) < 2000 && e->floor > p->y - 100) { e->speed -= 80; if (e->speed < 0) e->speed = 0; } else if (e->speed < 120 * 16) e->speed += 32; }
                if (e->vy < 0 && y < p->y - 300) { e->x = e->z = 0; e->y = (s32) (p->y + 1000) << 16; e->vy = e->speed = 0; }
            } else if (t > 19) { e->jump &= ~2; bowser_to(e, B_DEFAULT); }
            go_to = e->yaw;
            break;
        case B_TILT: tilt(e, t); break;
        case B_HELD: if (!t) sound_on(SND_BOWSER_TAIL_PICKUP, 240);
            if (sCarried == 2 && m->heldObj) { /* by his tail */
                e->yaw = m->faceAngle[1]; e->r = 255;
                e->x = (s32) (mx + q15(300, sine(e->yaw))) << 16; e->z = (s32) (mz + q15(300, cosine(e->yaw))) << 16; e->y = (s32) (my + 20 + (mag(m->angleVel[1]) >> 5)) << 16;
                return;
            }
            if (m->action != ACT_PICKING_UP_BOWSER) { sHolds = 0; sCarried = 0; bowser_to(e, B_DEFAULT); }
            return;
        case B_THROWN:
            stays = 0; go_to = e->target;
            if (e->wall && t > 43) { bowser_to(e, B_DEFAULT); break; }
            if (!e->wall && bowser_mine(e)) { if (--e->walk > 0) bowser_to(e, B_MINE); else bowser_to(e, B_DEAD); sound_on(e->state == B_DEAD ? SND_BOWSER_DIES : SND_BOWSER_ROAR, 240); return; }
            break;
        case B_MINE: case B_DEAD:
            stays = 0;
            if (e->state == B_DEAD && e->wall == 2) { /* he lies there; Mario must come to him */
                e->speed = 0;
                if (t > 30 && far < 700 && say(e->size == 2 && gStarCount >= 120 ? 163 : 119 + e->size)) { e->wall = 3; e->timer = 0; song(0); }
                break;
            }
            if (e->state == B_DEAD && e->wall == 3) { /* he turns, shrinks and is gone */
                if (e->size < 2) {
                    if (t == 0) sound_on(SND_BOWSER_EXPLODE, 250);
                    if (t > 10) e->run += 0x80;
                    e->yaw += e->run; e->r = 255 - 2 * t;
                    if (t >= 40) e->y += 20L << 16;
                    if (t < 90) return;
                    bits(B_COIN, 12, x, y + 100, z, 30, 0, 50, 256);
                } else { sWorm[0].x = x; sWorm[0].y = y; sWorm[0].z = z; sWorm[1].x = e->yaw; }
                e->yaw = 0; e->scale = 256; bowser_to(e, B_KEY); e->vy = e->size == 2 ? 0 : 70 * 256; sound_on(e->size == 2 ? SND_STAR_APPEARS2 : SND_BOWSER_KEY, 255);
                return;
            }
            if (t == 0) { e->speed = (e->state == B_DEAD && e->size != 2 ? 200 : 400) * 16; e->vy = 100 * 256; e->target = mid + 0x8000; e->run = 0; was = e->vy; }
            go_to = e->target;
            if (e->wall == 1) { if (t > 43) bowser_to(e, e->walk == 1 ? B_DANCE : B_DEFAULT); }
            break;
        case B_KEY:
            e->yaw += 0x400;
            if (t < 72 || e->size < 2) { u16 a = wild(); bit(0, B_GLINT, x + q15(200, sine(a)), y + 80 - (t & 63), z + q15(200, cosine(a)), 0, 0, 0, 256); sparkle(x, y, z); }
            if (e->size == 2) { /* grand_star.inc.c: after 71 steps to the middle in an arch, once more up, and it waits 200 above the floor */
                if (t == 0) e->wall = 0;
                if (t < 72) return;
                if (t == 72) { sound_on(SND_GRAND_STAR, 250); e->vy = 80 * 256; e->run = 79; }
                if (e->wall < 2) {
                    e->y += (s32) e->vy << 8; e->vy -= 512;
                    if (e->run) { e->x -= x * (65536L / e->run); e->z -= z * (65536L / e->run); e->run--; }
                    if (!e->wall) { if (e->vy < 0 && (e->y >> 16) < p->y) { e->y = (s32) p->y << 16; e->vy = 60 * 256; e->wall = 1; e->run = 0; sound_on(SND_GRAND_STAR_JUMP, 250); } }
                    else if (e->vy < 0 && (e->y >> 16) < p->y + 200) { e->y = (s32) (p->y + 200) << 16; e->wall = 2; sound_on(SND_GRAND_STAR_JUMP, 250); }
                    return;
                }
            } else if (heavy(e, 0, 0, 0) & G_LANDED) sound_at(SND_KEY_FALLS, dx, dz);
            if (e->floor < p->y - 500) { e->floor = p->y; if (y < p->y) { e->y = (s32) p->y << 16; e->vy = 0; } }
            if (t < 30 || !touches(dx, dy, dz, 197, 200) || (m->action & ACT_FLAG_AIR && e->size < 2)) return;
            sKeys |= 1 << e->size;
            sound_on(SND_STAR_SOUND, 255);
            use(e->row, x, y, z, 0); m->interactObj = m->usedObj = &sUsed; m->hurtCounter = 0; m->healCounter = 31;
            if (e->size == 2) { jingle(SND_JINGLE_KEY); set_mario_action(m, ACT_JUMBO_STAR_CUTSCENE, 0); film_starts(FILM_STAR); } else { jingle(SND_JINGLE_KEY); set_mario_action(m, ACT_STAR_DANCE_NO_EXIT, 1); }
            bowser_to(e, B_TAKEN);
            return;
        case B_TAKEN: if (t == 110 && e->size != 2 && p->a >= 0) { sJustWarped = 1; go(p->a, 0); gWarp.wipe = WIPE_MARIO; } return;
    }
    if (e->r != fades) { s16 r = e->r + (fades ? 20 : -20); e->r = r > 255 ? 255 : r < 0 ? 0 : r; }
    if (e->speed > 0) { /* apply_drag_to_value: a thousandth of the square of each of x and z: less when he goes askew */
        s16 v = e->speed >> 4, a = mag(sine(go_to)), b = mag(cosine(go_to));
        e->speed -= q15(mul_32(v, v) >> 6, q15(q15(a, a), a) + q15(q15(b, b), b));
    }
    is = heavy(e, go_to, 0, stays);
    if ((is & G_LANDED) && was < 0) {
        if (e->state == B_THROWN || e->state == B_MINE || e->state == B_DEAD) {
            if (!e->wall) {
                if (++e->run < 4) { sound_on(SND_BOWSER_WALK, 240); puffs(x, y, z, 60); }
                e->vy = -mul_8(was, 179);                                   /* he bounces */
                if (e->vy < 5 * 256 || (e->state == B_MINE && e->run > 2)) { e->vy = 0; e->speed = 0; e->wall = e->state == B_DEAD ? 2 : 1; e->timer = 0; }
            }
        } else if (e->wall == 1 && (e->state == B_BIGJUMP || e->state == B_QUICK || e->state == B_ONTO)) {
            u8 s = e->state;
            bowser_landed(e, far); e->wall = 2; e->timer = 0;
            if (s == B_BIGJUMP && e->size == 2) bowser_falls_on(e->x >> 16, e->z >> 16);
            if (s == B_BIGJUMP) e->jump &= ~2;
            if (s != B_QUICK && e->size == 1) bowser_to(e, B_TILT);
        }
    }
    if ((is & G_LAVA) || (s16) (e->y >> 16) < p->y - 1000) { if (e->state == B_DEAD) { e->x = e->z = 0; e->y = (s32) p->y << 16; e->floor = p->y; e->wall = 2; e->timer = 0; } else if (e->state != B_ONTO) bowser_to(e, B_ONTO); }
    if ((is & G_EDGE) && e->state == B_CHARGE) bowser_to(e, B_EDGE);
    if (!sCarried) sHolds = 0;
    if (sCarried == 1 && sHolds == e) { bowser_to(e, B_HELD); e->speed = 0; return; }
    if (e->state == B_DEAD || e->state == B_THROWN || e->state == B_MINE || e->r < 100) return;
    x = e->x >> 16; y = e->y >> 16; z = e->z >> 16; dx = x - mx; dy = y - my; dz = z - mz;
    {   /* his tail */
        s16 tx = x - q15(230, sine(e->yaw)) - mx, tz = z - q15(230, cosine(e->yaw)) - mz;
        if (touches(tx, dy, tz, 167, 150) && e->state != B_TILT) { sHolds = e; return; }
    }
    if (touches(dx, dy, dz, 177, 300)) hurt(x, y, z, 2);
}
static void bowser_flies(struct Enemy *e) { /* Mario lets go */
    s16 v = mag(gMarioState->angleVel[1]), speed = (s16) ((s32) v * 6 / 257);           /* v / 3000 * 70 */
    if (speed > 90) speed = speed * 5 / 2;
    if (speed < 5) speed = 5;
    e->target = e->yaw = gMarioState->faceAngle[1];
    e->x = (s32) (mx + q15(322, sine(e->yaw)) - q15(42, cosine(e->yaw))) << 16; e->z = (s32) (mz + q15(322, cosine(e->yaw)) + q15(42, sine(e->yaw))) << 16; e->y = (s32) (my + 86) << 16;
    e->speed = q15(speed * 16, cosine(v)); e->vy = q15(speed, sine(v)) * 256; e->floor = my - 500;
    bowser_to(e, B_THROWN);
}
static void wave_step(void) { /* the ring round where he landed: he must jump over it */
    s16 dx, dz, r;
    u16 d;
    if (!sWave.time) return;
    if (++sWave.time > 70) { sWave.time = 0; return; }
    if (gMarioState->action & ACT_FLAG_AIR) return;
    dx = mx - sWave.x; dz = mz - sWave.z; r = sWave.time * 10;
    if (mag(dx) > 4000 || mag(dz) > 4000 || my > sWave.y + 200) return;
    d = root(mul_32(dx >> 1, dx >> 1) + mul_32(dz >> 1, dz >> 1)) << 1;
    if ((d > r * 19 / 10 && d < r * 24 / 10) || (d > r * 4 && d < r * 48 / 10)) gMarioState->marioObj->oInteractStatus |= INT_STATUS_MARIO_SHOCKWAVE;
}

static u16 bowser_looks(const struct Enemy *e) { /* which of his pictures: the animations of bowser.inc.c, where they show most */
    s16 t = e->timer;
    switch (e->state) {
        case B_CHARGE: return e->wall == 1 ? SHAPE_BOWSERRUNS + (t % 19 % 10 > 4 ? 8 : 0) : e->wall == 0 ? SHAPE_BOWSERCROUCHES : SHAPE_BOWSER;
        case B_BREATH: return t > 40 && t < 80 ? SHAPE_BOWSERBREATHES : SHAPE_BOWSER;
        case B_FLOOR: return t < 14 ? SHAPE_BOWSERBREATHES : SHAPE_BOWSER;
        case B_SKY: return t > 14 && t < 48 ? SHAPE_BOWSERUP : SHAPE_BOWSER;
        case B_DANCE: return t > 20 && t < 45 ? SHAPE_BOWSERDANCES : SHAPE_BOWSER;
        case B_BIGJUMP: case B_QUICK: case B_ONTO: return e->wall == 1 ? SHAPE_BOWSERJUMPS : e->wall && t > 12 ? SHAPE_BOWSER : SHAPE_BOWSERCROUCHES;
        case B_HELD: case B_THROWN: return SHAPE_BOWSERCROUCHES;
        case B_MINE: return e->wall ? SHAPE_BOWSERCROUCHES : SHAPE_BOWSER + 8;
        case B_DEAD: return SHAPE_BOWSER + 8;
    }
    return SHAPE_BOWSER;
}
static NOINLINE void wave_drawn(void) {
    u8 i;
    if (sWave.time) { /* two rings that grow, where they hurt: 19 to 24 and 40 to 48 times the steps */
        for (i = 0; i < 23; i++) { u16 w = i < 9 ? i * 7282 : i * 4681; s16 r = sWave.time * (i < 9 ? 21 : 44); render_speck(sWave.x + q15(r, sine(w)), sWave.y + 10, sWave.z + q15(r, cosine(w)), SHAPE_WHITE, 128 + sWave.time * 5); }
        render_cloud(sWave.x, sWave.y, sWave.z);
    }
}
static NOINLINE u8 hand_looks(const struct Enemy *e, u8 a) { /* eyerok.inc.c's animations, where they show most, tools/cutouts.py: 0 the fist, 5 open, each from five sides; 10 its eye shut, 11 asleep, 12 it wakes, 13 dies, 14 half open. a: from where, of 8 */
    static const u8 kSide[] = { 0, 1, 2, 2, 2, 4, 4, 3 };
    s16 t = e->timer;
    u8 side = kSide[e->size ? (8 - a) & 7 : a];
    switch (e->state) {
        case E_SLEEP: return sEye.state == 0 ? 11 : (u16) mag((s16) (e->x >> 16) - sRows[e->row].x) > 200 ? 12 : side;
        case E_OPEN: return t < 8 ? side : t < 20 ? 14 : 5 + side;
        case E_EYE: return side == 0 && (t & 63) < 4 && t > 4 ? 10 : 5 + side;
        case E_CLOSE: return t < 10 ? 14 : side;
        case E_HIT: return t < 10 ? 5 + side : 14;
        case E_RECOVER: case E_ACTIVE: return 14;
        case E_DIES: return t < 8 ? 5 + side : t < 16 ? 14 : 13;
    }
    return side;
}
static int boss_drawn(const struct Enemy *e, s16 x, s16 y, s16 z, u16 a) { /* 0: as the others */
    u8 i;
    a = (u16) (a + 0x1000) >> 13;
    if (e->kind == BIGBOO) {
        if (e->scale < 16) return 1;
        if (e->state == 5) render_actor_flat(x, y + 10, z, SHAPE_CAGE, 256, 0); else {
            s16 full = e->size > 2 ? 512 : 384 + 128 * e->walk, o = e->state == 4 ? e->run : (s16) ((s32) e->scale * 640 / full) - 385;
            if (e->state == 4 && o < 10) return 1;
            if (e->size == 3) render_actor_flat(x, y + 10, z, SHAPE_CAGE, 256, 0);     /* what it has swallowed */
            if (e->state != 2 && e->state != 3) seen_through(o);
            render_actor_flat(x, y + mul_8(60, e->scale), z, SHAPE_FOES + 32 + a, e->scale, 0);
            render_fade = 0;
        }
        return 1;
    }
    if (e->kind == WIGGLER) {
        for (i = 0; i < 3; i++) if (!render_behind(sWorm[i].x, sWorm[i].y, sWorm[i].z, 100)) render_actor_flat(sWorm[i].x, sWorm[i].y, sWorm[i].z, SHAPE_WIGGLER, e->scale, 0);
        render_low = e->h2 >> 2;
        render_actor_flat(x, y, z, SHAPE_WIGGLERHEAD + a, e->scale, 0);
        render_low = 256;
        return 1;
    }
    if (e->kind == EYEROK) { u8 k = hand_looks(e, a); render_actor_flat(x, y, z, e->size ? SHAPE_FIST + 13 + k : k < 13 ? SHAPE_FIST + k : SHAPE_HAND + k - 13, 384, 0); return 1; }
    if (e->kind == BOWSER) {
        if (e->state == B_KEY && e->size == 2 && e->timer < 63) { /* he fades where he lies */
            seen_through(255 - 4 * e->timer); render_actor_flat(sWorm[0].x, sWorm[0].y, sWorm[0].z, SHAPE_BOWSER + 8 + ((u16) (a * 0x2000 + e->yaw - sWorm[1].x) >> 13), 256, 0); render_fade = 0;
        }
        if (e->state == B_KEY) { render_actor_flat(x, y + (e->size == 2 ? 110 : 165), z, e->size == 2 ? SHAPE_STAR : SHAPE_KEYSTANDS, e->size == 2 ? 512 : 128, 0); return 1; }
        if (e->state == B_TAKEN || e->r < 30) return 1;
        seen_through(e->r);
        if (e->state == B_DEAD && e->wall == 3) render_thin = e->timer < 40 ? 256 - 5 * e->timer : 51;
        render_actor_flat(x, y, z, bowser_looks(e) + a, e->state == B_DEAD && e->wall == 3 && e->timer > 40 ? 256 - (e->timer - 40) * 5 / 2 : e->scale, 0);
        render_fade = 0; render_thin = 256;
        return 1;
    }
    return 0;
}
