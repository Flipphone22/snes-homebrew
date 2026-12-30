/* The levels' own things: water that rises and sinks, what breaks, what is only there before or after something, noises: part of objects.c, after talk.inc */
static struct { u8 on, all; s16 was, now, to, by, bob; } sLake;     /* the level's water, if it moves: was: where the lists have it; now; to */
static u8 sTop;                         /* 1 + the row of the tiny island's top, that he may pound */
static u8 sPillars, sDrained, sDry, sDrying;    /* the moat's: bits, and it is empty; the pond on Tiny-Huge Island: it is empty, steps until then */
static struct { s16 x, y, z; u8 t; } sAir;      /* a large bubble out of a chest: air for him */
static struct { u8 row, t; } sClam;             /* the one that is open: 1 + its row; steps since */
static u8 sNext, sWrong;                 /* the chest that is to be opened, 1 to 5; 1 + the row of a wrong one */
static s16 sEntry;                      /* how high he went into the last painting */
static u16 sFalls, sFalling;            /* bits: the pieces of Bowser's platform in the Sky that fall; steps since he is dying */
static s16 sNoise; static u8 sNoiseTime;        /* 1 + the row that is heard, and how long still */
static struct { s16 speed, turn, neck, raise; u8 lifts, frame; } sDorrie;
#define PROP(p) ((u8) (p)->b)

extern s16 gRegions[];          /* game/collision.c: how many boxes of water, then 6 words each */
static void regions(s16 y, u8 which) { s16 i; for (i = 0; i < gRegions[0]; i++) if (which == 255 || which == i || (which == 254 && i != 1)) gRegions[6 + 6 * i] = y; }
static void prop_gone(u8 row) { show(row, 0); if (sRows[row].param) door_shown(sRows[row].param, 0); not_solid(row); }
static s16 sPond;       /* how high it was */
static void pond_dry(void) { render_water(sPond, -32767, sPond, 1); regions(-11000, 2); }

#define BOXES (sLake.on == 2 ? 254 : 255)    /* the castle's cellar has another water, that stays */
static NOINLINE void level_state(void) { /* what has happened before he came */
    u16 i;
    render_wet_from = -32768; sPit = 0; sGun.row = 0; sTold = 0; gShake = 0;
    sLake.on = 0; sDrying = 0; sFalls = sFalling = 0; sNoise = 0; sNoiseTime = 0; sPillars = 0; sNext = 1; sWrong = 0; sTop = 0; sAir.t = 0; sClam.row = 0;
    sDorrie.speed = sDorrie.turn = sDorrie.raise = 0; sDorrie.neck = -0x26F4;
    sPond = gRegions[0] > 2 ? gRegions[18] : 0;
    for (i = 0; i < sCount; i++) {
        const struct Placed *p = &sRows[i];
        if (p->kind == CANNON && p->b >= 0) { if (p->a >= 0 && (sLidless >> kMain[gLevel] & 1)) lid_off(i); if (p->param) door_shown(p->param, 0); }    /* talk.inc, pit() */
        if (p->kind == WATERS || (p->kind == PLATFORM && p->move == DRAIN)) {
            sLake.on = p->kind == WATERS ? 1 : 2; sLake.was = sLake.now = sLake.to = gRegions[6];
            if (p->kind == WATERS && gLevel == 9) sLake.now = sLake.to = sEntry >= 1600 ? 2816 : sEntry > 1382 ? 1024 : sLake.was;
        }
        if (p->kind == CAPSWITCH) door_shown(p->param + !(sCaps >> p->a & 1), 0);
        if ((p->kind == PURPLE && p->move == PRESS) || (p->kind == PLATFORM && p->move == GATE)) door_shown(p->param + 1, 0);
        if (p->kind != SOLID) continue;
        if ((PROP(p) == 4 && sKeys & 2) || (PROP(p) == 7 && sDrained) || (PROP(p) == 8 && gStarCount >= 120)
            || (PROP(p) == 11 && sStars[9] & 1) || (PROP(p) == 12 && !(sStars[9] & 1))) prop_gone(i);       /* the picture of the docks */
        if (PROP(p) == 9) { if (sDry) { prop_gone(i); pond_dry(); } else if (p->mesh == 255) sTop = i + 1; }
    }
    if (sLake.on == 2) { render_wet_from = 900; if (sDrained) { regions(-11000, 254); render_water(sLake.was, -32767, sLake.was, 1); } sLake.on = 0; }
    else if (gLevel == 4 && sDrained) { render_water(gRegions[6], -32767, 0, 1); regions(-11000, 255); }
    else if (sLake.on) { regions(sLake.now, 255); render_water(sLake.was, sLake.now, sLake.now, 1); }
}

