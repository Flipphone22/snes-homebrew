/* The characters and the smaller things: part of objects.c, after foes2.inc, before foe(). The large numbers are the decomp's. speed: 16 is 1, vy: 256 is 1, but where foe_flies is used
   both are 256. A row's a: the number of its path or what it says, b: the row of the star it leaves */
static struct { u8 state, cheated; } sRace;     /* 1 on, 2 Mario was first, 3 the other one */
struct Ring { s16 x, y, z; u16 pitch, yaw; s16 op, t, avg; u8 n, up, how, gone, seed[3]; };     /* how: 1 it is there, 2 he had it: it bursts, 4 on which side of it he is; avg: its size, 4096 is 1 */
/* Where a school's fish are elsewhere: pool(). The one level with rings has more fish, and those at the end of bank 41 */
#ifdef ON_PC
static struct Ring sRings[5];
#else
#define sRings ((struct Ring *) 0x417F80)
typedef char rings_fit[5 * sizeof(struct Ring) <= 0x80 ? 1 : -1];
#endif
static u8 sRingNext, sRingLast, sRingGot;
static void rings_none(void) { u8 i; if (CROWDED(gLevel)) for (i = 0; i < 5; i++) sRings[i].how = 0; }
static u8 sBooks, sBookOut;         /* how many of the shelf's three books he has pushed, in their order */

static const s16 *line_of(s16 n) { return (const s16 *) (sBase + ((const u16 *) (sBase + sThings->at_paths))[n]) + 1; }
static struct { u8 kind, param; s16 row; } sWho[4] FAR;       /* the last answers of who(); from flocks_none() on */
static NOINLINE s16 who(u8 kind, u8 param) {
    u8 k = param & 3;
    u16 i;
    if (sWho[k].kind == kind && sWho[k].param == param) return sWho[k].row;
    sWho[k].kind = kind; sWho[k].param = param;
    for (i = 0; i < sCount; i++) if (sRows[i].kind == kind && sRows[i].param == param) return sWho[k].row = i;
    return sWho[k].row = -1;
}
static s16 dist(s16 dx, s16 dz) { return root(mul_32(dx >> 2, dx >> 2) + mul_32(dz >> 2, dz >> 2)) << 2; }
static u16 pitch_to(s16 dx, s16 dy, s16 dz) { return turn_to(dist(dx, dz) >> 1, -(dy >> 1)); }       /* down is more */
static s16 off_home(const struct Placed *p) { s16 a = mag(mx - p->x), b = mag(mz - p->z); return a > b ? a : b; }

/* to the next point of its path (wall); 1: that was the last. target, r2: where to */
static __attribute__((noinline)) u8 along(struct Enemy *e, const s16 *q) {
    const s16 *a = q + 3 * e->wall, *b = a + 3;
    s16 wx = b[0] - (s16) (e->x >> 16), wy = b[1] - (s16) (e->y >> 16), wz = b[2] - (s16) (e->z >> 16);
    e->target = turn_to(wz, wx); e->r2 = pitch_to(wx, wy, wz);
    if (mul_32(b[0] - a[0], wx) + mul_32(b[1] - a[1], wy) + mul_32(b[2] - a[2], wz) > 0) return 0;
    return ++e->wall >= q[-1] - 1;
}
static void pitch_turn(struct Enemy *e, s16 to, s16 by) { slow_to(&e->jump, to, by); }      /* jump: how it is pitched */
static void swim(struct Enemy *e) { /* along its yaw and pitch */
    s16 v = q15(e->speed, cosine(e->jump));
    e->x += (s32) q15(v, sine(e->yaw)) << 12; e->z += (s32) q15(v, cosine(e->yaw)) << 12; e->y -= (s32) q15(e->speed, sine(e->jump)) << 12;
}

static void taken(void) { mario_drop_held_object(gMarioState); set_mario_action(gMarioState, ACT_IDLE, 0); }     /* or his action would ask what he holds */

/* what can be carried: 9 he has it, 10 he has put it down */
static u8 carried(struct Enemy *e) {
    struct MarioState *m = gMarioState;
    if (sHolds == e && sCarried && e->state != 9) foe_to(e, 9);
    if (e->state != 9) return 0;
    if (sCarried == 2 && m->heldObj) { e->x = (s32) (mx + q15(50, sine(m->faceAngle[1]))) << 16; e->z = (s32) (mz + q15(50, cosine(m->faceAngle[1]))) << 16; e->y = (s32) (my + 60) << 16; e->yaw = m->faceAngle[1]; }
    else if (m->action != ACT_PICKING_UP && m->action != ACT_DIVE && m->action != ACT_DIVE_SLIDE && m->action != ACT_DIVE_PICKING_UP) { sHolds = 0; sCarried = 0; foe_to(e, 0); }
    return 1;
}

/* ---------- a star that was not there: walk: its row */
static u8 pale(s16 row) { u8 i; for (i = 0; i < sPale.n; i++) if (sPale.row[i] == row) return 1; return 0; }
static u8 star_here(s16 x, s16 y, s16 z, s16 row) { /* -2: the one for a hundred coins. 0: there is no room yet */
    struct Enemy *e = foe_new(LOOSE, x, y, z, 0);
    if (!e) { if (row >= 0) show(row, 1); return 0; }
    e->walk = row; e->vy = 0; e->timer = 0; e->scale = 256;
    sound_on(SND_STAR_APPEARS, 255); jingle(SND_JINGLE_APPEARS);
    return 1;
}
static NOINLINE void loose(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    if (!(sTime & 15)) sound_at(SND_STAR_HUM, dx, dz);
    if (++e->timer < 30) { e->y += 5L << 16; return; }
    if (touches(dx, dy, dz, 117, 100)) { s16 row = e->walk; e->on = 0; if (row == -2) star_100(); else star(row); }
}

/* ---------- penguins. size: 0 the mother's own, 1 another, 2 the mother, 3 the racer, 4 the one in the snow */
static NOINLINE void baby(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) { /* 0 stands, 1 comes, 2 goes, 3 slides as he does, 4 gets up, 5 is with her */
    s16 more = (e->row & 7) * 12, t, k;
    u8 dives = gMarioState->action == ACT_DIVE_SLIDE;
    if (carried(e)) { if (sTime % 30 == 0) sound_on(SND_BABY, 220); return; }
    t = e->timer++;
    switch (e->state) {
        case 0: case 10:
            e->speed = 0; e->state = 0;
            k = who(PENGUIN, 2);
            if (k >= 0 && mag(sRows[k].x - (s16) (e->x >> 16)) < 1000 && mag(sRows[k].z - (s16) (e->z >> 16)) < 1000 && mag(sRows[k].y - (s16) (e->y >> 16)) < 1000) { foe_to(e, 5); e->run = k; }
            else if (far < 1000 && far > 600 + more) foe_to(e, 1); else if (far < 300 + more) foe_to(e, 2);
            break;
        case 1: e->speed = 48; foe_turn(e, to, 0x600); if (far < 300 + more || far > 1100) foe_to(e, 0); break;
        case 2: e->speed = 48; foe_turn(e, to + 0x8000, 0x600); if (far > 500 + more) foe_to(e, 0); break;
        case 3: if (t == 6) sound_at(SND_BABY_PENGUIN_DIVE, dx, dz); if (t > 25 && !dives) foe_to(e, 4); break;
        case 4: if (t > 20) e->speed = 0; if (t > 40) foe_to(e, 0); break;
        case 5: {
            s16 ax = sRows[e->run].x - (s16) (e->x >> 16), az = sRows[e->run].z - (s16) (e->z >> 16);
            e->speed = far < 1000 ? 32 : 0;
            foe_turn(e, turn_to(az, ax) + (mag(ax) > 200 || mag(az) > 200 ? 0 : 0x8000), 0x400);
        }
    }
    if (dives && e->state != 3 && e->state != 4) foe_to(e, 3);
    if (e->speed && !(sTime & 7)) sound_at(SND_BABY_STEP, dx, dz);
    heavy(e, e->yaw, 40, 1);
    to_hold(e, 40, 40);
}
static NOINLINE void mother(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) { /* 0 has lost hers, 1 looks at what he has brought, 2 after that */
    const struct Placed *p = &sRows[e->row];
    u8 has = sCarried == 2 && sHolds && sHolds->kind == PENGUIN;
    e->speed = 0;
    if (e->state == 0) {
        if (has && far < 300) foe_to(e, 1);
        else if (!e->run) { if (!has && can_talk(dx, dy, dz, 300) && say(57)) e->run = 1; } else if (far > 450) e->run = 0;
        if (sTime % 60 == 0 && far < 1500) sound_at(SND_BABY, dx, dz);
    } else if (e->state == 1) {
        if (!has) foe_to(e, 0);
        else if (say(sHolds->size ? 59 : 58)) {
            if (!sHolds->size) { leaves_star(p); foe_to(e, 2); } else foe_to(e, 2);
            taken();
        }
    } else if (has && far < 1000) {
        s16 h = off_home(p);
        if (h > 800) e->run = 1; else if (h < 700) e->run = 0;
        if (!e->run) { e->speed = 160; foe_turn(e, to, 0x400); }
    }
    heavy(e, e->yaw, 60, 1);
    if (touches(dx, dy, dz, 237, 300)) shoved(e->x >> 16, e->z >> 16, 239);
}
static NOINLINE void penguin_races(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) { /* 0 waits, 1 asks, 2 goes to the start, 3 slides, 4 hits the wall, 5 turns to him, 6 says who won, 7 nothing more. run: a wait, or how long Mario has been in the air */
    const struct Placed *p = &sRows[e->row], *q;
    s16 t = e->timer++, k, v;
    u8 is, r;
    switch (e->state) {
        case 0: if (t > e->run && dy <= 0 && can_talk(dx, dy, dz, 400)) foe_to(e, 1); break;
        case 1: r = say(55); if (r == 1) { foe_to(e, 2); e->vy = 60 * 256; e->wall = 0; } else if (r) { foe_to(e, 0); e->run = 60; } break;
        case 2: foe_turn(e, 0x4000, 2500); if (t == 50) { sound_on(SND_GUN, 240); song(SONG_SLIDE); foe_to(e, 3); e->speed = 320; e->walk = e->run = 0; sRace.state = 1; sRace.cheated = 0; } break;
        case 3:
            if (along(e, line_of(p->a))) { foe_to(e, 4); if (sRace.state == 1) sRace.state = 3; break; }
            r = e->wall >= 35;
            slow_to(&e->walk, dy < 100 || r ? -500 : 1000, dy < 100 || r ? 100 : 30);
            v = (e->walk + dy) / 10; k = r ? 60 : 70;
            if (v < k) v = k; if (v > 150) v = 150;
            slow_to(&e->speed, v * 16, 6);
            foe_turn(e, e->target, e->speed);
            sound_at(SND_ROUGH_SLIDE, dx, dz);
            if (t % 25 == 24) smoke((e->x >> 16) - q15(100, sine(e->yaw)), e->y >> 16, (e->z >> 16) - q15(100, cosine(e->yaw)), 1024);
            if (gMarioState->action & ACT_FLAG_AIR) { if (++e->run > 60) sRace.cheated = 1; } else e->run = 0;
            k = who(GOAL, 1);
            if (k >= 0 && sRace.state == 1) { q = &sRows[k]; if (mag(mx - q->x) < 1000 && mag(my - q->y) < 1000 && q->z - mz > 0 && q->z - mz < 1000) sRace.state = 2; }
            k = who(GOAL, 2);
            if (k >= 0) { q = &sRows[k]; if (mag(mx - q->x) < 500 && mag(my - q->y) < 500 && mag(mz - q->z) < 500) sRace.cheated = 1; }
            break;
        case 4: if (!e->speed && t > 40) foe_to(e, 5); if (t > 150) e->speed = 0; break;
        case 5: if (foe_turn(e, 0, 200)) { e->speed = 0; if (can_talk(dx, dy, dz, 400)) foe_to(e, 6); } else e->speed = 64; break;
        case 6: if (say(sRace.state != 2 ? 37 : sRace.cheated ? 132 : 56)) { if (sRace.state == 2 && !sRace.cheated) leaves_star(p); song(0); foe_to(e, 7); } break;
    }
    is = heavy(e, e->yaw, 100, e->state == 5);
    if (e->state == 4 && t > 5 && e->speed && (is & G_WALL)) { e->speed = 0; e->timer = 0; sound_at(SND_POUNDING_LOUD, dx, dz); }
    if (dy < 200 && dy > -200) keep_off(e, 200);
}
static s16 sGuard[3];               /* where the wind does not blow: behind the large one */
static NOINLINE void penguin_walks(struct Enemy *e, s16 dx, s16 dy, s16 dz) { /* 0 to one end of the ledge, 1 turns, 2 back, 3 turns */
    static const s8 kSpeed[6] = { 6, 0, 12, 0, -6, 0 };
    s16 x = e->x >> 16, t = e->timer++;
    if (e->state == 0) { if (++e->run > (e->walk ? 30 : 60)) { e->run = 0; if (++e->walk > 5) e->walk = 0; } e->speed = kSpeed[e->walk] * 16; if (x < 300) foe_to(e, 1); }
    else if (e->state == 2) { e->speed = 12 * 16; if (x > 1700) foe_to(e, 3); }
    else { e->speed = 0; e->yaw += 0x400; if (t == 31) { foe_to(e, e->state == 1 ? 2 : 0); e->run = e->walk = 0; } }
    if (e->speed && !(sTime & 15)) sound_at(SND_PENGUIN_STEP, dx, dz);
    heavy(e, e->yaw, 0, 0);
    sGuard[0] = (s16) (e->x >> 16) + 12; sGuard[1] = e->y >> 16; sGuard[2] = (s16) (e->z >> 16) + 126;
    if (dy < 500 && dy > -200) keep_off(e, 190);
}