static void broken_wall(u8 row, const struct Placed *p) {
    prop_gone(row); sound_on(SND_WALL_BREAKS, 250);
    puffs(p->x, p->y, p->z, 80);
}
static u8 round_him(const struct Placed *p, s16 r, s16 h) { return touches(p->x - mx, p->y - my, p->z - mz, r + 37, h); }

static s16 far_from_row(u8 row) { s16 a = mag(mx - sRows[row].x), b = mag(mz - sRows[row].z); return a > b ? a : b; }
static u8 sShot;                    /* he came flying out of a cannon a step ago: a wall that throws him back breaks too */
static void air_and_clam(void);
static NOINLINE void places(void) {
    struct MarioState *m = gMarioState;
    u8 i;
    if (sLake.on) {
        s16 y;
        if (sLake.now != sLake.to) {
            slow_to(&sLake.now, sLake.to, sLake.by);
            sound_on(SND_SAND, 220);
            if (sLake.on == 2 && sLake.now <= sLake.was - 1500) { /* the moat */
                regions(-11000, 254); sLake.on = 0; render_water(sLake.was, -32767, sLake.was, 1); return;
            }
        }
        if (sLake.on == 1) sLake.bob += 0x200;
        y = sLake.now + q15(20, sine(sLake.bob));
        regions(y, BOXES);
        render_water(sLake.was, y, sLake.now, sLake.now != sLake.to ? !(sTime & 7) : sLake.all);
        sLake.all = sLake.now != sLake.to;
    }
    if (sAir.t || sClam.row) air_and_clam();
    if (sWrong && far_from_row(sWrong - 1) > 500) sWrong = 0;
    if (sDrying) { sound_on(SND_WATER_DRAIN, 220); { s16 y = sPond - 50 + sDrying; regions(y, 2); render_water(sPond, y, y, 0); } if (!--sDrying) { sDry = 1; pond_dry(); jingle(SND_JINGLE_PUZZLE); } }
    if (sFalling) { /* the pieces one after the other */
        if ((sFalling - 1) % 20 == 0 && sFalling < 181) sFalls |= 1 << (sFalling - 1) / 20;
        if (sFalling < 200) sFalling++;
    }
    if (sTop && m->action == ACT_GROUND_POUND_LAND && round_him(&sRows[sTop - 1], 463, 400)) { broken_wall(sTop - 1, &sRows[sTop - 1]); sound_on(SND_CAP_SWITCH, 230); bits(B_CHUNK, 10, mx, my + 30, mz, 20, 0, 50, 77); bits(B_FLAKE, 12, mx, my, mz, 40, 40, 40, 100); sTop = 0; sDrying = 50; }
    if (gLevel == 15) { /* bbh_merry_go_round.inc.c: the wind out of doors, and its own music near it */
        static u8 was; u8 near = sRoom == 10 && !sCarousel;
        if (sRoom == 13) sound_on(SND_HOWLING_WIND, 200);
        if (near != was) { was = near; song(near ? SONG_CAROUSEL : 0); }
    }
    if (sNoiseTime) {
        const struct Placed *p = &sRows[sNoise - 1];
        static const u16 kNoises[3] = { SND_WATERFALL, SND_DRONING, SND_SAND };
        sNoiseTime--;
        if (p->param < 3) sound_at(kNoises[p->param], p->x - mx, p->z - mz);
        else if (p->param == 4) { if (!(sTime & 127)) sound_on(SND_OUTDOORS, 160); }
        else if (!(chance() & 63)) sound_at(p->a == 1 ? SND_BIRD1 : p->a == 2 ? SND_BIRD2 : SND_BIRD, p->x - mx, p->z - mz);
    }
    if (sMovings) for (i = 0; i < MOVING; i++) {
        const struct Moving *o = &sMoving[i];
        const struct Placed *p = &sRows[o->row];
        if (!o->on || p->kind != SOLID) continue;
        switch (PROP(p)) {
            case 1: if (round_him(p, 100, 100) && struck(p->x - mx, p->y, p->z - mz)) broken_wall(o->row, p); break;
            case 2: if ((sShot || m->action == ACT_SHOT_FROM_CANNON) && round_him(p, 300, 400)) { if (p->b >> 8) jingle(SND_JINGLE_PUZZLE); broken_wall(o->row, p); hurt(p->x, p->y, p->z, 1); } break;
        }
    }
    sShot = m->action == ACT_SHOT_FROM_CANNON;
}
static void noise_near(u8 row, const struct Placed *p, s16 d) { /* the nearest */
    const struct Placed *o = &sRows[sNoise - 1];
    if (sNoiseTime && sNoise != (s16) row + 1) { s16 a = mag(o->x - mx), b = mag(o->z - mz); if ((a > b ? a : b) <= d) return; }
    sNoise = row + 1; sNoiseTime = 40;
}
static void diamond(const struct Placed *p) { /* the water comes to where it is */
    static s16 sLast;
    if (sLake.on != 1 || sLake.now != sLake.to || (sLake.to == p->y && sLast == gLevel)) return;
    sLast = gLevel; sLake.to = p->y; sLake.by = 10; sound_on(SND_WATER_SWITCH, 230);
}
/* a pillar of the moat has been pounded into the ground; the second lets the water out */
static u8 pillar(u8 row) { u8 i = 0; while (sRows[i].kind != PLATFORM || sRows[i].move != DRAIN) i++; return i == row ? 1 : 2; }
static void pillar_down(u8 row) {
    u8 i;
    sPillars |= pillar(row);
    if (sPillars != 3 || sDrained) return;
    sDrained = 1; sLake.on = 2; sLake.was = sLake.now = gRegions[6]; sLake.by = 5; sLake.to = -2450; sLake.bob = 0;
    for (i = 0; i < sCount; i++) if (sRows[i].kind == SOLID && PROP(&sRows[i]) == 7) prop_gone(i);
    jingle(SND_JINGLE_PUZZLE);
}
static int shock(s16 x, s16 y, s16 z);
static NOINLINE void air_and_clam(void) {
    if (sAir.t) { /* bhv_water_air_bubble_loop */
        s16 dx = sAir.x - mx, dz = sAir.z - mz;
        if (sAir.t <= 30) sAir.y += 3;
        else { u16 a = turn_to(-dz, -dx); sAir.y += 3; sAir.x += q15(10, sine(a)); sAir.z += q15(10, cosine(a)); }
        sAir.x += about(4); sAir.z += about(4);
        if (++sAir.t > 200 || (sAir.t > 31 && touches(dx, sAir.y - 150 - my, dz, 437, 150))) {
            if (sAir.t <= 200) gMarioState->healCounter += 20;
            sAir.t = 0; sound_on(SND_QUIET_BUBBLE, 200); bits(B_BUBBLE, 10, sAir.x, sAir.y, sAir.z, 3, 7, 4, 256);
        } else if (sAir.y > gMarioState->waterLevel) sAir.t = 0;
    }
    if (sClam.row) { /* clam.inc.c */
        const struct Placed *p = &sRows[sClam.row - 1];
        s16 dx = p->x - mx, dz = p->z - mz;
        u8 t = ++sClam.t;
        if (t == 1) sound_at(SND_CLAM_SHELL2, dx, dz);
        if (t == 8) { s8 i; pictured(sClam.row - 1, 0); for (i = -6; i < 6; i += 2) { u16 a = p->yaw + (i << 8) * 5; bit(0, B_BUBBLE, p->x + q15(100, sine(a)), p->y + 30, p->z + q15(100, cosine(a)), 0, 7, 0, 256); } }
        if (t == 175) { sound_at(SND_CLAM_SHELL3, dx, dz); pictured(sClam.row - 1, 1); ring(0, p->x, p->y, p->z); }
        if (t == 254) sClam.row = 0;
    }
}
static void clam(u8 row, const struct Placed *p, s16 dx, s16 dy, s16 dz) {
    if (!sClam.row && sTime > 150 && touches(dx, dy, dz, 500, 500)) { sClam.row = row + 1; sClam.t = 0; }
    if ((sClam.row != row + 1 || sClam.t < 30 || sClam.t >= 175) && touches(dx, dy, dz, 187, 80)) hurt(p->x, p->y, p->z, 2);
}
static void air_and_clam_drawn(void) {
    if (sAir.t && !render_behind(sAir.x, sAir.y, sAir.z, 100)) render_actor_flat(sAir.x, sAir.y, sAir.z, SHAPE_BUBBLE, 1024, 0);
    if (sClam.row && sClam.t >= 8 && sClam.t < 175) { const struct Placed *p = &sRows[sClam.row - 1]; if (!render_behind(p->x, p->y, p->z, 100)) render_actor_flat(p->x, p->y + 10, p->z, SHAPE_CLAMOPEN, 256, 0); }
}
/* four chests, to be opened in their order; the ship's let its water out */
static void chest(u8 row, const struct Placed *p, s16 dx, s16 dy, s16 dz) {
    s16 d = (s16) (gMarioState->faceAngle[1] + 0x8000) - (s16) p->yaw;
    if (dy < 150 && dy > -150) { away_from(p->x, p->z, 150); dx = p->x - mx; dz = p->z - mz; }
    if (sWrong || p->a < sNext || d > 0x3000 || d < -0x3000 || mul_32(dx, dx) + mul_32(dy, dy) + mul_32(dz, dz) > 150L * 150) return;
    if (p->a != sNext) { sNext = 1; sWrong = row + 1; sound_on(SND_CAMERA_BUZZ, 230); shock(p->x, p->y, p->z); return; }
    sound_on(SND_RIGHT_ANSWER, 230); sound_on(sLake.on || gLevel == 36 || gLevel == 6 || gLevel == 7 ? SND_CLAM_SHELL1 : SND_CHEST, 240);
    if (sLake.on || gLevel == 36 || gLevel == 6 || gLevel == 7) { sAir.x = p->x + q15(43, sine(p->yaw)); sAir.y = p->y + 22; sAir.z = p->z + q15(43, cosine(p->yaw)); sAir.t = 1; }
    if (++sNext < 5) return;
    jingle(SND_JINGLE_PUZZLE);
    if (gLevel == 36) { sLake.on = 3; sLake.was = sLake.now = gRegions[6]; sLake.to = -335; sLake.by = 5; sLake.bob = 0; }
    else if (p->b >= 0) { puff(sRows[p->b].x, sRows[p->b].y, sRows[p->b].z); show(p->b, 1); jingle(SND_JINGLE_APPEARS); }
}
/* Bowser comes down on a piece of his platform in the Sky: it falls */
static void bowser_falls_on(s16 x, s16 z) {
    s16 best = 700; u8 i, at = 255;
    for (i = 0; i < sCount; i++) if (sRows[i].kind == PLATFORM && sRows[i].move == FALLS && !gone(i)) {
        const struct Mesh *q = mesh_at(sRows[i].mesh);
        s16 a = mag(sRows[i].x + q->mid[0] - x), b = mag(sRows[i].z + q->mid[2] - z);
        if (b > a) a = b;
        if (a < best) { best = a; at = sRows[i].b; }
    }
    if (at != 255) sFalls |= 1 << at;
}