/* ---------- Koopa the Quick. size: 0 on the battlefield, 1 on the island. 0 waits, 1 asks, 2 the start, 3 runs, 4 jumps, 5 slows down, 6 waits for him, 7 nothing more */
static NOINLINE void koopa_races(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    const struct Placed *p = &sRows[e->row], *g;
    s16 t = e->timer++, k = who(GOAL, 0), v;
    u8 is, r;
    if (sRace.state == 1 && k >= 0) { /* who is there first? */
        g = &sRows[k];
        if (mag(g->x - mx) < 400 && mag(g->z - mz) < 400 && mag(g->y - my) < 400) { sRace.state = 2; gShown.timing = 1; jingle(SND_JINGLE_RACE); song(0); }
        else if (mag(g->x - (s16) (e->x >> 16)) < 400 && mag(g->z - (s16) (e->z >> 16)) < 400 && mag(g->y - (s16) (e->y >> 16)) < 400) { sRace.state = 3; gShown.timing = 1; song(0); }
    }
    switch (e->state) {
        case 0: e->speed = 0; if (t > e->run && can_talk(dx, dy, dz, 400)) foe_to(e, 1); break;
        case 1: r = say(e->size ? 9 : 5); if (r == 1) { foe_to(e, 2); sRace.cheated = 0; e->wall = 0; } else if (r) { foe_to(e, 0); e->run = 60; } break;
        case 2: if (t == 50) { sound_on(SND_GUN, 240); song(SONG_SLIDE); sRace.state = 1; foe_to(e, 3); gShown.time = 0; gShown.timing = 2; } break;
        case 3: case 4:
            if (along(e, line_of(p->a))) { foe_to(e, 5); break; }
            v = sRace.state == 2 && far > 1500 && e->wall < 28 ? 8 : e->size ? 6 : 4;
            foe_turn(e, e->target, v * 150);
            if (e->state == 3) { slow_to(&e->speed, v * 96 + q15(v * 96, sine(e->r2)), v * 2); if (!(sTime & 3)) sound_at(SND_KOOPA_RUN, dx, dz); }
            break;
        case 5: slow_to(&e->speed, 0, 16); if (!e->speed) foe_to(e, 6); break;
        case 6:
            if (can_talk(dx, dy, dz, 400) && say(sRace.state != 2 ? 41 : sRace.cheated ? 6 : e->size ? 31 : 7)) { if (sRace.state == 2 && !sRace.cheated) leaves_star(p); sRace.state = 0; foe_to(e, 7); }
            break;
    }
    is = heavy(e, e->yaw, 40, e->state == 3);
    if (e->state == 3 && (is & G_WALL)) e->vy = 20 * 256;
    if (e->state == 3 && (is & G_EDGE)) { e->vy = e->wall >= 8 ? 80 * 256 : 40 * 256; e->falls = 6 * 256; foe_to(e, 4); }
    if (e->state == 4 && t > 2 && (is & G_DOWN)) { e->falls = 4 * 256; foe_to(e, 3); }
    if (dy < 300 && dy > -160) keep_off(e, e->state == 3 ? 180 : 140);
}

/* ---------- Mips. 0 waits, 1 runs along the path whose start is nearest to him and furthest from Mario, 2 sits: he has given his star */
static NOINLINE void mips(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    const struct Placed *p = &sRows[e->row];
    if (carried(e)) {
        if (sCarried == 2 && !e->walk && say(84)) { e->walk = 1; taken(); star_here(e->x >> 16, (s16) (e->y >> 16) + 100, e->z >> 16, p->b); }
        return;
    }
    e->timer++;
    if (e->state == 10) { e->speed = 0; e->state = e->walk ? 2 : 0; }
    if (e->state == 0) {
        e->speed = 0;
        if (far < 500 && dy < 500 && dy > -500) {
            u8 i;
            s32 best = -1;
            for (i = 0; i < 10; i++) {
                const s16 *q = line_of(p->a + i);
                if (mag(q[0] - (s16) (e->x >> 16)) < 800 && mag(q[1] - (s16) (e->y >> 16)) < 800 && mag(q[2] - (s16) (e->z >> 16)) < 800) {
                    s32 d = mul_32(q[0] - mx, q[0] - mx) + mul_32(q[2] - mz, q[2] - mz);
                    if (d > best) { best = d; e->run = p->a + i; }
                }
            }
            if (best >= 0) { e->wall = 0; foe_to(e, 1); }
        }
    } else if (e->state == 1) {
        e->speed = 640;
        if (along(e, line_of(e->run))) foe_to(e, 0);
        e->yaw = e->target;
        if (!(e->timer & 7)) sound_at(WHOLE(*(f32 []) { find_water_level(e->x >> 16, e->z >> 16) }) > (s16) (e->y >> 16) ? SND_MIPS_RABBIT_WATER : SND_MIPS, dx, dz);
    } else e->speed = 0;
    heavy(e, e->yaw, 30, 0);
    to_hold(e, 50, 75);
}

/* ---------- Ukiki. size 0: the one that opens the cage, 1: the thief. 0 sits, 1 runs from him, 2 jumps, 3 to the cage, 4 waits there, 5 jumps on it, 6 turns with it */
static NOINLINE void ukiki(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) {
    const struct Placed *p = &sRows[e->row];
    struct MarioState *m = gMarioState;
    s16 t, v = (s16) (s32) m->forwardVel, c;
    u8 is, has = sAway[0] & 2;
    if (carried(e)) {
        if (sCarried != 2) return;
        if (e->walk) { e->walk--; return; }
        if (!e->size) {
            u8 r;
            if (my < p->y - 100) return;
            r = say(79);
            if (r == 1) { taken(); foe_to(e, 3); e->wall = 0; } else if (r) e->walk = 60;
        } else if (!has || e->wall == 1) { if (!e->wall && !lose_cap(2)) return; e->wall = 1; if (say(100)) { e->wall = 0; taken(); foe_to(e, 2); e->vy = 45 * 256; e->yaw = m->faceAngle[1] + 0x8000; } }
        else if (say(101)) { sAway[0] = 0; m->flags &= ~MARIO_CAP_ON_HEAD; m->flags |= MARIO_NORMAL_CAP | MARIO_CAP_IN_HAND; taken(); foe_to(e, 1); set_mario_action(m, ACT_PUTTING_ON_CAP, 0); }        /* mario_retrieve_cap */
        return;
    }
    t = e->timer++;
    switch (e->state) {
        case 0: case 10:
            e->speed = 0; e->state = 0;
            if (e->size && !has && far > 700 && far < 1000) { e->speed = 0; foe_turn(e, to, 0x800); }
            else if (far < 300 && (!e->size || has || t > 60)) foe_to(e, 1);
            if (t % 90 == 40 && far < 1500) { static const u16 kSays[4] = { SND_UKIKI_STEP_LEAVES, SND_UKIKI, SND_UKIKI_CHATTER_LONG, SND_UKIKI_CHATTER_IDLE }; sound_at(kSays[chance() & 3], dx, dz); } /* he scratches himself, screams, claps, stands on his hands */
            break;
        case 1:
            foe_turn(e, to + 0x8000, 0x800);
            v = v * 9 / 10; if (v < 20) v = 20; e->speed = v * 16;
            if (t % 10 == 1) sound_at(SND_UKIKI_STEP_DEFAULT, dx, dz);
            if (far > 400) foe_to(e, 0);
            break;
        case 2: if (t == 1) sound_at(SND_UKIKI_CHATTER_LONG, dx, dz); e->speed = 160; break;
        case 3: if (along(e, line_of(p->a))) { e->speed = 0; foe_to(e, 4); break; } e->speed = 160; foe_turn(e, e->target, 0x400); break;
        case 4: foe_turn(e, to, 0x400); if (can_talk(dx, dy, dz, 200) && say(80)) { foe_to(e, 5); e->vy = 55 * 256; e->speed = 36 * 16; } break;
        case 5: case 6:
            for (c = 0; c < sCount && !(sRows[c].kind == SOLID && (sRows[c].b & 255) == 3); c++) {}
            if (c == sCount) { e->on = 0; return; }
            if (e->state == 5) {
                s16 ax = sRows[c].x - (s16) (e->x >> 16), az = sRows[c].z - (s16) (e->z >> 16);
                e->yaw = turn_to(az, ax);
                if (mag(ax) < 50 && mag(az) < 50) e->speed = 0;
                e->x += (s32) q15(e->speed, sine(e->yaw)) << 12; e->z += (s32) q15(e->speed, cosine(e->yaw)) << 12;
                e->vy -= 4 * 256; e->y += (s32) e->vy << 8;
                if (e->vy < 0 && (s16) (e->y >> 16) <= sRows[c].y + 150) { e->x = (s32) sRows[c].x << 16; e->z = (s32) sRows[c].z << 16; e->y = (s32) (sRows[c].y + 150) << 16; foe_to(e, 6); jingle(SND_JINGLE_PUZZLE); }
                return;
            }
            e->yaw += 0x800;
            if (t < 32) return;
            show(c, 0); door_shown(sRows[c].param, 0); not_solid(c); puff(sRows[c].x, sRows[c].y, sRows[c].z); breaks_small(sRows[c].x, sRows[c].y, sRows[c].z);
            leaves_star(p); sGone[e->row >> 3] |= 1 << (e->row & 7); e->on = 0;
            return;
    }
    is = heavy(e, e->yaw, e->state == 3 ? 0 : 40, e->state == 1);
    if (e->state == 1 && (is & (G_WALL | G_EDGE)) && far < 200) { foe_to(e, 2); e->vy = 45 * 256; e->yaw = to; }
    if (e->state == 2 && t > 2 && (is & G_DOWN)) foe_to(e, 1);
    if (is & G_LAVA) { e->x = (s32) p->x << 16; e->y = (s32) p->y << 16; e->z = (s32) p->z << 16; foe_to(e, 0); }
    if (e->state < 3) to_hold(e, 40, 40);
}

/* ---------- Hoot. 0 in his tree, 1 wants to talk, 2 flies about, 3 up with him, 4 carries him, 5 is tired */
static NOINLINE void hoot(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    const struct Placed *p = &sRows[e->row];
    struct MarioState *m = gMarioState;
    struct Surface *s;
    s16 x, y, z, f, bob = q15(12, cosine(sTime * 0x1999)), t = e->timer++;
    f32 fx, fy, fz;
    if (e->state == 0) { e->scale = 0; if (touches(dx, dy, dz, 137, 100)) { e->state = 1; e->scale = 256; sound_on(SND_BIRD, 230); } return; }
    if (e->state > 2 && m->action != ACT_RIDING_HOOT) { e->state = 2; e->run = 30; }
    if (e->run && e->state == 2) e->run--;
    if (e->state <= 2) {
        s16 ax = p->x + 800 - (s16) (e->x >> 16), ay = p->y - 150 - (s16) (e->y >> 16), az = p->z + 300 - (s16) (e->z >> 16);
        foe_turn(e, turn_to(az, ax), 0x140); pitch_turn(e, pitch_to(ax, ay, az), 0x140);
        e->speed = 160;
        if (e->state == 1 && say(44)) e->state = 2;
    } else {
        s16 stick = (s16) (s32) m->controller->rawStickX;
        if (e->state == 3) { e->speed = 60 * 16; foe_turn(e, turn_to(-(s16) (e->z >> 16), -(s16) (e->x >> 16)), 0x500); e->jump = 0xCE38; if ((s16) (e->y >> 16) > 6500) foe_to(e, 4); }
        else {
            if (stick < 10 && stick > -10) stick = 0;
            e->speed = 20 * 16; e->yaw -= 5 * stick; e->jump = e->state == 4 ? 0x71C : 0;
            if (e->state == 4 && (s16) (e->y >> 16) < 2700) foe_to(e, 5);
            if (e->state == 5 && t > 60) m->marioObj->oInteractStatus |= INT_STATUS_MARIO_UNK7;
        }
        if (!(t & 15)) sound_on(SND_SWISH_WATER, 200);
    }
    swim(e);
    e->y -= (s32) bob << 16;
    x = e->x >> 16; y = e->y >> 16; z = e->z >> 16;
    if (x > 8000) x = 8000; if (x < -8000) x = -8000; if (z > 8000) z = 8000; if (z < -8000) z = -8000;
    e->x = (s32) x << 16; e->z = (s32) z << 16;
    if ((t & 1) || e->state > 2) {
        RAW(fx) = e->x; RAW(fy) = e->y; RAW(fz) = e->z;
        if (e->state > 2 && f32_find_wall_collision(&fx, &fy, &fz, 10.0f, 50.0f)) { e->x = RAW(fx); e->z = RAW(fz); m->marioObj->oInteractStatus |= INT_STATUS_MARIO_UNK7; }
        f = WHOLE(*(f32 []) { find_floor(fx, fy, fz, &s) });
        if (s && y < f + 125) { y = f + 125; e->y = (s32) y << 16; if (e->state <= 2) pitch_turn(e, -0x1800, 0xE38); }
    }
    if (e->state > 2) { sUsed.oPosX = e->x >> 16; sUsed.oPosY = e->y >> 16; sUsed.oPosZ = e->z >> 16; sUsed.oMoveAngleYaw = e->yaw; m->usedObj = &sUsed; return; }
    if (e->state == 2 && !e->run && (m->action & ACT_FLAG_AIR) && (m->action & ACT_ID_MASK) >= 0x80 && (m->action & ACT_ID_MASK) < 0x98 && (m->input & INPUT_A_DOWN) && touches(dx, dy, dz, 112, 75)) { /* interact_hoot */
        mario_stop_riding_and_holding(m);
        use(e->row, x, y, z, e->yaw); m->interactObj = m->usedObj = &sUsed; m->marioObj->oInteractStatus = 0;
        foe_to(e, 3); set_mario_action(m, ACT_RIDING_HOOT, 0);
    }
}