/* bhvWaterMist2: nine discs that lie on the water where the waterfall comes down; each is somewhere else within 75 of its place in every step */
static const s16 kMist[9][2] = { { -4878, -5690 }, { -4996, -5548 }, { -5114, -5406 }, { -5212, -5219 }, { -5311, -5033 }, { -5419, -4895 }, { -5527, -4757 }, { -5686, -4733 }, { -5845, -4710 } };
static NOINLINE void mist_drawn(void) {
    s16 dx = gView.x + 5350, dz = gView.z + 5200, up = gView.y + 767, far;
    u16 r = sTime * 0x6D2B;
    u8 i;
    if (sDrained || mag(dx) > 6000 || mag(dz) > 6000 || up < 40 || render_behind(-5350, -767, -5200, 900)) return;
    far = mag(dx) > mag(dz) ? mag(dx) + (mag(dz) >> 1) : mag(dz) + (mag(dx) >> 1);
    render_low = up >= far ? 230 : 20 + (s16) (mul_32(up, 210) / far);         /* flat, seen from this height */
    for (i = 0; i < 9; i++, r = r * 5 + 0x3619) {
        seen_through(r & 0x300 ? 200 : 100);        /* 200 to 250 there, but soft at the edges */
        render_speck(kMist[i][0] + (r >> 9) - 64, -767, kMist[i][1] + (r & 127) - 64, SHAPE_MIST, 5376);
    }
    render_fade = 0; render_low = 256;
    render_cloud(-5350, -767, -5200);
}