/* ---------- Yoshi, on the roof when he has all the stars. 0 stands, 1 walks, 2 talks, 3 gives, 4 to the edge, 5 off it */
static NOINLINE void yoshi(struct Enemy *e, s16 dx, s16 dy, s16 dz, u16 to) {
    static const s16 kAt[4][2] = { { 0, -5625 }, { -1364, -5912 }, { -1403, -4609 }, { -1004, -5308 } };
    s16 t = e->timer++, ax = kAt[e->run][0] - (s16) (e->x >> 16), az = kAt[e->run][1] - (s16) (e->z >> 16);
    if (gStarCount < 120) { e->on = 0; return; }
    e->speed = 0;
    switch (e->state) {
        case 0: if (t > 90) { u8 k = chance() & 3; if (k != e->run) { e->run = k; foe_to(e, 1); } } break;
        case 1: case 4:
            e->speed = 160; foe_turn(e, turn_to(az, ax), 0x500);
            if (!(t & 15)) sound_at(SND_YOSHI_WALK, dx, dz);
            if (mag(ax) < 200 && mag(az) < 200) { if (e->state == 1) foe_to(e, 0); else { foe_to(e, 5); sound_at(SND_ENEMY_ALERT1, dx, dz); e->speed = 800; e->vy = 40 * 256; e->yaw = 0xC001; } }
            break;
        case 2: if (foe_turn(e, to, 0x500) && say(161)) { foe_to(e, 3); e->walk = 25; } break;
        case 3: if (gMarioState->numLives >= 100) { sound_on(SND_ONE_UP, 230); e->run = 1; foe_to(e, 4); } else if (!(t & 3)) { gMarioState->numLives++; sound_on(SND_YOSHI_GAIN_LIVES, 230); } break;
        case 5: e->speed = 800; e->x += (s32) q15(800, sine(e->yaw)) << 12; e->vy -= 512; e->y += (s32) e->vy << 8; if ((s16) (e->y >> 16) < 2100) { e->on = 0; sGone[e->row >> 3] |= 1 << (e->row & 7); } return;
    }
    heavy(e, e->yaw, 0, 1);
    if (e->state < 2 && (gMarioState->input & INPUT_B_PRESSED) && can_talk(dx, dy, dz, 160)) foe_to(e, 2);
    if (touches((s16) (e->x >> 16) - mx, (s16) (e->y >> 16) - my, (s16) (e->z >> 16) - mz, 197, 150)) shoved(e->x >> 16, e->z >> 16, 187);
}

/* ---------- Klepto. size 1: he has the star, 0: he wants the cap. 0 goes round, 1 to another place, 2 turns to Mario, 3 dives, 4 was hit, 5 up again. run: which place, walk: how long yet */
static NOINLINE void klepto(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) {
    static const s16 kAt[3][2] = { { 2200, -2820 }, { -6200, -2800 }, { -6200, 1150 } };
    const struct Placed *p = &sRows[e->row];
    struct MarioState *m = gMarioState;
    s16 t = e->timer++, hx = e->size ? kAt[e->run][0] : p->x, hz = e->size ? kAt[e->run][1] : p->z, hy = e->size ? 1250 : p->y, x = e->x >> 16, y = e->y >> 16, z = e->z >> 16;
    s16 ax = hx - x, az = hz - z, d = dist(ax, az), turn;
    u16 home = turn_to(az, ax);
    u8 hit;
    if (e->state == 4) { /* he falls back */
        e->vy -= 512; e->y += (s32) e->vy << 8; e->speed = 0;
        if (t > 30) { foe_to(e, 5); e->jump = -0x2000; }
        return;
    }
    if (e->state == 5) { e->speed = 640; e->jump = -0x1800; if (y > hy + 300) foe_to(e, 0); }
    else if (e->state == 3) {
        slow_to(&e->speed, 960, 160);
        if (e->wall == 0) { foe_turn(e, to, 600); pitch_turn(e, pitch_to(-dx, -dy - 60, -dz), 600); if (dy < 160 || t > 90) e->wall = 1; }
        else { pitch_turn(e, -0x3000, 600); if (dy > 500 || t > 150) foe_to(e, 0); }
        if (far < 200 && dy > -50 && dy < 200 && !(m->action & (ACT_FLAG_SHORT_HITBOX | ACT_FLAG_BUTT_OR_STOMACH_SLIDE)) && lose_cap(1)) { sound_on(SND_WHOA, 230); }
    } else {
        slow_to(&e->speed, e->state == 1 ? 800 : 640, 2);
        if (e->state == 1) { if (d < 1800) { foe_to(e, 0); e->walk = 300 + (chance() & 255); } foe_turn(e, home, 400); }
        else {
            turn = 0x4000 - turn_to(300, d - 300);
            if ((s16) (e->yaw - home) < 0) turn = -turn;
            foe_turn(e, home + turn, 700);
            if (e->size) { if ((t > 60 && far > 2000) || t >= e->walk) { e->run = (e->run + 1 + (chance() & 1)) % 3; foe_to(e, 1); } }
            else if (e->state == 0 && t > 60 && far < 1000 && !(sAway[0] & 1)) { foe_to(e, 3); e->wall = 0; sound_at(SND_KLEPTO, dx, dz); }
        }
        pitch_turn(e, y > hy + 60 ? 0x600 : y < hy - 60 ? -0x600 : 0, 200);
    }
    if (!(t & 15)) sound_at(SND_SWISH_WATER, dx, dz);
    swim(e);
    if ((e->size || (sAway[0] & 1) || e->state == 3) && touches(dx, dy, dz, 197, 250) && !m->invincTimer) {
        hit = attack(dx, y, dz);
        if (hit) {
            sound_on(SND_KLEPTO_HIT, 240); sound_on(SND_HIT, 230);
            if (hit == 2) bounce_off(y + 250); else m->forwardVel = -16.0f;
            if (e->size == 1) { e->size = 0; leaves_star(p); }
            if (sAway[0] & 1) hat_new(x, y, z, e->yaw, 0);
            e->yaw = to + 0x8000; e->vy = 20 * 256; foe_to(e, 4);
        } else if (e->state == 3 && touches(dx, dy, dz, 117, 200)) hurt(x, y, z, 1);
    }
}

/* ---------- rings to swim through: five one after the other */
static u8 ring_side(const struct Ring *r) { /* the original leaves out how the ray's rings are turned: one goes through a plane that looks along z. The stream's lie flat */
    s16 dy = r->y - my - 80, dz = r->z - mz;
    if (r->up) return dy >= 0 ? 4 : 0;
    return mul_32(dy, cosine(r->pitch)) + mul_32(dz, sine(r->pitch)) >= 0 ? 4 : 0;
}
static NOINLINE void ring_new(s16 x, s16 y, s16 z, u8 up, u16 pitch, u16 yaw) {
    u8 i, k;
    struct Ring *r = sRings;
    for (i = 0; i < 5; i++, r++) if (!r->how) {
        r->x = x; r->y = y; r->z = z; r->pitch = pitch; r->yaw = yaw; r->up = up; r->op = up ? 70 : 150; r->t = 0; r->gone = 0; r->n = sRingNext++;
        for (k = 0; k < 3; k++) r->seed[k] = (u16) (0x1000 + (chance() & 0xFFF) - sTime * 0x1700) >> 8;
        r->how = 1 | ring_side(r);
        return;
    }
}
static NOINLINE u8 rings_step(void) { /* 1: that was the fifth. water_ring.inc.c */
    u8 i, side, fifth = 0;
    struct Ring *r = sRings;
    for (i = 0; i < 5; i++, r++) if (r->how) {
        s16 t = r->t, reach, dx, dy, dz;
        r->t = t + 1;
        if (r->how & 2) { r->op -= 10; if (r->op <= 0 || ++r->gone > 20) r->how = 0; continue; }
        r->avg = r->up ? 2048 + (s16) ((u32) mul_32(t, 3495) >> 6) : t >= 47 ? 5325 : 410 + t * 107;
        if (t > (r->up ? 225 : 150)) { r->op -= 2; if (r->op < 3) { r->how = 0; continue; } }
        reach = (s16) (mul_32(r->avg, 120) >> 12) + 24;
        dx = r->x - mx; dy = r->y - my - 80; dz = r->z - mz;
        /* so far off he cannot be in it before the next step: which side he is on is only asked near it */
        if (mag(dx) < 1000 && mag(dy) < 1000 && mag(dz) < 1000 && (side = ring_side(r)) != (r->how & 4)) {
            r->how ^= 4;
            if (mag(dx) < reach && mag(dy) < reach && mag(dz) < reach && mul_32(dx, dx) + mul_32(dy, dy) + mul_32(dz, dz) < mul_32(reach, reach)) {
                r->how |= 2;
                if (sRingGot && r->n != (u8) (sRingLast + 1)) sRingGot = 0;
                else {
                    sRingLast = r->n;
                    if (++sRingGot < 6) { number(sRingGot, r->x, r->y - 40, r->z); sound_on(SND_COLLECT_SECRET + sRingGot - 1, 230); }
                    if (sRingGot == 5) fifth = 1;
                }
            }
        }
        if (r->up) { r->y += 10; r->yaw += 0x100; }
        if (sRingGot == 4 && r->n == (u8) (sRingLast + 1)) r->op = q15(200, sine((u16) t << 12)) + 50;
    }
    return fifth;
}
static NOINLINE s16 times(s16 a, s16 b) { return q15(a, b); }
static NOINLINE void rolled(s16 (*t)[3], u16 pitch, u16 yaw) { /* its axes: first over, then round */
    s16 sp = sine(pitch), cp = cosine(pitch), sy = sine(yaw), cy = cosine(yaw);
    t[0][0] = cy; t[0][1] = 0; t[0][2] = -sy;
    t[1][0] = q15(sp, sy); t[1][1] = cp; t[1][2] = q15(sp, cy);
    t[2][0] = q15(cp, sy); t[2][1] = -sp; t[2][2] = q15(cp, cy);
}
/* The model is eight times as large as it is, so that a size fits. Its own animation tilts it to and fro within 59 steps; that, how it swells, and how it lies, are one matrix */
static NOINLINE void ring_drawn(const struct Ring *r, u16 mesh) {
    s16 a[3][3], o[3][3], s[3], dx = mag(r->x - mx), dy = mag(r->y - my), dz = mag(r->z - mz), sa, ca, sb, cb, most = 0;
    u16 turn = r->t * 1111u, at = sTime * 0x1700;
    u8 op = r->op, i, j;
    s32 big = (s32) r->avg + r->gone * 819;
    if (op < 3 || dx >= 5000 || dy >= 5000 || dz >= 5000 || mul_32(dx, dx) + mul_32(dy, dy) + mul_32(dz, dz) >= 25000000L) return;
    for (i = 0; i < 3; i++) {
        s32 n = big + q15(i == 1 ? 2048 : 410, sine(((u16) r->seed[i] << 8) + at));
        if (n < 0) n = -n;                              /* inside out it looks the same */
        s[i] = n < 200 ? 200 : n > 32000 ? 32000 : n;
        if (s[i] > most) most = s[i];
    }
    if (render_behind(r->x, r->y, r->z, most >> 4)) return;
    if (!render_fancy && (dx > 1000 || dy > 1000 || dz > 1000)) { render_actor_flat(r->x, r->y, r->z, SHAPE_RING, r->avg >> 4, 0); return; }
    sa = -q15(0x611, sine(turn)); sb = -q15(0x61C, cosine(turn));
    ca = cosine(sa); sa = sine(sa); cb = cosine(sb); sb = sine(sb);
    a[0][0] = 0; a[0][1] = -sb; a[0][2] = cb;
    a[1][0] = ca; a[1][1] = q15(sa, cb); a[1][2] = q15(sa, sb);
    a[2][0] = -sa; a[2][1] = q15(ca, cb); a[2][2] = q15(ca, sb);
    rolled(o, r->up ? 0x8000 : r->pitch, r->yaw);
    for (j = 0; j < 3; j++) { /* o[0][1] is 0 */
        s16 p = times(a[j][0], s[0]), q = q15(a[j][1], s[1]), r = q15(a[j][2], s[2]), *l = sLeaf[j];
        l[0] = q15(p, o[0][0]) + q15(q, o[1][0]) + q15(r, o[2][0]);
        l[1] = q15(q, o[1][1]) + q15(r, o[2][1]);
        l[2] = q15(p, o[0][2]) + q15(q, o[1][2]) + q15(r, o[2][2]);
    }
    if (!render_actor_grown(mesh_at(mesh + (op > 170)), r->x, r->y, r->z, sLeaf, most, a, o, s)) render_actor_flat(r->x, r->y, r->z, SHAPE_RING, r->avg >> 4, 0);
}
static u8 sRock FAR;               /* the boulders' shape */
static NOINLINE void boulder_drawn(const struct Enemy *e, s16 x, s16 y, s16 z) { /* half of it above its place, and more: oGraphYOffset */
    y += 270;
    if (render_behind(x, y, z, 310)) return;
    if (!render_mesh_room()) { render_actor_flat(x, y, z, SHAPE_BOWL, 624, 0); return; }
    rolled(sLeaf, e->jump, e->yaw);
    render_rot = 2;
    render_actor_mesh(mesh_at(sRock), x, y, z, sLeaf);
}
static u8 ring_time(s16 t) { return t == 0 || t == 50 || t == 150 || t == 200 || t == 250; }
static NOINLINE void manta(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    const struct Placed *p = &sRows[e->row];
    s16 x, y, z;
    if (along(e, line_of(p->a))) e->wall = 0;
    foe_turn(e, e->target, 0x80); pitch_turn(e, e->r2, 0x80);
    e->speed = 160; swim(e);
    x = e->x >> 16; y = e->y >> 16; z = e->z >> 16;
    if (!e->state) {
        if (e->timer == 300) e->timer = 0;
        if (ring_time(e->timer)) ring_new(x - q15(200, sine(e->yaw)), y + 10 + q15(200, sine(e->jump)), z - q15(200, cosine(e->yaw)), 0, e->jump + 0x4000, e->yaw);
    }
    if (rings_step() && !e->state) { e->state = 1; puff(x, y, z); leaves_star(p); }
    if (!(e->timer++ & 31)) sound_at(SND_MOVING_WATER, dx, dz);
    if (touches(dx, dy, dz, 247, 60)) hurt(x, y, z, 3);
}
static NOINLINE void jetring(struct Enemy *e) {
    if (!e->state) {
        if (e->timer == 300) e->timer = 0;
        if (ring_time(e->timer++)) ring_new(e->x >> 16, e->y >> 16, e->z >> 16, 1, 0x8000, e->yaw);
    }
    if (rings_step() && !e->state) { e->state = 1; puff(e->x >> 16, e->y >> 16, e->z >> 16); leaves_star(&sRows[e->row]); }
}

/* ---------- the eel, unagi.inc.c. size: 0 its head looks out of the ship, 1 in the wall with the star at its tail, 2 it is out. state: 0 waits in the ship, 1 swims, 3 in its hole
   (walk: how far out, speed: how fast, h: how fast it wants to be), 4 swims out of it, once round. falls: which of its seven animations, timer: since when */
static void eel_does(struct Enemy *e, u8 what) { if (e->falls != what) { e->falls = what; e->timer = 0; } }
static NOINLINE void eel_swims(struct Enemy *e, const struct Placed *p) {
    if (e->falls == 3) { if (e->timer == 30) e->speed = 640; }
    else if (e->timer >= (e->falls == 1 ? 33 : 53)) { e->timer = 0; e->falls = e->state == 4 && e->wall >= 7 ? 3 : 2; }
    if (e->timer == 6) sound_at(SND_MOVING_WATER, (e->x >> 16) - mx, (e->z >> 16) - mz);
    if (along(e, line_of(p->a))) {
        e->wall = 0;
        if (e->state == 4) { e->state = 3; e->walk = -800; e->speed = e->h = 0; e->yaw = p->yaw; e->jump = 0; e->y = (s32) p->y << 16; return; }
    }
    pitch_turn(e, e->r2, 50); foe_turn(e, e->target, 120);
    slow_to(&e->speed, 160, 3);
    swim(e);
}
static NOINLINE void eel_hides(struct Enemy *e, const struct Placed *p, u8 near) {
    if (e->walk < 0) { eel_does(e, 6); e->walk += 10; if (e->walk >= 0) { e->walk = 0; e->timer = 61; } }
    else {
        if (e->walk == 0) {
            eel_does(e, 6); e->h = 0;
            if (e->timer > 60 && near) { sound_at(SND_EEL, p->x - mx, p->z - mz); e->speed = e->h = 30; }
        } else if (e->h > 0) { eel_does(e, 5); if (e->timer >= 23) e->h = 0; }
        else if (e->h == 0) {
            eel_does(e, 0);
            if (e->timer >= 139) {
                if (near) { e->state = 4; e->wall = 0; e->speed = e->speed << 4; eel_does(e, 1); return; }
                e->h = -50; eel_does(e, 4);
            }
        }
        slow_to(&e->speed, e->h, 4);
        e->walk += e->speed;
        if (e->walk < 0) { e->walk = e->speed = 0; e->timer = 0; e->falls = 6; }
    }
    e->x = (s32) (p->x + q15(e->walk, sine(e->yaw))) << 16; e->z = (s32) (p->z + q15(e->walk, cosine(e->yaw))) << 16;
}
static NOINLINE void unagi(struct Enemy *e, s16 far) {
    const struct Placed *p = &sRows[e->row];
    s16 i, x, y, z, c = q15(300, cosine((s16) e->jump >> 1)), s = q15(339, sine(e->jump)), cx = q15(c, sine(e->yaw)), cz = q15(c, cosine(e->yaw));
    u16 head;
    if (!e->run) { e->run = 1; e->falls = 2; e->timer = 0; e->speed = 0; e->h = 0; if (e->size == 0) e->jump = -7600; else if (e->size == 1) { e->state = 3; e->h2 = 1; e->walk = 0; } else e->state = 1; }
    else e->timer++;
    x = (e->x >> 16) - mx; y = (e->y >> 16) - my; z = (e->z >> 16) - mz;
    head = dist3(x + 3 * cx, y - 3 * s, z + 3 * cz);
    if (e->state == 0) {
        if (e->timer >= 54) e->timer = 0;
        if (e->h && dist3(x >> 1, y >> 1, z >> 1) > 2250) { /* dist3 ends at 4000 */ const s16 *q = line_of(p->a); e->state = 1; e->wall = 0; e->x = (s32) q[0] << 16; e->y = (s32) q[1] << 16; e->z = (s32) q[2] << 16; }
        else if (head < 700) e->h = 1;
    } else if (e->state == 3) eel_hides(e, p, head < 1000);
    else eel_swims(e, p);
    for (i = -4; i < 4; i++) { /* its body */
        s16 ax = x + i * cx, ay = y - i * s, az = z + i * cz;
        if (i == -4) { if (e->h2 && dist3(ax, ay, az) < 150) { e->h2 = 0; leaves_star(p); } }
        else if (touches(ax, ay, az, 187, 150)) { hurt(ax + mx, ay + my, az + mz, 3); return; }
    }
}

static NOINLINE void sushi(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    const struct Placed *p = &sRows[e->row];
    e->target += 0x80;
    e->x = (s32) (p->x + q15(1700, sine(e->target))) << 16; e->z = (s32) (p->z + q15(1700, cosine(e->target))) << 16; e->y = (s32) (p->y + 110 + q15(200, sine(e->target))) << 16;
    e->yaw = e->target + 0x4000;
    if (my - gMarioState->waterLevel > -500 && (s16) (e->y >> 16) - gMarioState->waterLevel > -200) wake(e->x >> 16, e->z >> 16, 1024);
    if (!(sTime & 15)) sound_at(SND_SUSHI, dx, dz);
    if (touches(dx, dy, dz, 137, 100)) hurt(e->x >> 16, e->y >> 16, e->z >> 16, 3);
}
static NOINLINE void bub(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) { /* 1 comes, 2 goes */
    const struct Placed *p = &sRows[e->row];
    s16 goal = my + e->row % 100, y = e->y >> 16, by = mag(dy) < 500 ? e->state == 2 ? 2 : 1 : 4;
    e->timer++;
    if (!e->state) foe_to(e, 1);
    if (off_home(p) > 800) to = turn_to(p->z - (s16) (e->z >> 16), p->x - (s16) (e->x >> 16)) + (e->state == 2 ? 0x8000 : 0);
    if (y > p->y - 800 && y < p->y + 1000) slow_to(&y, goal, by);
    e->y = (s32) y << 16;
    e->speed = e->state == 2 ? 96 : 48;
    foe_turn(e, e->state == 2 ? to + 0x8000 : to, e->state == 2 ? 0x400 : 0x100);
    if (e->state == 1 && far < 200 && (e->row & 1)) { foe_to(e, 2); sound_at(SND_MOVING_WATER, dx, dz); }
    if (e->state == 2 && e->timer > 200 && far > 600) foe_to(e, 1);
    e->x += (s32) q15(e->speed, sine(e->yaw)) << 12; e->z += (s32) q15(e->speed, cosine(e->yaw)) << 12;
    if (touches(dx, dy, dz, 57, 40)) { hurt(e->x >> 16, y, e->z >> 16, 1); foe_to(e, 2); }
}

/* ---------- fish, birds, butterflies: one place for all of a school; size: bit 0 few, 2 cyan, 4 behind glass */
/* A flock: each goes its own way, fish.inc.c, blue_fish.inc.c, bird.inc.c. Only the nearest one is there. yaw: 256 is all round; v: 8 is 1;
   a: a fish: how far above him it wants to be; a bird: how it is pitched; b: how near he may come, + 256 when it flees; a fish of the tank: steps until it turns */
struct Flier { s16 x, y, z; u8 yaw, v; s16 a, b; };
/* Where they are: ten behind sBit (bits.inc); in areas with schools, a jet of water or tanks more, at the end of bank 41 (tools/squeeze.c: crowd) */
#ifdef ON_PC
static struct Flier sFliers[95];
#endif
static struct Flier *pool(u8 *most) {
    u32 at = 0x417F80;
    u8 n = 10;
    if (gLevel == 12) { at = SPECKS_THERE - 95 * sizeof(struct Flier); n = 95; }
    else if (CROWDED(gLevel)) { at = SPECKS_THERE - 60 * sizeof(struct Flier); n = 60; }
    else if (gLevel == 6) { at = 0x420000 - 60 * sizeof(struct Flier); n = 60; }
    else if (gLevel == 24) { at = 0x420000 - 36 * sizeof(struct Flier); n = 36; }
    if (most) *most = n;
#ifdef ON_PC
    return sFliers;
#else
    return (struct Flier *) at;
#endif
}
#define FLOCKS 5
static struct Flock { u8 row, n, from; u16 at; } sFlocks[FLOCKS], *sFlock;    /* 1 + whose it is; how many; the first; sTime when they last moved. sFlock, sFly: the one that was asked for last */
static struct Flier *sFly;
static void flocks_none(void) { u8 i; for (i = 0; i < FLOCKS; i++) sFlocks[i].row = 0; for (i = 0; i < 4; i++) sWho[i].kind = 255; }
static s16 upto(s16 n) { return (u16) (wild() & 255) * (u16) n >> 8; }
static NOINLINE u8 flock(u8 row) {
    u8 i;
    for (i = 0; i < FLOCKS; i++) if (sFlocks[i].row == row + 1) { sFlock = &sFlocks[i]; sFly = pool(0) + sFlock->from; return 1; }
    return 0;
}
static u8 flock_moves(u8 row) { return flock(row) && (u16) (sTime - sFlock->at) < 8; }
static NOINLINE u8 flock_of(struct Enemy *e, s16 x, s16 y, s16 z, s16 r, u8 n) { /* 1: they are there; 2: they are new; 0: there is no room */
    u8 i, from = 0, most, again;
    struct Flier *f;
    if (flock_moves(e->row)) { sFlock->at = sTime; return 1; }
    sFlock = 0;
    for (i = 0; i < FLOCKS; i++) { struct Flock *k = &sFlocks[i]; if (k->row && (u16) (sTime - k->at) >= 8) k->row = 0; if (!k->row) sFlock = k; }
    if (!sFlock) return 0;
    do {
        again = 0;
        for (i = 0; i < FLOCKS; i++) { const struct Flock *k = &sFlocks[i]; if (k->row && from < k->from + k->n && from + n > k->from) { from = k->from + k->n; again = 1; } }
    } while (again);
    f = pool(&most);
    if (from + n > most) return 0;
    sFlock->row = e->row + 1; sFlock->n = n; sFlock->from = from; sFlock->at = sTime;
    f += from; sFly = f;
    for (i = 0; i < n; i++, f++) { f->x = x + upto(r) - (r >> 1); f->y = y + upto(r) - (r >> 1); f->z = z + upto(r) - (r >> 1); f->yaw = wild(); f->v = 24 + upto(16); f->a = f->b = 0; }
    return 2;
}
static u8 round_to(u8 yaw, u16 to, u8 by) { s8 d = (s8) ((u8) (to >> 8) - yaw); return yaw + (d > (s8) by ? by : d < -(s8) by ? -by : d); }
static s16 bit_of(s16 v) { return (v + (s16) (wild() & 7)) >> 3; }      /* v / 8; what is left of 1 comes out right in the end */
static void swims(struct Flier *f) { s16 r = sTime + f->a; f->x += (mul_hi(f->v, sine(f->yaw << 8)) + (r & 3)) >> 2; f->z += (mul_hi(f->v, cosine(f->yaw << 8)) + (r + 2 & 3)) >> 2; }     /* what is left of 1 comes out right in four steps */
/* a step of a whole school: those that flee get faster; to their height; ahead. sa1/lists.S */
#ifdef ON_PC
static struct Fish { s16 my, top, lo; u16 range; s16 far; u16 left, phase; struct Flier *at; } sFish;
#define FISH (&sFish)
static void fish_go(void) {
    struct Flier *f = FISH->at;
    u16 i;
    for (i = 0; i < FISH->left; i++, f++) {
        s16 y = f->y, dy = y - FISH->my;
        u16 r = FISH->phase + i;
        if (f->b & 1024 && f->v < 104 + (i << 2 & 31)) f->v += 4;
        if (y - FISH->top < 0) {
            if ((u16) (y - FISH->lo) < FISH->range) {
                s16 d = dy - f->a, by = mag(d) > FISH->far ? 10 : mag(dy) < 500 ? 2 : 4;
                f->y = d > by ? y - by : d < -by ? y + by : y - d;
            }
        } else f->y = FISH->top - (dy > 300);
        f->x += (mul_hi(f->v, sine(f->yaw << 8)) + (r & 3)) >> 2; f->z += (mul_hi(f->v, cosine(f->yaw << 8)) + (r + 2 & 3)) >> 2;
    }
}
#else
struct Fish { s16 my, top, lo; u16 range; s16 far; u16 left, phase; struct Flier *at; };
#define FISH ((volatile struct Fish *) 0x0000A0)
extern void fish_go(void);
#endif
/* blue_fish.inc.c: fifteen in each of the castle's tanks. Ahead for 60 to 88 steps, sinking or rising a little, half round in 16, and back the same way.
   a: how fast it pitches << 8 | 128 to the other side | how long; b: how long since it was at home */
static NOINLINE void tank(struct Enemy *e, s16 far) {
    const struct Placed *p = &sRows[e->row];
    s16 s = sine(p->yaw), c = cosine(p->yaw);
    struct Flier *f;
    u8 i, made;
    if (far > 2500) return;
    if (!(made = flock_of(e, p->x + q15(300, c) - q15(200, s), p->y, p->z - q15(300, s) - q15(200, c), 200, fewer(15)))) return;
    for (i = 0, f = sFly; i < sFlock->n; i++, f++) {
        s16 t = f->b, n = f->a & 127, pitch;
        if (made == 2) { f->yaw = p->yaw >> 8; t = n = 0; }
        else t++;
        if (made == 2 || t >= n + n + 34) { /* home again */
            t = 0; n = 60 + (upto(30) & 0xFE);
            f->a = (wild() % 5 < 2 ? (s16) (upto(128) - 64) * 256 : 0) | (wild() & 128) | n;
            f->v = 24 + upto(16);
        }
        f->b = t;
        pitch = 0;
        if (t > n + 16) { pitch = -(f->a >> 8); t -= n + 17; } else if (t <= n) pitch = f->a >> 8;
        if (t > n) f->yaw += f->a & 128 ? -8 : 8;
        else if (pitch) f->y -= bit_of(q15(f->v, sine(pitch * (t < n >> 1 ? t : n - t))));
        swims(f);
    }
}
/* fish.inc.c. size: 0, 1 blue, 2, 3 cyan, the odd ones few; 4: a tank. They come after Mario, and flee when he is near. a: how far above him it wants to be; b: how near he may come, or
   + 1024, when it flees, how far it flees. What takes long, each does each fourth step (whither) or fifth (walls and water) */
static NOINLINE void whither(struct Flier *f, u8 i, u8 sa) {
    s16 dx = f->x - mx, dy = f->y - my, dz = f->z - mz;
    if (f->b & 1024) {
        f->yaw = round_to(f->yaw, turn_to(-dz, -dx) + 0x8000, 16 + (i & 12));
        if (!within(dx, dy, dz, 501 + (f->b & 1023))) { f->b = 200 + upto(500); f->v = 24 + upto(16); f->a = upto(sa ? 700 : 100); }
    } else {
        f->yaw = round_to(f->yaw, turn_to(-dz, -dx), 16);
        if (within(dx, dy, dz, f->b + 150)) { f->b = 1024 + upto(300); sound_at(SND_MOVING_WATER, dx, dz); }
    }
}
static NOINLINE void school(struct Enemy *e, s16 far) {
    const struct Placed *p = &sRows[e->row];
    u8 i, made, sa = gLevel == 34;
    struct Flier *f;
    if (e->size == 4) { tank(e, far); return; }
    if (!sa && (my - p->y > 2000 || (!flock_moves(e->row) && !within(p->x - mx, p->y - my, p->z - mz, 1500)))) return;
    if (!(made = flock_of(e, p->x, p->y, p->z, 700, fewer(e->size & 1 ? 5 : 20)))) return;
    if (made == 2) {
        e->floor = sa ? 0 : p->y + 1000;
        for (i = 0, f = sFly; i < sFlock->n; i++, f++) { f->yaw = p->yaw >> 8; f->a = upto(sa ? 700 : 100); f->b = 200 + upto(500); }
    }
    for (i = (u8) sTime & 3; i < sFlock->n; i += 4) whither(sFly + i, i, sa);
    FISH->my = my; FISH->top = e->floor - 50; FISH->lo = sa ? -32768 : p->y - 249; FISH->range = sa ? 65535 : 1399; FISH->far = sa ? 500 : 32767;
    FISH->left = sFlock->n; FISH->phase = sTime; FISH->at = sFly;
    fish_go();
    for (i = (u16) sTime % 5; i < sFlock->n; i += 5) {
        f32 fx, fy, fz;
        f = sFly + i;
        RAW(fx) = (s32) f->x << 16; RAW(fy) = (s32) f->y << 16; RAW(fz) = (s32) f->z << 16;
        if (f32_find_wall_collision(&fx, &fy, &fz, 0.0f, 50.0f)) { f->x = WHOLE(fx); f->z = WHOLE(fz); }
        if (!sa) {
            s16 w = WHOLE(*(f32 []) { find_water_level(f->x, f->z) });
            if (w > -10000) e->floor = w;
            else if (sFlock->n > 1) *f = sFly[--sFlock->n];     /* it is out of the water */
        }
    }
    e->x = (s32) sFly->x << 16; e->y = (s32) sFly->y << 16; e->z = (s32) sFly->z << 16;        /* where he may be far from their place */
}
/* Bubbles, which are fliers too: envfx_bubbles.c's of the whirlpool, size 0, and of the jet, size 1; water_objs.inc.c's in a tank of the castle, size 2.
   a: the angle, b: how far from the middle; or b: how old */
static NOINLINE void bubbles(struct Enemy *e) {
    const struct Placed *p = &sRows[e->row];
    u8 i, n = fewer(e->size == 2 ? 35 : 30), made = flock_of(e, p->x, p->y, p->z, 100, n);
    struct Flier *f;
    if (!made) return;
    n = sFlock->n;          /* DETAIL may have been changed since */
    for (i = 0, f = sFly; i < n; i++, f++) {
        if (e->size == 2) {
            if (made == 2) { f->b = i * (70 / n); f->y += f->b * 5; }
            else if (++f->b >= 70) { f->b = 0; f->x = p->x + about(100); f->y = p->y + about(100); f->z = p->z + about(100); }
            f->x += about(5); f->y += 5; f->z += about(5);
            continue;
        }
        if (e->size) {
            if (made == 2 || f->b >= 1000 || f->y > p->y + 1500) { f->b = upto(300); f->a = wild(); f->y = p->y - 200 + upto(400); }
            else { f->b += 10; f->y += 50 - (s16) ((u16) f->b * 17 >> 9); }
        } else if (made == 2 || f->b < 10 || f->y < p->y - 100) { f->b = 10 + upto(250) * 4; f->a = wild(); f->y = p->y + 750 + upto(100); }
        else { f->b -= 40; f->a += 4024 - f->b * 2; f->y -= 40 - (f->b * 5 >> 9); }
        f->x = p->x + q15(f->b, sine(f->a)); f->z = p->z + q15(f->b, cosine(f->a));
    }
}
/* one that sits until he comes, size 0, or three, 1: one has a mushroom, the others are bombs, 5: they are not */
static s16 floor_below(s16 x, s16 y, s16 z) { struct Surface *s; f32 h = find_floor(x, y + 80, z, &s); return s ? WHOLE(h) : -11000; }
static s16 ball_size(s16 t) { /* of a butterfly that became a bomb t steps ago: 4096 is 1 */
    s16 s = 2048; u16 a = 0;
    for (t -= 120; t > 0; t--) { s16 by = q15(164, cosine(a)); if (by > 0) { by = by * 9 >> 1; a += 10000; } else a += 4000; s += by; }
    return s;
}
static NOINLINE void three_butterflies(struct Enemy *e, s16 far) { /* a Flier's a: its pitch, b: 0 it flutters, 1 to 20 it stops, to 50 it becomes what it is, then a bomb */
    const struct Placed *p = &sRows[e->row];
    s16 t = e->timer++;
    u8 i, left = 0;
    if (e->state == 0) {
        if (far >= 200 || !flock_of(e, p->x, p->y, p->z, 0, 3)) return;
        foe_to(e, 1); e->run = chance() % 3;            /* run: which one has it */
        for (i = 0; i < 3; i++) { sFly[i].yaw = i * 85 + upto(85); sFly[i].v = 120 + upto(120); }
        return;
    }
    if (!flock_of(e, p->x, p->y, p->z, 0, 3)) { foe_to(e, 0); return; }
    if (e->floor < p->y - 100) e->floor = p->y;
    for (i = 0; i < 3; i++) {
        struct Flier *f = sFly + i;
        s16 dx = f->x - mx, dz = f->z - mz, h;
        if (f->b < 0) continue;
        h = dist(dx, dz);
        if (f->b == 0) {
            if (h > 1500) { f->b = -1; continue; }
            if (f->v > 64) { f->v -= f->v > 68 ? 4 : f->v - 64; }
            f->yaw = round_to(f->yaw, t < 60 ? turn_to(p->z - f->z, p->x - f->x) : i * 0x5555, 2 + (wild() & 3));
            slow_to(&f->a, f->y < p->y + 50 + upto(50) ? -0x2000 : 0x2000, 400);
            if (t > 110 && h < 200 && mag(f->y - my) < 200 && (i == e->run || !(e->size & 4))) { f->b = 1; f->v = 0; }
        } else if (f->b < 51) {
            if (f->b++ == 21) smoke(f->x, f->y - 40, f->z, 384);
            if (f->b == 51 && i == e->run) { mushroom(2, f->x, f->y, f->z, 0, 0, 0); f->b = -1; continue; }
            if (f->b == 51) f->y -= 125;        /* its middle is so far above it */
        } else {
            s16 y = f->y, was = f->x, wz = f->z;
            if (f->v < 160) f->v += 8;
            f->yaw = round_to(f->yaw, turn_to(-dz, -dx), 3);
            slow_to(&f->a, turn_to(h, y + 100 - my), 800);
            if (f->b++ >= 209 || touches(dx, y - 50 - my, dz, 100, 50)) { sound_at(SND_EXPLOSION, dx, dz); blast(f->x, y, f->z); if (touches(dx, y - 25 - my, dz, 187, 300)) hurt(f->x, y, f->z, 2); f->b = -1; continue; }
            h = floor_below(was, y, wz);
            if (y < h) f->y = h;
        }
        left = 1;
        if (f->v) {
            s16 flat = q15(f->v, cosine(f->a));
            f->x += bit_of(q15(flat, sine(f->yaw << 8))); f->z += bit_of(q15(flat, cosine(f->yaw << 8))); f->y -= bit_of(q15(f->v, sine(f->a)));
        }
    }
    if (!left) { e->on = 0; sFlock->row = 0; sGone[e->row >> 3] |= 1 << (e->row & 7); }
}
static NOINLINE void butterfly(struct Enemy *e, s16 dy, s16 far) { /* target: its pitch; jump: where it is in its wave, of 100 */
    const struct Placed *p = &sRows[e->row];
    s16 ax, ay, az, h, flat, up;
    if (e->size) { three_butterflies(e, far); return; }
    ax = p->x - (s16) (e->x >> 16); ay = p->y - (s16) (e->y >> 16); az = p->z - (s16) (e->z >> 16);
    if (e->state == 0) {
        if (far < 1000 && mag(dy) < 1000) { foe_to(e, 1); e->yaw = gMarioState->faceAngle[1]; e->target = 0; e->jump = chance() % 100; }
        return;
    }
    if (e->state == 1) {
        s16 w = e->jump * 5 >> 2, hx = mx + w - (s16) (e->x >> 16), hz = mz + w - (s16) (e->z >> 16);
        foe_turn(e, turn_to(hz, hx), 0x300);
        slow_to((s16 *) &e->target, turn_to(dist(hx, hz), dy - 64 - w), 0x500);
        if (dist(mx - p->x, mz - p->z) > 1200 || mag(my - p->y) > 1200) foe_to(e, 2);
    } else {
        h = dist(ax, az);
        foe_turn(e, turn_to(az, ax), 0x800);
        slow_to((s16 *) &e->target, turn_to(h, -ay), 0x50);
        if (h < 12 && mag(ay) < 12) { foe_to(e, 0); e->x = (s32) p->x << 16; e->y = (s32) p->y << 16; e->z = (s32) p->z << 16; return; }
    }
    /* cur_obj_move: its way along the ground is not made shorter by the pitch */
    flat = 7 * 256; up = q15(flat, sine(e->target));
    if (e->state == 1) up += q15(5 * 256, cosine((u16) e->jump * 655));
    e->x += (s32) q15(flat, sine(e->yaw)) << 8; e->z += (s32) q15(flat, cosine(e->yaw)) << 8; e->y -= (s32) up << 8;
    h = floor_below(e->x >> 16, e->y >> 16, e->z >> 16) + 2;
    if ((s16) (e->y >> 16) < h) e->y = (s32) h << 16;
    if (++e->jump > 100) e->jump = 0;
}
static NOINLINE void birds(struct Enemy *e, s16 dx, s16 dz, s16 far) { /* seven that fly off when he comes: the first to a place, the others after it */
    const struct Placed *p = &sRows[e->row];
    u8 i;
    if (!e->state) {
        if (far >= 2000) return;
        if (!flock_of(e, p->x, p->y, p->z, 0, 7)) return;
        for (i = 0; i < 7; i++) sFly[i].a = 5000 - upto(4000);
        foe_to(e, 1); sound_at(SND_BIRDS_FLY_AWAY, dx, dz);
        return;
    }
    if (!flock_of(e, p->x, p->y, p->z, 0, 7)) return;
    for (i = 0; i < 7; i++) {
        struct Flier *f = sFly + i;
        s16 ax = (i ? sFly[0].x : -20) - f->x, az = (i ? sFly[0].z : -3990) - f->z, ay = f->y - (i ? sFly[0].y : 10000), d = dist(ax, az), v = 40;
        if (i) { v = mag(ay); if (d > v) v = d; v = v / 25 + 20; }
        slow_to(&f->a, turn_to(d, ay), 140); f->yaw = round_to(f->yaw, turn_to(az, ax), 3);
        d = q15(v, cosine(f->a));
        f->x += q15(d, sine(f->yaw << 8)); f->z += q15(d, cosine(f->yaw << 8)); f->y -= q15(v, sine(f->a));
    }
    e->x = (s32) sFly[0].x << 16; e->y = (s32) sFly[0].y << 16; e->z = (s32) sFly[0].z << 16;
    if (sFly[0].y > 8000) { e->on = 0; sFlock->row = 0; sGone[e->row >> 3] |= 1 << (e->row & 7); }
}

/* ---------- the whirlwind. size: how far it follows, / 100. 0 is not there, 1 grows, 2 comes, 3 goes away */
static NOINLINE void tweester(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) {
    const struct Placed *p = &sRows[e->row];
    struct MarioState *m = gMarioState;
    s16 t = e->timer++, ax = p->x - (s16) (e->x >> 16), az = p->z - (s16) (e->z >> 16);
    if (e->state == 0) { e->scale = 0; e->x = (s32) p->x << 16; e->z = (s32) p->z << 16; e->run = 0; if (far < 1500 && t > 30) foe_to(e, 1); return; }
    if (e->state == 1) { e->scale = t * 4; if (t >= 60) { e->scale = 256; foe_to(e, 2); } }
    else if (e->state == 3) { e->scale = t < 60 ? 256 - t * 4 : 0; if (t > 360 || off_home(p) > 2500) foe_to(e, 0); if (t > 60) return; }
    else {
        e->speed = 320;
        if (off_home(p) < e->size * 100 && !e->run) { foe_turn(e, to, 0x200); if (m->action == ACT_TWIRLING) e->run = 1; }
        else { foe_turn(e, turn_to(az, ax), 0x200); if (mag(ax) < 200 && mag(az) < 200) foe_to(e, 3); }
        if (heavy(e, e->yaw, 60, 0) & G_WALL) e->yaw += 0x8000;
        bit(0, B_SAND, (e->x >> 16) + about(100), e->y >> 16, (e->z >> 16) + about(100), 0, 22, 0, wild());
    }
    sound_at(SND_WIND1, dx, dz);
    if (m->action == ACT_TORNADO_TWIRLING && sUsedRow == e->row) { sUsed.oPosX = e->x >> 16; sUsed.oPosY = e->y >> 16; sUsed.oPosZ = e->z >> 16; return; }
    if (e->state == 3 || m->action == ACT_TWIRLING || m->action == ACT_SQUISHED || !touches(dx, dy, dz, 300, 1000)) return;
    mario_stop_riding_and_holding(m); mario_set_forward_vel(m, 0.0f);       /* interact_tornado */
    use(e->row, e->x >> 16, e->y >> 16, e->z >> 16, e->yaw); sUsed.hitboxHeight = 4000.0f; m->interactObj = m->usedObj = &sUsed;
    m->marioObj->oMarioTornadoYawVel = 0x400; m->marioObj->oMarioTornadoPosY = m->pos[1] - sUsed.oPosY;
    sound_on(SND_WAAAOOOW, 230);
    set_mario_action(m, ACT_TORNADO_TWIRLING, 0);
}
static NOINLINE void whirl(struct Enemy *e, s16 dx, s16 dy, s16 dz) { /* in the water. size 1: only a stream of bubbles */
    struct MarioState *m = gMarioState;
    bubbles(e);
    if (e->size == 2) return;
    sound_at(SND_WATER, dx, dz);
    if (e->size || m->action == ACT_CAUGHT_IN_WHIRLPOOL || !touches(dx, dy, dz, 237, 500)) return;
    mario_stop_riding_and_holding(m); m->forwardVel = 0.0f;
    use(e->row, e->x >> 16, e->y >> 16, e->z >> 16, 0); m->interactObj = m->usedObj = &sUsed;
    m->marioObj->oMarioWhirlpoolPosY = m->pos[1] - sUsed.oPosY;
    sound_on(SND_WAAAOOOW, 230);
    set_mario_action(m, ACT_CAUGHT_IN_WHIRLPOOL, 0);
}

/* ---------- wind. size 0: the cloud that blows, 1: the snowman's mouth */
static NOINLINE void windy(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) {
    struct MarioState *m = gMarioState;
    const struct Placed *p = &sRows[e->row];
    s16 t = e->timer++, d = to - p->yaw;
    if (e->size) {
        if (e->state == 0) { if (mag(mx - 1100) < 1000 && mag(mz - 1164) < 1000 && mag(my - 3328) < 100 && say(153)) e->state = 1; return; }
        if (far > 1500 || mag(my - p->y) > 500) return;
        e->yaw = d > 0x1500 ? p->yaw + 0x1500 : d < -0x1500 ? p->yaw - 0x1500 : to;
        if (sGuard[1] && mag(sGuard[1] - my) < 800) { /* he is behind the penguin: is that on the way? */
            s16 ax = sGuard[0] - (s16) (e->x >> 16), az = sGuard[2] - (s16) (e->z >> 16);
            if (dist(ax, az) < dist(dx, dz) && mag(q15(ax, cosine(to)) - q15(az, sine(to))) < 250) return;
        }
    } else {
        if (far > 2000) { e->scale = 0; foe_to(e, 0); return; }
        if (e->state == 0) { e->scale = 768; if (far > 1000) { e->timer = 0; return; } if (t > 100) foe_to(e, 1); return; }
        e->scale = t < 28 ? 768 + t * 18 : t < 60 ? 1272 - (t - 28) * 18 : 696;
        if (t > 60) { foe_to(e, 0); return; }
        if (t < 28) return;
        e->yaw = p->yaw;
        if (mag(d) > 0x1800) return;
    }
    { /* strong_wind_particle.inc.c */
        u16 a = e->yaw + about(200) * 16, down = e->size ? 0 : 0x600;
        bit(0, sTime & 1 ? B_WIND : B_GUST, (e->x >> 16) + about(100), (e->y >> 16) + about(100) + (e->size ? 0 : 60), (e->z >> 16) + about(100), q15(100, sine(a)), -q15(100, sine(down)), q15(100, cosine(a)), sTime & 1 ? 128 : 768);
    }
    sound_at(SND_WIND, dx, dz);
    if (m->action == ACT_GETTING_BLOWN || (m->flags & MARIO_METAL_CAP) || (m->action & (ACT_FLAG_INTANGIBLE | ACT_FLAG_INVULNERABLE)) || mag(dy) > 500 || t % 16) return;
    mario_stop_riding_and_holding(m);
    use(e->row, e->x >> 16, e->y >> 16, e->z >> 16, e->yaw); m->interactObj = m->usedObj = &sUsed;
    m->faceAngle[1] = e->yaw + 0x8000; m->gettingBlownGravity = 0.4f; m->forwardVel = -24.0f; m->vel[1] = 12.0f;
    sound_on(SND_WAAAOOOW, 230);
    set_mario_action(m, ACT_GETTING_BLOWN, 0);
}

/* ---------- the haunted house. A book: 0 lies there, 1 opens, 2 looks at him, 3 flies; size 1: the place they come from */
static NOINLINE void book(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) {
    s16 t = e->timer++, d = to - e->yaw;
    f32 fx, fy, fz;
    if (e->size == 1) {
        if (t > 40 && far < 600 && mag(d) < 0x2000) { struct Enemy *n = foe_new(BOOKEND, e->x >> 16, e->y >> 16, e->z >> 16, e->yaw); if (n) { foe_to(n, 3); n->size = 2; n->yaw = to; n->jump = pitch_to(-dx, -dy - 60, -dz); n->scale = 179; } sound_at(SND_DEFAULT_DEATH, dx, dz); e->timer = 0; }
        return;
    }
    if (e->state == 0) { if (far < 400 && mag(d) < 0x3000) { foe_to(e, 1); sound_at(SND_DEFAULT_DEATH, dx, dz); } return; }
    if (e->state == 1) { e->speed = 48; e->x += (s32) q15(48, sine(e->yaw)) << 12; e->z += (s32) q15(48, cosine(e->yaw)) << 12; if (t > 30) foe_to(e, 2); return; }
    if (e->state == 2) { foe_turn(e, to, 1000); pitch_turn(e, pitch_to(-dx, -dy - 60, -dz), 1000); if (t > 30) foe_to(e, 3); }
    else { e->speed = 800; swim(e); }
    if (touches(dx, dy, dz, 97, 60)) {
        if (attack(dx, e->y >> 16, dz)) { if (e->size != 2) coins_fly(1, e->x >> 16, e->y >> 16, e->z >> 16); goto over; }
        if (touches(dx, dy, dz, 77, 60)) hurt(e->x >> 16, e->y >> 16, e->z >> 16, e->size == 2 ? 1 : 2);
    }
    if (e->state != 3) return;
    RAW(fx) = e->x; RAW(fy) = e->y; RAW(fz) = e->z;
    { struct Surface *s; f32 h = find_floor(fx, fy, fz, &s); if (t < 100 && s && (s16) (e->y >> 16) > WHOLE(h) && !(t > 3 && f32_find_wall_collision(&fx, &fy, &fz, 0.0f, 40.0f))) return; }
over:
    sound_at(SND_KING_STEP, dx, dz); puffs(e->x >> 16, e->y >> 16, e->z >> 16, 92);
    if (e->row != 255) sGone[e->row >> 3] |= 1 << (e->row & 7);
    e->on = 0;
}
static NOINLINE void chair(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) { /* 0 stands, 1 shakes, 2 rises and turns, 3 flies at him */
    s16 t = e->timer++;
    if (e->state == 0) { if (dy < 120 && dy > -120) keep_off(e, 80); if (far < 500) { if (t > 30 && e->size == 0) foe_to(e, 1); } else e->timer = 0; return; }
    if (e->state == 1) { if ((t & 15) == 8) sound_at(SND_CHAIR_MOVE, dx, dz); e->x += t & 4 ? 0x40000 : -0x40000; if (t > 30) foe_to(e, 2); return; }
    if (e->state == 2) {
        if (t < 50) e->y += 6L << 16;
        if (t > 70) { e->yaw += 10000; if (!(t & 3) && t < 90) sound_at(SND_SWISH_AIR_2, dx, dz); }
        if (t > 110) { foe_to(e, 3); e->yaw = to; e->jump = pitch_to(-dx, -dy - 60, -dz); e->speed = 800; sound_at(SND_CHAIR, dx, dz); }
    } else {
        struct Surface *s;
        f32 fx, fy, fz, h;
        swim(e);
        RAW(fx) = e->x; RAW(fy) = e->y; RAW(fz) = e->z;
        h = find_floor(fx, fy, fz, &s);
        if (t > 90 || !s || (s16) (e->y >> 16) <= WHOLE(h) || f32_find_wall_collision(&fx, &fy, &fz, 0.0f, 40.0f)) { sound_at(SND_KING_STEP, dx, dz); puff(e->x >> 16, e->y >> 16, e->z >> 16); e->on = 0; sGone[e->row >> 3] |= 1 << (e->row & 7); return; }
    }
    if (touches(dx, dy, dz, 87, 50)) hurt(e->x >> 16, e->y >> 16, e->z >> 16, 2);
}
static NOINLINE void piano(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) { /* 0 stands, 1 bites */
    const struct Placed *p = &sRows[e->row];
    s16 t = e->timer++;
    if (e->state == 0) {
        if (far >= 500) e->timer = 0; else if (t > 20 && gMarioState->forwardVel > 10.0f) foe_to(e, 1);
        if (dy < 150 && dy > -160) keep_off(e, 280);
        return;
    }
    if (far < 500) e->timer = 0;
    if (t > 80) { foe_to(e, 0); return; }
    if (!(sTime & 15)) sound_at(SND_PIANO, dx, dz);
    foe_turn(e, to, 400); e->speed = 80;
    e->x += (s32) q15(80, sine(e->yaw)) << 12; e->z += (s32) q15(80, cosine(e->yaw)) << 12;
    { s16 ax = (s16) (e->x >> 16) - p->x, az = (s16) (e->z >> 16) - p->z, d = dist(ax, az); if (d > 400) { u16 a = turn_to(az, ax); e->x = (s32) (p->x + q15(400, sine(a))) << 16; e->z = (s32) (p->z + q15(400, cosine(a))) << 16; } }
    if (touches(dx, dy, dz, 237, 150)) hurt(e->x >> 16, e->y >> 16, e->z >> 16, 3);
}
/* three books of a shelf: he pushes them in their order, and the shelf slides away. state: which are out, wall: which are pushed in again, bits; run: how many right */
static const s16 kBook[3][2] = { { 52, 150 }, { 135, 3 }, { -75, 78 } };
static NOINLINE void bookman(struct Enemy *e, s16 far) {
    const struct Placed *p = &sRows[e->row];
    s16 t = e->timer++;
    u8 i;
    if (e->run == 3) { if (t == 30) jingle(SND_JINGLE_PUZZLE); if (t < 100) return; for (i = 0; i < MOVING; i++) if (sMoving[i].on && sMoving[i].move == BOOKSHELF) { sMoving[i].state = 1; sMoving[i].timer = 0; sGone[e->row >> 3] |= 1 << (e->row & 7); e->on = 0; } return; }
    if (!e->state) { if (far < 500 && t > 30) { foe_to(e, 1); e->wall = 0; e->run = 0; sound_on(SND_DEFAULT_DEATH, 220); } return; }
    if (t < 60) return;
    for (i = 0; i < 3; i++) {
        s16 bx = p->x - kBook[i][0] - mx, by = p->y + kBook[i][1] - my, bz = p->z - 50 - mz;
        if ((e->wall >> i & 1) || !touches(bx, by, bz, 107, 30) || !attack(bx, p->y + kBook[i][1], bz)) continue;
        if (struck(bx, p->y + kBook[i][1], bz) == 2) continue;
        e->wall |= 1 << i;
        if (e->run == i) { sound_on(SND_RIGHT_ANSWER, 230); if (++e->run == 3) e->timer = 0; }
        else { /* not that one: they are out again, and a book comes for him */
            struct Enemy *n = foe_new(BOOKEND, chance() & 1 ? -1742 : -2250, 890, mz > 0 ? 0 : mz, 0x4000);
            sound_on(SND_CAMERA_BUZZ, 220);
            if (n) { n->size = 2; n->scale = 179; foe_to(n, 2); }
            e->run = 0; e->wall = 0; e->state = 0; e->timer = 0;
        }
        return;
    }
}

/* ---------- 0 waits for him, 1 moves up, 2 flies, 3 was hit */
static NOINLINE void bullet(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) {
    const struct Placed *p = &sRows[e->row];
    s16 t = e->timer++, d = to - e->yaw;
    f32 fx, fy, fz;
    if (e->state == 0) { e->x = (s32) p->x << 16; e->y = (s32) p->y << 16; e->z = (s32) p->z << 16; e->yaw = p->yaw; e->speed = 0; if (mag(d) < 0x2000 && far > 400 && far < 1500) foe_to(e, 1); return; }
    if (e->state == 3) { e->speed = -480; e->y += 20L << 16; if (t > 90) { foe_to(e, 0); return; } }
    else {
        e->speed = t < 40 ? 48 : t < 50 ? (t & 1 ? 48 : -48) : 480;
        if (t == 50) sound_at(SND_POUNDING_CANNON, dx, dz);
        if (t >= 50 && t & 1) bit(0, B_DEATH, e->x >> 16, e->y >> 16, e->z >> 16, 0, 0, 0, 512 + (wild() & 511));     /* bhvWhitePuffSmoke */
        if (t >= 50 && far > 300) foe_turn(e, to, 0x100);
        RAW(fx) = e->x; RAW(fy) = e->y; RAW(fz) = e->z;
        if (t > 150 || (t > 70 && (t & 1) && f32_find_wall_collision(&fx, &fy, &fz, 0.0f, 50.0f))) { puff(e->x >> 16, e->y >> 16, e->z >> 16); foe_to(e, 0); return; }
        if (touches(dx, dy + 50, dz, 87, 50)) { hurt(e->x >> 16, e->y >> 16, e->z >> 16, 3); foe_to(e, 3); }
    }
    e->x += (s32) q15(e->speed, sine(e->yaw)) << 12; e->z += (s32) q15(e->speed, cosine(e->yaw)) << 12;
}
/* what looks like a coin: 0 lies there, 1 comes up, 2 hops about, 3 goes home, 4 becomes the coin again */
static NOINLINE void moneybag(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    const struct Placed *p = &sRows[e->row];
    s16 t = e->timer++, x = e->x >> 16, y = e->y >> 16, z = e->z >> 16;
    u8 is, hit;
    if (e->state == 0) { if (far < 400) { foe_to(e, 1); sound_at(SND_VANISH_SFX, dx, dz); } return; }
    if (e->state == 1) { if (t > 21) foe_to(e, 2); return; }
    if (e->state == 4) { if (t > 40) foe_to(e, 0); return; }
    is = heavy(e, e->yaw, 40, 1);
    if (is & G_DOWN) {
        if (e->vy <= 0 && e->run++ > 15) { e->run = 0; e->vy = 40 * 256; e->speed = 320; sound_at(SND_BOING2, dx, dz); e->yaw = e->state == 3 || mag(x - p->x) > 200 || mag(z - p->z) > 200 ? turn_to(p->z - z, p->x - x) : chance(); } else e->speed = 0;
        if (off_home(p) > 800) { if (e->state == 2) foe_to(e, 3); else if (mag(x - p->x) < 100 && mag(z - p->z) < 100) { e->x = (s32) p->x << 16; e->z = (s32) p->z << 16; foe_to(e, 4); sound_at(SND_VANISH_SFX, dx, dz); } } else e->state = 2;
    }
    if (!touches(dx, dy, dz, 157, 60)) return;
    hit = attack(dx, y, dz);
    if (hit) { if (hit == 2) bounce_off(y + 60); sound_on(SND_STOMPED, 230); sound_at(SND_SPLATTERING, dx, dz); coins_fly(5, x, y, z); puff(x, y, z); sGone[e->row >> 3] |= 1 << (e->row & 7); e->on = 0; }
    else if (touches(dx, dy, dz, 137, 50)) hurt(x, y, z, 2);
}
/* size 0: the place large stones come from; 2: a stone */
static NOINLINE void boulder(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    struct Surface *s;
    s16 t = e->timer++, y = e->y >> 16, nx, nz, v;
    f32 fx, fy, fz, h;
    if (e->size == 0) {
        sRock = sRows[e->row].mesh;
        if (sRoom == 4 && far > 1500 && (t & 127) == 0) { struct Enemy *n = foe_new(BOULDER, e->x >> 16, y, e->z >> 16, chance() & 0xFFF); if (n) { n->size = 2; n->scale = 1536; n->jump = 0; n->run = q15(40 * 256, sine(n->yaw)); n->walk = q15(40 * 256, cosine(n->yaw)); } }
        return;
    }
    e->x += (s32) e->run * 256; e->z += (s32) e->walk * 256;
    RAW(fx) = e->x; RAW(fy) = e->y + (150L << 16); RAW(fz) = e->z;
    gLevelOnly = 1;
    h = find_floor(fx, fy, fz, &s);
    if ((t & 1) && f32_find_wall_collision(&fx, &fy, &fz, -90.0f, 150.0f)) { e->x = RAW(fx); e->z = RAW(fz); if (mag(e->run) > mag(e->walk)) e->run = -e->run / 2; else e->walk = -e->walk / 2; }
    gLevelOnly = 0;
    if (!s || y < -1000 || t > 700) { e->on = 0; return; }
    e->floor = WHOLE(h);
    /* object_step: it falls, bounces with half of it, and near the ground goes the way the ground leans */
    e->vy -= 8 * 256; if (e->vy < -75 * 256) e->vy = -75 * 256;
    e->y += (s32) e->vy << 8;
    if ((s16) (e->y >> 16) < e->floor) {
        e->y = (s32) e->floor << 16;
        if (e->vy < -4480) { e->vy = -e->vy / 2; if (e->vy > 10 * 256) { sound_at(SND_GRINDEL, dx, dz); puff(e->x >> 16, e->floor, e->z >> 16); } } else e->vy = 0;
    }
    if ((s16) (e->y >> 16) < e->floor + 37) {
        s16 lean;
        nx = s->normal.x * 1024.0f; nz = s->normal.z * 1024.0f;
        lean = (mul_32(nx, nx) + mul_32(nz, nz)) >> 10;
        e->run += (s16) (mul_32(nx, lean) >> 8); e->walk += (s16) (mul_32(nz, lean) >> 8);
        e->run -= e->run >> 10; e->walk -= e->walk >> 10;
    }
    v = dist3(e->run >> 4, 0, e->walk >> 4);            /* 16 is 1 */
    if (v > 70 * 16) { e->run = (s32) e->run * (70 * 16) / v; e->walk = (s32) e->walk * (70 * 16) / v; v = 70 * 16; }
    if (v) e->yaw = turn_to(e->walk, e->run);
    e->jump += v * 4 + (v >> 3) + (v >> 5) + (v >> 7);   /* adjust_rolling_face_pitch: 100 / 1.5 a unit */
    sound_at(SND_BALL_ROLLS, dx, dz);
    if (touches(dx, dy, dz, 247, 350)) hurt(e->x >> 16, y, e->z >> 16, 3);
}

/* ---------- the snowman's body: it asks for a head, rolls down its path and, when he was before it all the way, to the head. 0 waits, 1 rolls, 2 leaves the path, 3 jumps up, 4 stands */
static u8 sSnow;                    /* 1: he went along with it, 2: it is under the head */
static NOINLINE void snowball(struct Enemy *e, s16 dx, s16 dy, s16 dz, u16 to) {
    const struct Placed *p = &sRows[e->row];
    s16 t = e->timer++, d, x = e->x >> 16, z = e->z >> 16;
    if (e->state == 0) { if (!t) { e->scale = 102; e->falls = 10 * 256; e->wall = 0; sSnow = 0; } if (touches(dx, dy, dz, 437, 300) && say(110)) { foe_to(e, 1); e->speed = 160; } return; }
    if (mag(mx + 402) < 800 && mag(my - 461) < 800 && mag(mz + 2898) < 800 && !sSnow) sSnow = 1;
    if (e->state < 3) {
        d = e->y >> 16;
        if (e->state == 1 && along(e, line_of(p->a))) { d = to - e->yaw; e->target = mag(d) < 0x2000 && sSnow ? to : e->yaw; foe_to(e, 2); }
        foe_turn(e, e->target, 0x400);
        heavy(e, e->yaw, 0, 0);
        d -= (s16) (e->y >> 16);
        e->speed += d > 2 ? 24 : -1; if (e->speed > 70 * 16) e->speed = 70 * 16; if (e->speed < 160) e->speed = 160;
        if (e->scale < 256 && !(t & 3)) e->scale += 1 + (e->speed >> 9);
        sound_at(SND_BALL_ROLLS, dx, dz);
        if (e->state == 2 && mag(x + 4230) < 300 && mag(z - 1813) < 300) { foe_to(e, 3); e->vy = 80 * 256; e->speed = 240; e->yaw = turn_to(1813 - z, -4230 - x); sound_on(SND_SNOWMAN_BOUNCE, 230); puffs(x, e->y >> 16, z, 70); return; }
        if (e->state == 2 && t > 200) { sound_at(SND_SNOW_BREAKS, dx, dz); e->on = 0; return; }
        if (touches(dx, dy, dz, mul_8(210, e->scale) + 37, mul_8(350, e->scale))) hurt(x, e->y >> 16, z, 3);
    } else if (e->state == 3) {
        if (heavy(e, e->yaw, 0, 0) & G_DOWN && t > 3) { e->x = -4230L << 16; e->z = 1813L << 16; e->speed = 0; e->scale = 256; foe_to(e, 4); sSnow = 2; puffs(-4230, e->y >> 16, 1813, 70); }
    } else { if (touches(dx, dy, dz, 247, 550)) shoved(x, z, 249); if (dy < 550 && dy > -550) keep_off(e, 210); }
}
static NOINLINE void snowhead(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    const struct Placed *p = &sRows[e->row];
    s16 t = e->timer++;
    if (e->state == 0) { if (!e->run && can_talk(dx, dy, dz, 400) && say(109)) e->run = 1; if (sSnow == 2) { foe_to(e, 1); e->vy = 100 * 256; } }
    else if (e->state == 1) { e->vy -= 5 * 256; e->y += (s32) e->vy << 8; if (e->vy < 0 && (s16) (e->y >> 16) < p->y + 320) { e->y = (s32) (p->y + 320) << 16; e->vy = 0; foe_to(e, 2); sound_on(SND_KING_HIT, 240); jingle(SND_JINGLE_PUZZLE); } }
    else if (e->state == 2 && t > 30 && mag(dx) < 700 && mag(dz) < 700 && say(111)) { leaves_star(p); foe_to(e, 3); }
    if (dy < 150 && dy > -160) keep_off(e, 180);
}

/* ---------- Lakitu with his camera, at the bridge. 0 waits, 1 comes, 2 talks, 3 flies off */
static u8 sWelcomed;
static NOINLINE void camera_man(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far, u16 to) {
    s16 t = e->timer++, y = e->y >> 16;
    if (e->state == 0) {
        e->scale = 0;
        if (sWelcomed) { e->on = 0; return; }
        if (mag(mx) < 545 && my > 800 && mz > -2000 && mz < -177 && !(gMarioState->action & ACT_FLAG_AIR)) { foe_to(e, 1); e->x = 1800L << 16; e->y = 2400L << 16; e->z = -2400L << 16; e->scale = 256; }
        return;
    }
    e->yaw = to;
    if (e->state == 1) { slow_to(&y, my + 200, 20); e->y = (s32) y << 16; e->speed = far > 500 ? 640 : 0; if (far <= 500 && y == my + 200) foe_to(e, 2); if (t > 300) foe_to(e, 2); }
    else if (e->state == 2) { e->speed = 0; if (say(34)) { sWelcomed = 1; foe_to(e, 3); } }
    else { e->speed = -960; e->y += 20L << 16; if (far > 2800) { e->on = 0; return; } }
    e->x += (s32) q15(e->speed, sine(e->yaw)) << 12; e->z += (s32) q15(e->speed, cosine(e->yaw)) << 12;
}

/* ---------- it slides away when he comes. size 0: a mushroom, 1: a blue coin */
/* size: 0 a mushroom that slides, 1 a blue coin that does, 2 a mushroom that walks off, 3 one that runs away, 4 one that is in a pole and then comes after him.
   state: 0 waits, 1 slides; 2 spins out of what it was in, 3 walks, runs or comes, 4 goes out; mushroom_1up.inc.c */
static NOINLINE void mushroom(u8 size, s16 x, s16 y, s16 z, u16 yaw, s16 speed, s16 vy) {
    struct Enemy *e = foe_new(SLIDER, x, y, z, yaw);
    if (!e) { one_up(); return; }
    e->size = size; e->scale = 256; e->falls = 3 * 256; e->speed = speed; e->vy = vy; e->state = 2; e->floor = -11000;
    sound_on(SND_1UP_APPEAR, 230);
}
static void slid(struct Enemy *e) { e->on = 0; if (e->row != 255) sGone[e->row >> 3] |= 1 << (e->row & 7); }
static NOINLINE void slider(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    s16 y, t = e->timer++, fell = e->vy;
    u8 is = 0;
    if (e->state > 1 && e->size > 1) sparkle(e->x >> 16, e->y >> 16, e->z >> 16);
    if (e->state == 0) {
        if (e->size == 4) { /* he has to slide past two places: at its row's and 200 below */
            const struct Placed *p = &sRows[e->row];
            if (far >= 700 && !e->wall) return;
            if (touches(dx, dy, dz, 137, 100)) e->wall |= 1;
            if (touches(dx, dy - 200, dz, 137, 100)) e->wall |= 2;
            if (e->wall == 3) { slid(e); mushroom(4, p->x, p->y + 50, p->z, p->yaw, 0, 40 * 256); }
            return;
        }
        if (far < (e->size ? 1500 : 1000)) foe_to(e, 1);
    } else {
        if (e->state == 3 && e->size == 4) { /* pole_1up_move_towards_mario */
            s16 to = pitch_to(-dx, dy - 120, -dz);
            foe_turn(e, turn_to(-dz, -dx), 0x1000);
            to -= e->run; e->run += to > 0x1000 ? 0x1000 : to < -0x1000 ? -0x1000 : to;
            e->vy = q15(30 * 256, sine(e->run)); e->speed = q15(30 * 16, cosine(e->run));
            fell = 0;
        }
        is = heavy(e, e->yaw, 30, 0);
        if (is & G_LANDED && fell - e->falls < -4480) e->vy = -(fell - e->falls) >> 1;
    }
    switch (e->state) {
        case 1:
            e->falls = e->size ? 5 * 256 : 3 * 256;
            if (is & G_DOWN) { /* down the slope */
                struct Surface *s;
                f32 fx, fy, fz;
                RAW(fx) = e->x; RAW(fy) = e->y + (50L << 16); RAW(fz) = e->z;
                gLevelOnly = 1; find_floor(fx, fy, fz, &s); gLevelOnly = 0;
                if (s) { s16 nx = s->normal.x * 1024.0f, nz = s->normal.z * 1024.0f; if (mag(nx) > 20 || mag(nz) > 20) foe_turn(e, turn_to(nz, nx), 0x800); }
                e->speed += 400;
                if (e->size && is & G_LANDED) sound_at(SND_COIN_DROP, dx, dz);
            } else e->speed -= e->speed >> 6;
            if (is & G_WALL) e->yaw += 0x4000;
            y = e->size ? 75 * 16 : 40 * 16; if (e->speed > y) e->speed = y;
            if (e->size ? t > 600 : far > 5000) foe_to(e, 4);
            break;
        case 2:
            if (t < 5) e->vy = 40 * 256;
            else { u16 a = -0x4000 - 0x1000 * (t - 4); e->vy = q15(30 * 256, cosine(a)) + 2 * 256; e->speed = -q15(30 * 16, sine(a)); }
            if (t == 37) { foe_to(e, 3); e->speed = e->size == 2 ? 2 * 16 : e->size == 3 ? 8 * 16 : 10 * 16; e->run = -0x4000 - 0x1000 * 33; }
            return;
        case 3:
            if (e->size == 2 && t > 300) foe_to(e, 4);
            if (e->size == 3) { e->speed = 8 * 16; e->yaw = turn_to(dz, dx); if (is & G_WALL || far > 3000) foe_to(e, 4); }
            break;
        case 4: if (t >= 70) { slid(e); return; }
    }
    if (e->size == 1 ? !touches(dx, dy, dz, 137, 200) : !touches(dx, dy, dz, 67, 30)) return;
    slid(e);
    if (e->size == 1) { coins(5); sound_on(SND_COIN, 220); } else one_up();
}

static NOINLINE void person(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) {
    u16 to = turn_to(-dz, -dx);
    switch (e->kind) {
        case PENGUIN: if (e->size < 2) baby(e, dx, dy, dz, far, to); else if (e->size == 2) mother(e, dx, dy, dz, far, to); else if (e->size == 3) penguin_races(e, dx, dy, dz, far); else penguin_walks(e, dx, dy, dz); break;
        case KRACER: koopa_races(e, dx, dy, dz, far); break;
        case MIPS: mips(e, dx, dy, dz, far); break;
        case UKIKI: ukiki(e, dx, dy, dz, far, to); break;
        case HOOT: hoot(e, dx, dy, dz); break;
        case YOSHI: yoshi(e, dx, dy, dz, to); break;
        case KLEPTO: klepto(e, dx, dy, dz, far, to); break;
        case MANTA: manta(e, dx, dy, dz); break;
        case JETRING: jetring(e); break;
        case UNAGI: unagi(e, far); break;
        case SUSHI: sushi(e, dx, dy, dz); break;
        case BUB: bub(e, dx, dy, dz, far, to); break;
        case SCHOOL: school(e, far); break;
        case BUTTERFLY: butterfly(e, dy, far); break;
        case BIRDS: birds(e, dx, dz, far); break;
        case TWEESTER: tweester(e, dx, dy, dz, far, to); break;
        case WHIRL: whirl(e, dx, dy, dz); break;
        case WINDY: windy(e, dx, dy, dz, far, to); break;
        case BOOKEND: book(e, dx, dy, dz, far, to); break;
        case CHAIR: chair(e, dx, dy, dz, far, to); break;
        case PIANO: piano(e, dx, dy, dz, far, to); break;
        case BOOKMAN: bookman(e, far); break;
        case BULLET: bullet(e, dx, dy, dz, far, to); break;
        case MONEYBAG: moneybag(e, dx, dy, dz, far); break;
        case BOULDER: boulder(e, dx, dy, dz, far); break;
        case SNOWBALL: snowball(e, dx, dy, dz, to); break;
        case SNOWHEAD: snowhead(e, dx, dy, dz); break;
        case CAMLAKITU: camera_man(e, dx, dy, dz, far, to); break;
        case SLIDER: slider(e, dx, dy, dz, far); break;
        case LOOSE: loose(e, dx, dy, dz); break;
    }
}
static u8 from_afar(const struct Enemy *e) { /* these go on wherever he is */
    return (e->kind == PENGUIN && e->size == 3 && e->state > 1 && e->state < 6) || (e->kind == KRACER && e->state > 1 && e->state < 6) || (e->kind == SNOWBALL && e->state) || (e->kind == UKIKI && e->state > 2) || (e->kind == HOOT && e->state > 2) || (e->kind == CAMLAKITU && e->state) || e->kind == UNAGI || e->kind == MANTA || e->kind == JETRING || e->kind == LOOSE || (e->kind == BOULDER && sRoom == 4);
}

static NOINLINE void person_drawn(const struct Enemy *e, s16 x, s16 y, s16 z, u16 a) {
    static const u16 kShape[] = { SHAPE_PENGUIN, SHAPE_KOOPA, SHAPE_MIPS, SHAPE_UKIKI, SHAPE_HOOT, SHAPE_YOSHI, SHAPE_KLEPTO, SHAPE_MANTA, SHAPE_RING, SHAPE_UNAGI, SHAPE_SUSHI, SHAPE_BUB, SHAPE_FISH, SHAPE_BUTTERFLY, SHAPE_BIRD, SHAPE_TORNADO, SHAPE_PUFF, SHAPE_PUFF, SHAPE_BOOK, SHAPE_CHAIR, SHAPE_PIANO, SHAPE_BOOK, SHAPE_BULLET, SHAPE_MONEYBAG, SHAPE_BALL, SHAPE_SNOWBALL, SHAPE_SNOWHEAD, SHAPE_GUIDE, SHAPE_1UP, SHAPE_STAR };
    static const u32 kEight = 1UL << 0 | 1UL << 1 | 1UL << 2 | 1UL << 3 | 1UL << 4 | 1UL << 5 | 1UL << 6 | 1UL << 9 | 1UL << 10 | 1UL << 27;        /* seen from eight sides */
    int shape = kShape[e->kind - PENGUIN];
    s16 scale = e->scale;
    u8 i, k = e->kind;
    if (scale < 16) return;
    if (k == MANTA || k == JETRING) {
        for (i = 0; i < 5; i++) if (sRings[i].how) ring_drawn(&sRings[i], sRows[e->row].mesh);
        if (k == JETRING) return;
    }
    if (k == WHIRL && !e->size && !render_behind(x, y, z, 400)) { seen_through(128); render_actor_flat(x, y, z, SHAPE_WHIRLPOOL + (sTime & 3), 256, 0); render_fade = 0; }
    if (k == SCHOOL || k == BIRDS || k == WHIRL) {
        u16 yaw = gView.yaw;
        s16 vs = sine(yaw), vc = cosine(yaw);
        if (!flock(e->row) || (k == BIRDS && !e->state)) return;
        s16 big = k == BIRDS ? 179 : 256;
        if (k == WHIRL) { shape = SHAPE_BUBBLE; if (e->size == 2) shape = SHAPE_WHITE; else big = 320; }
        else if (k == SCHOOL && e->size & 2) shape = SHAPE_CYANFISH;
        { /* two heaps: behind him and before him */
            s16 cx = 0, cy = 0, cz = 0;
            u8 before[64], n = 0, m = 0;
            for (i = 0; i < sFlock->n; i++) {
                const struct Flier *f = sFly + i;
                if (mul_hi(f->x - mx, vs) + mul_hi(f->z - mz, vc) < 0) { before[m++] = i; continue; }
                if (!n) { n = 1; cx = f->x; cy = f->y; cz = f->z; }
                render_speck(f->x, f->y, f->z, shape, big);
            }
            if (n) render_cloud(cx, cy, cz);
            for (i = 0; i < m; i++) {
                const struct Flier *f = sFly + before[i];
                if (!i) { cx = f->x; cy = f->y; cz = f->z; }
                render_speck(f->x, f->y, f->z, shape, big);
            }
            if (m) render_cloud(cx, cy, cz);
        }
        return;
    }
    if (k == BUTTERFLY && e->size) {
        if (e->state == 0 || !flock(e->row)) return;
        for (i = 0; i < 3; i++) {
            const struct Flier *f = sFly + i;
            s16 t = f->b, up = 0;
            if (t < 0 || render_behind(f->x, f->y, f->z, 40)) continue;
            shape = SHAPE_BUTTERFLY; scale = 256;
            if (t <= 21) render_thin = 90 + (mag(sine((sTime + i * 5) * 0x1000)) >> 8);
            else if (i == e->run) { shape = SHAPE_1UP; scale = (t - 21) * 8; }
            else { shape = SHAPE_BOWL; scale = t < 51 ? (t - 21) * 17 >> 2 : ball_size(t - 51) >> 4; up = t < 51 ? 0 : 125; }
            render_actor_flat(f->x, f->y + up, f->z, shape, scale, 0);
            render_thin = 256;
        }
        return;
    }
    if (k == BUTTERFLY && e->state) render_thin = 90 + (mag(sine(sTime * 0x1000)) >> 8);     /* its wings */
    if (k == BOOKMAN) { if (e->state && e->run < 3) for (i = 0; i < 3; i++) if (!(e->wall >> i & 1)) { render_thin = 569; render_actor_flat(x - kBook[i][0], y + kBook[i][1] + 30, z - 50, SHAPE_BOOK, 230, 0); render_thin = 256; } return; }
    if ((k == WINDY && e->size) || (k == BOULDER && !e->size) || (k == BOOKEND && e->size == 1)) return;
    if (k == BOULDER) { boulder_drawn(e, x, y, z); return; }
    if (k == MONEYBAG) { if (e->state == 0 || (e->state == 1 && (e->timer & 2)) || (e->state == 4 && !(e->timer & 2))) { shape = SHAPE_COIN; } }
    if (k == SLIDER) { if (e->size == 1) shape = SHAPE_BLUE; if ((e->size == 4 && !e->state) || (e->state == 4 && e->timer > 30 && e->timer & 1)) return; }
    if (k == LOOSE && (e->walk == -2 ? sStars[kMain[gLevel]] >> 6 & 1 : pale(e->walk))) shape = SHAPE_BLUESTAR;
    if (k == UNAGI) { if (!e->state) shape = SHAPE_EEL + 24; else if (e->falls == 0 && e->timer < 95) shape = SHAPE_EEL + 8; else if (e->state == 3) shape = SHAPE_EEL + 16; else if (e->timer % 54 >= 27) shape = SHAPE_EEL; }
    if (kEight >> (k - PENGUIN) & 1) shape += (u16) (a + 0x1000) >> 13;
    if (k == BOOKEND) { if (e->size != 2 && e->state) { shape = SHAPE_BOOKBITES + (e->timer >> 1 & 1); if (e->state > 1 || e->timer > 30) scale = 768; else if (e->timer > 19) scale += (e->timer - 19) * 51; } y += mul_8(30, scale); }
    if (k == SNOWBALL) y += mul_8(180, scale);
    if (k == SNOWHEAD) y += 110;
    if (k == MONEYBAG && shape == SHAPE_COIN) y += 27;
    if (k == TWEESTER) { s16 w = cosine(e->timer * 0x200); render_thin = 295 + q15(38, w); render_low = 192 - q15(64, w); scale = (s16) ((u16) scale * 13 >> 5); }
    if (k == MIPS && e->speed) y += q15(27, mag(sine(e->timer * 0x800)));
    render_actor_flat(x, y, z, shape, scale, 0);
    render_thin = render_low = 256;
    if (k == CAMLAKITU) { s16 t = q15(4, cosine(sTime * 0x800)); render_actor_flat(x + t, y + t - 12, z, SHAPE_CLOUD, 512, 0); }
    /* what they have taken: Klepto in his claws, Ukiki on his head */
    if (k == KLEPTO && (sAway[0] & 1) && !e->size) render_actor_flat(x, y - 70, z, SHAPE_CAP + 2, 256, 0);
    if (k == UKIKI && (sAway[0] & 2) && e->size) render_actor_flat(x, y + 75, z, SHAPE_CAP + 2, 200, 0);
}
