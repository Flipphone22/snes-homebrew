/* The simple enemies: part of objects.c. What they are is in kFoes, how each moves is a small function; what he can do to them and they to him is one for all.
   state: 0 at first, 8 flat or a cloud, then gone; others are each one's own. timer counts in each state. */
enum { T_BOUNCE = 1 /* he may jump on it */, T_TWIRL = 2 /* and is thrown up, turning */, T_SHOCK = 4, T_FLIES = 8, T_SHOVE = 16 /* neither is hurt */, T_ONE = 32 /* one picture for all sides */, T_OWN = 64 /* it does all itself */, T_HARD = 128 /* he cannot harm it */ };
static const struct FoeKind { u8 r, h, r2, h2, damage, coins; u8 what, shape; s16 scale; } kFoes[] = { /* the hitboxes, with his 37 */
    { 127, 80, 117, 70, 2, 3, T_BOUNCE | T_TWIRL | T_ONE, SHAPE_SPINDRIFT, 256 },                    /* SPINDRIFT */
    { 77, 50, 87, 60, 1, 0, T_SHOCK | T_FLIES | T_ONE, SHAPE_AMP, 256 },                   /* AMP */
    { 107, 60, 77, 50, 2, 2, T_BOUNCE | T_TWIRL | T_FLIES, SHAPE_FOES, 384 },      /* FLYGUY */
    { 167, 70, 127, 60, 1, 3, T_BOUNCE, SHAPE_FOES + 8, 256 },                         /* SCUTTLE */
    { 187, 100, 187, 100, 3, 0, 0, SHAPE_FOES + 16, 256 },                              /* PIRANHA */
    { 217, 100, 187, 90, 2, 3, T_BOUNCE, SHAPE_FOES + 24, 256 },                        /* SKEETER */
    { 177, 80, 77, 60, 1, 1, T_BOUNCE | T_FLIES, SHAPE_FOES + 32, 256 },                /* BOO */
    { 137, 60, 107, 50, 2, 2, T_BOUNCE | T_FLIES, SHAPE_FOES + 40, 256 },               /* SNUFIT */
    { 110, 123, 100, 113, 1, 1, T_SHOVE, SHAPE_FOES + 48, 256 },                       /* BULLY */
    { 60, 60, 60, 60, 0, 0, T_ONE, SHAPE_BOWL, 100 },                                       /* SPITTER */
    { 127, 60, 97, 45, 0, 0, T_BOUNCE, SHAPE_KOOPA, 384 },                              /* KOOPA */
    { 187, 100, 0, 0, 0, 5, T_OWN, SHAPE_CHUCKYA, 512 },                                /* CHUCKYA */
    { 187, 100, 0, 0, 0, 0, T_OWN, SHAPE_HEAVEHO, 512 },                                /* HEAVEHO */
    { 102, 146, 102, 146, 2, 0, T_HARD, SHAPE_BLIZZARD, 256 },                          /* BLIZZARD */
    { 142, 75, 82, 60, 2, 0, T_BOUNCE, SHAPE_MOLE, 384 },                               /* MOLE */
    { 117, 150, 117, 150, 2, 0, T_HARD | T_ONE, SHAPE_MRI, 256 },                       /* MRI */
    { 137, 80, 107, 70, 1, 1, T_BOUNCE | T_ONE, SHAPE_SWOOP, 256 },                     /* SWOOP */
    { 0, 0, 0, 0, 0, 0, T_OWN | T_ONE, SHAPE_POKEY, 768 },                              /* POKEY */
    { 87, 50, 77, 50, 2, 5, T_BOUNCE | T_ONE, SHAPE_LAKITU, 256 },                      /* LAKITU */
    { 117, 50, 77, 40, 2, 0, T_ONE, SHAPE_SPINY, 256 },                                 /* SPINY */
    { 0, 0, 0, 0, 0, 0, T_OWN | T_ONE, SHAPE_BOWL, 256 },                              /* BALL */
    { 0, 0, 0, 0, 0, 0, T_OWN | T_ONE, SHAPE_BOMB, 256 },                               /* BOMBER */
    { 0, 0, 0, 0, 0, 0, T_OWN | T_ONE, SHAPE_FLAME, 256 },                              /* THROWER */
    { 0, 0, 0, 0, 0, 0, T_OWN | T_ONE, SHAPE_FLAME, 183 },                              /* FIREBALL */
    { 0, 0, 0, 0, 0, 0, T_OWN, SHAPE_FOES + 16, 0 },                                    /* FIREPLANT */
    { 0, 0, 0, 0, 0, 0, T_OWN | T_ONE, SHAPE_CRATE, 102 },                              /* CRATE */
    { 0, 0, 0, 0, 0, 0, T_OWN, SHAPE_BUBBA, 128 },                                      /* BUBBA */
    { 0, 0, 0, 0, 0, 0, T_OWN, SHAPE_FOES + 32, 768 },                                  /* BIGBOO */
    { 0, 0, 0, 0, 0, 0, T_OWN, SHAPE_WIGGLERHEAD, 1024 },                               /* WIGGLER */
    { 0, 0, 0, 0, 0, 0, T_OWN | T_ONE, SHAPE_HAND, 384 },                               /* EYEROK */
    { 0, 0, 0, 0, 0, 0, T_OWN, SHAPE_BOWSER, 256 },                                     /* BOWSER */
};
static const struct FoeKind kPerson = { 0, 0, 0, 0, 0, 0, T_OWN, SHAPE_PUFF, 256 };     /* game/people.inc */
#define FOE(e) ((e)->kind >= PENGUIN ? &kPerson : &kFoes[(e)->kind - SPINDRIFT])

static void burn(void) { /* interact_flame */
    struct MarioState *m = gMarioState;
    if (m->invincTimer || (m->action & (ACT_FLAG_INTANGIBLE | ACT_FLAG_INVULNERABLE)) || (m->flags & (MARIO_METAL_CAP | MARIO_VANISH_CAP))) return;
    if ((m->action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER)) || m->waterLevel - my > 50) return;
    mario_drop_held_object(m);
    m->marioObj->oMarioBurnTimer = 0;
    sound_on(SND_ON_FIRE, 230);
    set_mario_action(m, (m->action & ACT_FLAG_AIR) && m->vel[1] <= 0.0f ? ACT_BURNING_FALL : ACT_BURNING_JUMP, 1);
}

static int shock(s16 x, s16 y, s16 z) { /* interact_shock */
    struct MarioState *m = gMarioState;
    if (m->invincTimer || (m->action & (ACT_FLAG_INTANGIBLE | ACT_FLAG_INVULNERABLE)) || (m->flags & MARIO_VANISH_CAP)) return 0;
    mario_drop_held_object(m);
    use(255, x, y, z, 0); m->interactObj = &sUsed;
    m->hurtCounter += m->flags & MARIO_CAP_ON_HEAD ? 4 : 8;
    sound_on(SND_ATTACKED, 230);
    set_mario_action(m, m->action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER) ? ACT_WATER_SHOCKED : ACT_SHOCKED, (m->action & (ACT_FLAG_AIR | ACT_FLAG_ON_POLE | ACT_FLAG_HANGING)) == 0);
    return 1;
}

static u8 within(s16 dx, s16 dy, s16 dz, s16 r) { return mag(dx) < r && mag(dy) < r && mag(dz) < r && (u32) mul_32(dx, dx) + (u32) mul_32(dy, dy) + (u32) mul_32(dz, dz) < (u32) mul_32(r, r); }
static NOINLINE s16 dist3(s16 dx, s16 dy, s16 dz) { /* 4000: that or more */
    u32 d;
    if (mag(dx) >= 4000 || mag(dy) >= 4000 || mag(dz) >= 4000) return 4000;
    d = (u32) mul_32(dx, dx) + (u32) mul_32(dy, dy) + (u32) mul_32(dz, dz);
    return d >= 16000000UL ? 4000 : root(d);
}
static NOINLINE u8 shot(u8 what, s16 x, s16 y, s16 z, u16 yaw, s16 speed, s16 vy, u8 size) { /* size: a fire's, 64 is 1 */
    u8 i;
    for (i = 0; i < LOOT; i++) if (!sLoot[i].on) {
        sLoots = 1; sLoot[i].on = what; sLoot[i].x = x; sLoot[i].y = y; sLoot[i].z = z; sLoot[i].vy = vy; sLoot[i].timer = 100; sFire[i] = size;
        if (what == L_FIRE) { sLoot[i].floor = yaw; sLoot[i].vx = speed; sLoot[i].vz = speed - 5; } else { sLoot[i].floor = 0; sLoot[i].vx = q15(speed, sine(yaw)); sLoot[i].vz = q15(speed, cosine(yaw)); }
        return 1;
    }
    return 0;
}
static void shoot(const struct Enemy *e, s16 speed) { /* a ball, at him, in a straight line */
    s16 x = e->x >> 16, y = (s16) (e->y >> 16) + 38, z = e->z >> 16, dy = my + 60 - y, far = dist3(mx - x, 0, mz - z);
    if (far < 100) far = 100;
    dy = dy > 400 ? 400 : dy < -400 ? -400 : dy;
    shot(L_BULLET, x, y, z, e->yaw, speed, dy * speed / far, speed == 20);      /* 20: Mr. I's */
}
/* obj_spit_fire: down at first, then along the ground, slower, a little towards him. up, on: from where on it */
static void spit(const struct Enemy *e, s16 up, s16 on, u8 size, s8 vy) { shot(L_FIRE, (s16) (e->x >> 16) + q15(on, sine(e->yaw)), (s16) (e->y >> 16) + up, (s16) (e->z >> 16) + q15(on, cosine(e->yaw)), e->yaw, vy == -8 ? 20 : 25, vy, size); }
static u8 smooth(s16 *vel, u16 *a, u16 to, s16 part, s16 by, s16 min, s16 max) { /* obj_smooth_turn. part: of 32768 */
    s16 d = to - *a, v;
    slow_to(vel, q15(d, part), by);
    v = mag(*vel); if (v < min) v = min; if (v > max) v = max;
    *a += d > v ? v : d < -v ? -v : d;
    return *a == to;
}
static void bounced(s16 top, s16 v) { struct MarioState *m = gMarioState; RAW(m->pos[1]) = (s32) top << 16; RAW(m->vel[1]) = (s32) v << 16; m->flags &= ~MARIO_UNKNOWN_08; } /* bounce_off_object */
static u16 away(u16 yaw, s16 by) { return chance() & 1 ? yaw + by : yaw - by; }    /* obj_random_fixed_turn */

static NOINLINE void foe_flies(struct Enemy *e) { /* no ground, no walls */
    e->x += (s32) q15(e->speed, sine(e->yaw)) * 256; e->z += (s32) q15(e->speed, cosine(e->yaw)) * 256; e->y += (s32) e->vy << 8;
}

/* each: dx, dy, dz: from him; far: the larger of the two across */
static NOINLINE void spindrift(struct Enemy *e, u8 turn, s16 dx, s16 dz, s16 far) {
    const struct Placed *p = &sRows[e->row];
    if (turn & 1) e->target = mag(mx - p->x) > 1000 || mag(mz - p->z) > 1000 ? turn_to(p->z - (s16) (e->z >> 16), p->x - (s16) (e->x >> 16)) : far > 300 ? turn_to(-dz, -dx) : e->target;
    foe_turn(e, e->target, 0x400);
    e->speed = 4 * 256;
    if (!enemy_walk(e, turn)) e->yaw += 0x4000;
}

static NOINLINE void amp(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) { /* size: how far it goes round, / 100; 9: it comes after him */
    const struct Placed *p = &sRows[e->row];
    s16 wave = q15(e->size == 9 ? 20 : 30, cosine(sTime * 0x8B0));
    if (e->state == 2) { if (++e->timer > 90) foe_to(e, e->size == 9); return; }        /* it has just shocked him */
    if (!(sTime + e->row & 15) && far < 1500) sound_at(SND_AMP, dx, dz);
    if (e->size != 9) {
        e->yaw += 0x400;
        e->x = (s32) (p->x + q15(e->size * 100, sine(e->yaw))) << 16; e->z = (s32) (p->z + q15(e->size * 100, cosine(e->yaw))) << 16; e->y = (s32) (p->y + wave) << 16;
    } else if (e->state == 0) {
        if (far < 800 && ++e->timer > 90) foe_to(e, 1);
    } else {
        s16 to = my + 150, y = e->floor;
        foe_turn(e, turn_to(-dz, -dx), 0x400);
        e->speed = 12 * 256; e->vy = 0;
        foe_flies(e);
        e->floor = y > to + 10 ? y - 10 : y < to - 10 ? y + 10 : to;
        e->y = (s32) (e->floor + wave) << 16;
        if (mag(mx - p->x) > 1500 || mag(mz - p->z) > 1500) { e->on = 0; return; }
    }
}

static NOINLINE void flyguy(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) { /* 0 comes, 1 swoops down, 2 up again, 3 spits fire */
    u16 to = turn_to(-dz, -dx);
    e->timer++;
    if (e->state == 0) {
        s16 d;
        foe_turn(e, to, 0x300);
        d = to - e->yaw;
        e->speed = 10 * 256; e->vy = q15(384, cosine(sTime * 0x400));
        if (e->timer > 30 && d > -0x2000 && d < 0x2000 && far < 400 && dy > 0) {
            if (e->size && (chance() & 1)) foe_to(e, 3); else { foe_to(e, 1); e->speed = 20 * 256; e->vy = -15 * 256; }
        }
    } else if (e->state == 1) {
        e->vy += 128;
        if (e->vy >= 0 || dy < 20) foe_to(e, 2);
    } else if (e->state == 2) {
        e->yaw += 0x180; e->speed = 15 * 256;
        if (e->vy < 15 * 256) e->vy += 128;
        if (dy > 300) { foe_to(e, 0); e->vy = 0; }
    } else {
        e->speed = 0; e->vy = 0;
        foe_turn(e, to, 0x800);
        if (e->timer == 20) { sound_at(SND_BLOW_FIRE, dx, dz); s16 d = dist3(dx, 0, dz), v = d < 25 ? 23 : (s16) (mul_32(dy, 25) / d); spit(e, 38, 20, 91, v < 5 ? -5 : v > 23 ? -23 : v == 8 ? -9 : -v); }
        if (e->timer > 40) foe_to(e, 0);
    }
    foe_flies(e);
}

static NOINLINE void scuttle(struct Enemy *e, u8 turn, s16 dx, s16 dy, s16 dz) { /* 0 falls, 1 walks, 2 turns from a wall, 3 thrown back, 4 stands still, 6 in its hole; wall: it runs at him; walk, run, jump: where it landed. size 1: out of a hole, whenever the one before is gone; 2: that has given its coins */
    u8 lands = (s16) (e->y >> 16) == e->floor && !e->vy;
    s16 hx = e->walk - (s16) (e->x >> 16), hz = e->run - (s16) (e->z >> 16);
    if (e->state == 6) {
        if (++e->timer <= 30 || within(dx, dy, dz, 500) || !within(dx, dy, dz, 1500)) return;
        sound_at(SND_SCUTTLEBUG_ALERT, dx, dz);
        foe_to(e, 0); e->yaw = sRows[e->row].yaw; e->speed = 30 * 256; e->vy = 80 * 256; e->y += 0x10000;
        return;
    }
    if (e->state != 1) e->wall = 0;
    switch (e->state) {
        case 0: if (lands) { sound_at(SND_GOOMBA_ALERT, dx, dz); e->walk = e->x >> 16; e->run = e->z >> 16; e->jump = e->y >> 16; foe_to(e, 1); } break;
        case 1:
            e->speed = 5 * 256;
            if (!within(mx - e->walk, 0, mz - e->run, 1000)) e->target = turn_to(hz, hx);
            else if (!e->wall) {
                e->target = turn_to(-dz, -dx);
                if (mag((s16) (e->target - e->yaw)) < 0x800) { e->wall = 1; e->vy = 20 * 256; e->y += 0x10000; sound_at(SND_SCUTTLEBUG_ALERT, dx, dz); }
            } else { e->speed = 15 * 256; if (++e->wall > 51) e->wall = 0; }
            foe_turn(e, e->target, 0x200);
            break;
        case 2:
            if (foe_turn(e, e->target, 0x400)) e->state = 1;
            if ((s16) (e->y >> 16) - e->jump < -200) { e->on = 0; return; }
            break;
        case 3: if (lands) { foe_to(e, 4); e->speed = 2 * 256; } break;
        case 4: if (++e->timer > 30) foe_to(e, 0); break;
    }
    if (lands && !((sTime + e->row) & (e->speed < 10 * 256 ? 15 : 7))) sound_at(SND_SCUTTLE, dx, dz);
    if (!enemy_walk(e, turn)) { if (e->state == 1) { e->target = e->yaw + 0x8000; e->state = 2; e->speed = 5 * 256; } }
}

/* 0 far away, 1 sleeps, 2 bites, 3 has woken up, 4 stops, 5 was hit, 6 shrinks, 7 is gone until he has gone away, 9 grows again */
static NOINLINE void piranha(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    struct MarioState *m = gMarioState;
    s16 far = dist3(dx, dy, dz);
    u8 fast = m->vel[1] > 10.0f || m->forwardVel > 10.0f, hit;
    e->timer++;
    switch (e->state) {
        case 0: e->scale = 256; if (far < 1200) foe_to(e, 1); return;
        case 1: if (far < 400 && fast) foe_to(e, 3); break;
        case 2:
            if (e->timer % 90 == 12 || e->timer % 90 == 28 || e->timer % 90 == 50 || e->timer % 90 == 64) sound_at(SND_PIRANHA_PLANT_BITE, dx, dz);
            foe_turn(e, turn_to(-dz, -dx), 0x400);
            if (far > 500 && e->timer % 90 == 89) { foe_to(e, 4); return; }
            if (touches(dx, dy, dz, 187, 100)) { if (m->flags & MARIO_METAL_CAP) foe_to(e, 5); else hurt(e->x >> 16, e->y >> 16, e->z >> 16, 3); }
            return;
        case 3: if (e->timer > 10) foe_to(e, 2); break;
        case 4: if (e->timer > 25) foe_to(e, 1); if (far < 400 && fast) foe_to(e, 2); return;
        case 5: if (e->timer > 69) { foe_to(e, 6); sound_at(SND_SHRINKS, dx, dz); } return;
        case 6: e->scale -= 10; if (e->scale <= 0) { e->scale = 0; drop(L_BLUE, e->x >> 16, e->y >> 16, e->z >> 16, 0, 0); foe_to(e, 7); } return;
        case 7: if (far > 1200) { foe_to(e, 9); e->scale = 77; } return;
        case 9: e->scale += 5; if (e->scale >= 256) foe_to(e, 0); return;
    }
    if (far > 500 || !touches(dx, dy, dz, 287, 200)) return;
    hit = attack(dx, e->y >> 16, dz);
    if (hit) {
        if (hit == 2) { bounced((s16) (e->y >> 16) + 200, 30); sound_on(SND_BOUNCE, 220); }
        sound_at(SND_PIRANHA_PLANT_DYING, dx, dz); foe_to(e, 5);
    } else if (touches(dx, dy, dz, 187, 100)) { if (e->state == 3) hurt(e->x >> 16, e->y >> 16, e->z >> 16, 3); else foe_to(e, 3); }
}

/* 0 waits, 1 slides over the water, 2 walks: only on the ground. walk: so long it waits, run: how fast it turns; wall: it turns from a wall; jump: the water */
static NOINLINE void skeeter(struct Enemy *e, u8 turn, s16 dx, s16 dy, s16 dz) {
    const struct Placed *p = &sRows[e->row];
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, d;
    u8 wet, home = !within(p->x - x, p->y - y, p->z - z, 1000);          /* treat_far_home_as_mario */
    u16 to = home ? turn_to(p->z - z, p->x - x) : e->yaw;
    if (turn & 2 || !e->timer) { e->jump = WHOLE(*(f32 []) { find_water_level(x, z) }); e->floor = WHOLE(*(f32 []) { find_floor(x, y + 100, z, &(struct Surface *) { 0 }) }); }
    wet = e->jump > e->floor;
    e->timer++;
    if (e->state == 0) {
        e->speed = 0;
        if (!wet) { if (e->timer > e->walk && e->timer % 40 == 39) foe_to(e, 2); }
        else if (e->timer > 60) {
            if (!smooth(&e->run, &e->yaw, e->target, 655, 5, 50, 200)) ;
            else if (e->walk) e->walk--;
            else if (e->timer % 50 == 49) { sound_at(SND_WALKING_WATER, dx, dz); foe_to(e, 1); e->speed = 80 * 256; e->run = 0; e->target = e->yaw; }
        }
    } else if (e->state == 1) { /* target: where it slides to */
        if (!wet) { foe_to(e, 0); return; }
        slow_to(&e->speed, 0, 205);
        if (!e->speed && e->timer % 20 == 19) { e->target = home ? to : away(e->yaw, chance() & 0x1FFF); foe_to(e, 0); e->walk = chance() % 30; }
    } else {
        if (wet) { foe_to(e, 0); return; }
        if (e->wall) { if (foe_turn(e, e->target, 0x400)) e->wall = 0; }
        else {
            if (home) { e->target = to; e->walk = 20 + chance() % 30; }
            if (within(dx, dy, dz, 500)) { e->target = turn_to(-dz, -dx); d = 20 * 256; }
            else {
                d = 10 * 256;
                if (e->walk) e->walk--;
                else if (e->timer % 20 == 19) { if (chance() & 3) e->target = away(e->yaw, 0x2000); else e->state = 0, e->timer = 0; e->walk = 100 + chance() % 100; }
            }
            slow_to(&e->speed, d, 102);
            foe_turn(e, e->target, 0x400);
        }
        if (!(e->timer % 10)) sound_at(SND_SKEETER, dx, dz);
        if (!enemy_walk(e, turn)) { e->target = e->yaw + 0x8000; e->wall = 1; }
        return;
    }
    if (!wet) { if (y != e->floor) enemy_walk(e, turn); return; }
    e->y = (s32) e->jump << 16;
    if (!e->speed) return;
    d = e->yaw; e->yaw = e->target; e->vy = 0; foe_flies(e); e->yaw = d;     /* it slides off a wall without turning */
    if (turn & 1) {
        struct WallCollisionData c;
        c.x = e->x >> 16; RAW(c.y) = e->y; c.z = e->z >> 16; c.offsetY = 20.0f; c.radius = 180.0f;
        if (find_wall_collisions(&c)) { e->x = RAW(c.x); e->z = RAW(c.z); if (into(&c, e->target)) { e->target = off_wall(c.walls[0], e->target); e->speed = mul_8(e->speed, 77); } }
    }
}

/* boo.inc.c: 20 of 255 a step between 40 and 255, and its size 0.6 + 0.4 times that */
static NOINLINE void boo(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) { /* 0 comes, 1 hides: he looks at it. scale: it is smaller while it hides */
    const struct Placed *p = &sRows[e->row];
    s16 d = gMarioState->faceAngle[1] - turn_to(dz, dx);
    u8 seen = d > -0x3000 && d < 0x3000;
    if (e->state == 3) { if (++e->timer > 30) e->state = 0; }                           /* he was on it: it slips away */
    else if (seen != e->state) { foe_to(e, seen); if (!seen) sound_at(SND_BOO_LAUGH, 2000, 0); }
    slow_to(&e->scale, e->state == 1 ? 169 : 256, 8);
    if (e->state == 1) return;
    foe_turn(e, mag(mx - p->x) > 1500 || mag(mz - p->z) > 1500 ? turn_to(p->z - (s16) (e->z >> 16), p->x - (s16) (e->x >> 16)) : turn_to(-dz, -dx), 0x200);
    e->speed = e->state == 3 ? -10 * 256 : 10 * 256;
    e->vy = dy > 60 && dy < 500 ? -2 * 256 : dy < 20 && dy > -300 ? 2 * 256 : 0;
    foe_flies(e);
}

static NOINLINE void snufit(struct Enemy *e, s16 dx, s16 dy, s16 dz) { /* 0 goes round, swells before it shoots, 1 shoots three times. walk: its size's part, run: how far that is, wall: so many shot */
    const struct Placed *p = &sRows[e->row];
    s16 far = dist3(dx, dy, dz), size;
    e->timer++;
    if (far < 800) foe_turn(e, turn_to(-dz, -dx), 2000); else e->yaw += 200;
    if (e->state == 0) {
        if (far < 800 && e->timer > far / 10) {
            s16 a = e->run;
            e->run = a > 1500 ? a - 1500 : a < -1500 ? a + 1500 : 0; slow_to(&e->walk, 600, 15);
            if (!e->run && e->walk == 600) { foe_to(e, 1); e->wall = 0; }
        } else e->target += 400;
    } else {
        s16 a = -0x8000 - e->run;               /* to half way round */
        e->run = a > 3000 ? e->run + 3000 : a < -3000 ? e->run - 3000 : -0x8000;
        slow_to(&e->walk, 167, 20);
        if (e->run == -0x8000 && e->walk == 167) foe_to(e, 0);
        else if (e->wall < 3 && e->timer >= 3) { e->wall++; e->timer = 0; sound_at(SND_SNUFIT, dx, dz); shoot(e, 40); }
    }
    size = e->walk + 666 + q15(e->walk, cosine(e->run));
    e->scale = size > 1000 ? (s16) ((s32) size * 256 / 1000) : 256;
    e->x = (s32) (p->x + q15(100, cosine(e->target))) << 16; e->z = (s32) (p->z + q15(100, sine(e->target))) << 16; e->y = (s32) (p->y + q15(8, cosine(sTime * 4000))) << 16;
}

static void lay_bridge(void) { u16 i; for (i = 0; i < sCount; i++) if (sRows[i].kind == PLATFORM && sRows[i].move == TUMBLE && gone(i)) { show(i, 1); door_shown(sRows[i].param, 1); } } /* across the lava */
static NOINLINE void bully(struct Enemy *e, u8 turn, s16 dx, s16 dz, s16 far) { /* 0 walks about, 1 after him, 2 knocked back. In lava it is gone */
    const struct Placed *p = &sRows[e->row];
    struct Surface *s;
    s16 y = e->y >> 16;
    u8 big = e->size && e->size < 4;
    e->timer++;
    if (e->state == 5) { /* the one that comes when its three helpers are gone */
        e->scale = 0;
        if (sMinions < 3) { e->timer = 0; return; }
        if (e->timer == 1) jingle(SND_JINGLE_PUZZLE);
        if (e->timer > 90) { e->scale = 512; e->vy = 0; e->speed = 0; e->floor = 307; foe_to(e, 6); }
        return;
    }
    if (e->state == 6) {
        e->vy -= 5 * 256; e->y += (s32) e->vy << 8;
        if ((s16) (e->y >> 16) <= e->floor) { e->y = (s32) e->floor << 16; e->vy = 0; foe_to(e, 0); sound_at(SND_THWOMP, dx, dz); puff(e->x >> 16, e->floor, e->z >> 16); }
        return;
    }
    if (e->state == 2) { slow_to(&e->speed, 0, big ? 230 : 300); if (!e->speed && e->timer > 18) foe_to(e, 1); }
    else if (e->state == 1) {
        if (e->timer < 10) foe_turn(e, turn_to(-dz, -dx), 0x1000);
        e->speed = e->timer < 10 ? 3 * 256 : big ? 30 * 256 : 20 * 256;
        if (e->timer > (big ? 35 : 30)) e->timer = 0;
        if (mag(mx - p->x) > 1000 || mag(mz - p->z) > 1000) foe_to(e, 0);
    } else {
        e->speed = 5 * 256;
        if (turn & 1) e->target = turn_to(p->z - (s16) (e->z >> 16), p->x - (s16) (e->x >> 16)) + 0x1800;
        foe_turn(e, e->target, 0x200);
        if (mag(mx - p->x) < 800 && mag(mz - p->z) < 800) foe_to(e, 1);
    }
    if (!(sTime & 7) && e->speed && e->state != 2) sound_at(big ? SND_BULLY_WALKING : SND_BULLY_WALK, dx, dz);
    { /* it goes over the edge, unlike the others, but only when it is pushed */
        f32 fx, fy, fz;
        s32 x = e->x + (s32) q15(e->speed, sine(e->state == 2 ? e->target : e->yaw)) * 256, z = e->z + (s32) q15(e->speed, cosine(e->state == 2 ? e->target : e->yaw)) * 256;
        s16 h;
        RAW(fx) = x; RAW(fy) = e->y + (60L << 16); RAW(fz) = z;
        if (turn & 1) { f32_find_wall_collision(&fx, &fy, &fz, 40.0f, 60.0f); x = RAW(fx); z = RAW(fz); }
        h = WHOLE(*(f32 []) { find_floor(fx, fy, fz, &s) });
        if (!s || s->type == SURFACE_DEATH_PLANE || (e->state != 2 && (s->type == SURFACE_BURNING || y - h > 100))) { if (e->state != 2) e->yaw += 0x8000; return; }
        e->x = x; e->z = z; e->floor = h;
        if (y > h) { e->vy -= 4 * 256; e->y += (s32) e->vy << 8; if ((s16) (e->y >> 16) < h) { e->y = (s32) h << 16; e->vy = 0; } }
        else { e->y = (s32) h << 16; e->vy = 0; }
        if ((s->type == SURFACE_BURNING && (s16) (e->y >> 16) <= h) || (e->size == 2 && (s16) (e->y >> 16) < 1030)) { /* its end */
            const struct Placed *q = p;
            sGone[e->row >> 3] |= 1 << (e->row & 7);
            sound_at(SND_BULLY_DIES, dx, dz);
            foe_to(e, 8); e->wall = 31;
            if (big) { leaves_star(q); if (e->size == 1) lay_bridge(); return; }
            if (e->size == 4) sMinions++;
            drop(L_COIN, mx, my, mz, 0, 0); sound_on(SND_COIN_SPURT, 220);
        }
    }
}

static NOINLINE void spitter(struct Enemy *e, s16 dx, s16 dy, s16 dz) { /* walk: how fast it grows, its size: 1000 is 1 */
    e->timer++;
    if (e->state == 0) {
        slow_to(&e->run, 200, 2);
        if (e->timer > 150 && within(dx, dy, dz, 800)) { foe_to(e, 1); e->walk = 50; }
    } else {
        e->yaw = turn_to(-dz, -dx);
        if (e->timer < 10) { e->run += e->walk; e->walk -= 10; }        /* obj_grow_then_shrink */
        else if (e->timer > 17) {
            s16 was = e->run;
            slow_to(&e->run, 100, 50);
            if (was >= 150 && e->run < 150) { sound_at(SND_FLAME_BLOWN, dx, dz); spit(e, 0, 0, 183, -8); }
            if (e->run == 100) foe_to(e, 0);
        }
    }
    e->scale = e->run >> 2;
}

#include "foes2.inc"
#include "people.inc"

static NOINLINE void foe(struct Enemy *e, u8 turn) {
    const struct FoeKind *k = FOE(e);
    s16 dx = (s16) (e->x >> 16) - mx, dy = (s16) (e->y >> 16) - my, dz = (s16) (e->z >> 16) - mz, far = mag(dx), x, y, z;
    u8 hit, big_;
    if (mag(dz) > far) far = mag(dz);
    if (e->kind >= PENGUIN) { person(e, dx, dy, dz, far); return; }
    if (e->state == 8 && e->kind < BIGBOO) {
        if (e->wall == 31) { /* obj_lava_death: a bully sinks */
            e->y -= 10L << 16;
            if (!(e->timer & 7)) { sound_at(SND_BULLY_DIES, dx, dz); death_smoke(e->x >> 16, e->y >> 16, e->z >> 16); }
            if (++e->timer < 31) return;
        } else if (!foe_dying(e)) return;
        if (e->kind == KOOPA) drop(e->size == 0 ? L_BLUE : L_COIN, e->x >> 16, e->y >> 16, e->z >> 16, 0, 0);
        if (!(e->kind == SCUTTLE && e->size == 2)) coins_fly(k->coins, e->x >> 16, e->y >> 16, e->z >> 16);
        if (e->kind == SCUTTLE && e->size) { const struct Placed *p = &sRows[e->row]; e->size = 2; foe_to(e, 6); e->x = (s32) p->x << 16; e->y = (s32) (e->floor = p->y) << 16; e->z = (s32) p->z << 16; }   /* the next one */
        else e->on = 0;
        return;
    }
    switch (e->kind) {
        case SPINDRIFT: spindrift(e, turn, dx, dz, far); break;
        case AMP: amp(e, dx, dy, dz, far); break;
        case FLYGUY: flyguy(e, dx, dy, dz, far); break;
        case SCUTTLE: scuttle(e, turn, dx, dy, dz); if (e->state == 0 || e->state == 6) return; break;
        case PIRANHA: {
            u8 was = e->state;
            piranha(e, dx, dy, dz);
            if (was == 1 && e->state != 1) bits(B_BURST, 10, (e->x >> 16) + q15(180, sine(e->yaw)), (e->y >> 16) + 72, (e->z >> 16) + q15(180, cosine(e->yaw)), 5 + (wild() & 7), 10, 10, 256);     /* its bubble */
            if (was != 5 && e->state == 5) purples(e->x >> 16, e->y >> 16, e->z >> 16);
            return; }
        case SKEETER: skeeter(e, turn, dx, dy, dz); break;
        case BOO: boo(e, dx, dy, dz, far); break;
        case SNUFIT: snufit(e, dx, dy, dz); break;
        case BULLY: bully(e, turn, dx, dz, far); break;
        case SPITTER: spitter(e, dx, dy, dz); return;
        case KOOPA: koopa(e, turn, dx, dz, far); break;
        case CHUCKYA: chuckya(e, turn, dx, dy, dz, far); return;
        case HEAVEHO: heaveho(e, turn, dx, dy, dz); return;
        case BLIZZARD: blizzard(e, dx, dy, dz); if (e->state == 1 || e->state == 6) return; break;
        case MOLE: mole(e, dx, dy, dz); if (e->state == 0) return; break;
        case MRI: mri(e, dx, dz, far); if (e->state == 5) return; break;
        case SWOOP: swoop(e, turn, dx, dy, dz); break;
        case POKEY: pokey(e, turn, dx, dz, far); return;
        case LAKITU: lakitu(e, dx, dy, dz, far); break;
        case SPINY: spiny(e, turn); break;
        case BALL: ball(e, dx, dy, dz); return;
        case THROWER: thrower(e, dx, dy, dz); return;
        case FIREBALL: fireball(e, turn, dx, dy, dz); return;
        case FIREPLANT: fireplant(e, dx, dy, dz); return;
        case CRATE: crate(e, turn, dx, dy, dz); return;
        case BUBBA: bubba(e, turn, dx, dy, dz); return;
        case BIGBOO: bigboo(e, dx, dy, dz, far); return;
        case WIGGLER: wiggler(e, dx, dy, dz, far); return;
        case EYEROK: eyerok(e, dx, dy, dz, far); return;
        case BOWSER: bowser(e, dx, dy, dz, far); return;
        default: bomber(e, far, dx, dy, dz); return;
    }
    if (!e->on || e->state == 8 || far > 212) return;
    x = e->x >> 16; y = e->y >> 16; z = e->z >> 16; dx = x - mx; dy = y - my; dz = z - mz;
    big_ = e->kind == BULLY && e->size && e->size < 4;
    { u8 big = e->kind == BULLY && e->size && e->size < 4; if ((big && e->state > 4) || !touches(dx, dy, dz, big ? 152 : k->r, big ? 235 : k->h)) return; }
    if (k->what & T_SHOCK) { if (e->state != 2 && !(e->size == 9 && !e->state) && shock(x, y, z)) foe_to(e, 2); return; }
    if (e->kind == BOO && (e->state == 1 || e->state == 3)) return;
    hit = k->what & T_HARD ? 0 : attack(dx, y, dz);
    if (k->what & T_SHOVE) { /* interact_bully */
        if (hit && hit != 5) {
            e->target = gMarioState->faceAngle[1]; e->speed = hit == 2 ? 20 * 256 : 46 * 256; foe_to(e, 2);
            if (hit != 1) gMarioState->forwardVel = -16.0f;
            shoved(x, z, big_ ? 157 : 115);
            if (hit == 2) gMarioState->vel[1] = 30.0f;
            sound_on(big_ ? SND_LARGE_BULLY_ATTACKED : SND_BULLY_HIT, 230);
        } else if (e->state != 2) {
            if (gMarioState->invincTimer) return;
            hurt(x, y, z, 0); shoved(x, z, big_ ? 157 : 115);
            e->target = turn_to(dz, dx); e->speed = 10 * 256; foe_to(e, 2);
        }
        return;
    }
    if (hit && (hit != 2 || (k->what & T_BOUNCE))) {
        if (hit == 2) {
            struct MarioState *m = gMarioState;
            RAW(m->pos[1]) = (s32) (y + k->h) << 16;
            m->vel[1] = k->what & T_TWIRL ? 80.0f : 30.0f;
            sound_on(SND_BOUNCE, 220);
            m->flags &= ~MARIO_UNKNOWN_08;
            if (k->what & T_TWIRL) { mario_drop_held_object(m); set_mario_action(m, ACT_TWIRLING, 0); }
            if (e->kind == BOO) { foe_to(e, 3); return; }
        }
        if (e->kind == KOOPA) {
            if (e->state == 3 && e->timer < 10) return;
            if (e->size == 1) sound_on(SND_KOOPA_DAMAGE, 230);
            if (e->size == 1) { /* out of its shell */
                e->size = 0; foe_to(e, 3); e->speed = 20 * 256; if (hit != 2 && hit != 3) e->yaw = turn_to(dz, dx);
                drop(L_SHELL, x, y, z, 0, 0);
                return;
            }
        }
        if (e->kind == MOLE) { /* it comes again */
            sound_on(SND_DYING_ENEMY, 230);
            mole_hit(e);
            return;
        }
        if (e->kind == KOOPA || e->kind == SPINY) { foe_struck(e, hit, kicks(hit)); if (e->row != 255) sGone[e->row >> 3] |= 1 << (e->row & 7); return; }
        foe_to(e, 8); e->wall = 0;
        sound_on((hit == 2 || hit == 3) && e->kind != SKEETER && e->kind != SNUFIT && e->kind != SWOOP && e->kind != SCUTTLE && e->kind != SPINDRIFT ? SND_STOMPED : e->kind == FLYGUY || e->kind == KOOPA ? SND_FLY_DIES : e->kind == SKEETER || e->kind == SNUFIT ? SND_SNUFIT_SKEETER_DEATH : e->kind == SWOOP ? SND_SWOOP_DEATH : e->kind == GOOMBA && e->size == 1 ? SND_ENEMY_DEATH_LOW : SND_DYING_ENEMY, 230);
        if (e->row != 255 && !(e->kind == SCUTTLE && e->size)) sGone[e->row >> 3] |= 1 << (e->row & 7);
        if (e->kind == BOO && e->size) { sGhosts++; if (sGhosts == 5) { jingle(SND_JINGLE_PUZZLE); sCarousel = e->size == 3; } if (e->size == 3) { u16 i; for (i = 0; i < sCount; i++) if (sRows[i].kind == BOO && sRows[i].param == 3 && sRows[i].a == sGhosts) { show(i, 1); break; } } } /* the next one of the merry-go-round's */
        return;
    }
    if (touches(dx, dy, dz, k->r2, k->h2)) {
        hurt(x, y, z, k->damage);
        if (e->kind == SCUTTLE && e->state && e->state < 3) { foe_to(e, 3); e->speed = -10 * 256; e->vy = 30 * 256; e->y += 0x10000; sound_at(SND_SCUTTLEBUG_ALERT, dx, dz); }
    }
}

static NOINLINE void foe_start(struct Enemy *e, const struct Placed *p) {
    e->scale = FOE(e)->scale; e->timer = 0;
    if (p->kind == KOOPA && p->param == 4) e->scale = 205;
    if (p->kind == MRI && p->param) e->scale = 512;
    if (p->kind == BALL && p->param == 4) e->scale = 77;
    if (p->kind >= PENGUIN) { /* cur_obj_scale, SCALE */
        s16 s = p->kind == PENGUIN ? (p->param < 2 ? 256 : p->param < 4 ? 1024 : 1536) : p->kind == KRACER || p->kind == UNAGI ? 768 : p->kind == MANTA ? 640 : p->kind == BOOKEND || p->kind == SNOWHEAD ? 179 : p->kind == BULLET ? 102 : 256;
        e->scale = s;
    }
    e->run = p->kind == SPITTER ? 200 : 0; e->walk = 0;
    if (p->kind == WIGGLER) { u8 i; for (i = 0; i < 3; i++) { sWorm[i].x = p->x; sWorm[i].y = p->y; sWorm[i].z = p->z - 100 * i; } }     /* it may be drawn before its first step */
    if (p->kind == BULLY && p->param && p->param < 4) { e->scale = 512; if (p->param == 3) e->state = 5; }
    if (p->kind == CRATE && p->param) e->scale = 128;
    if (p->kind == AMP && p->param == 9) e->floor = p->y;
    if (p->kind == SCUTTLE && p->param) e->state = 6;
    if (p->kind == SKEETER) e->timer = 0;
    if (p->kind == BLIZZARD) { e->state = p->param == 1 ? 7 : 1; e->jump = p->param == 1 ? 24 : -200; e->r = p->param == 1 ? 15 : 0; e->r2 = 0; }
    if (p->kind == FIREPLANT) { e->run = 0; e->scale = 0; e->wall = 0; }
}

/* a jet of fire, flamethrower.inc.c: a flame a step there, 16 in all, each larger than the one behind it; seven of them here. run: how far it is. kind 1 is blue, 2 slow, 3 falls, 4 goes up */
static NOINLINE void jet_drawn(s16 x, s16 y, s16 z, u16 yaw, s16 run, u8 kind) {
    static const u8 kAt[] = { 0, 16, 32, 64, 112, 176, 255 };
    s16 s = sine(yaw), c = cosine(yaw);
    s8 k;
    for (k = 0; k < 7; k += render_fancy ? 1 : 2) {
        s16 d = (u16) mul_32(run, kAt[k]) >> 8, down = kind == 3 ? mul_q15(d, 9657) : 0, size = kind == 2 ? 73 + mul_8(d, 82) : 37 + mul_8(d, 74), fx = x, fy = y, fz = z;
        if (kind == 4) fy += d; else { fx += q15(d, s); fz += q15(d, c); fy -= down < 300 ? down : 300; }
        render_speck(fx, fy, fz, render_flames[kind == 1], size);
        if (k == 3 || k == 6 || (!render_fancy && k == 2)) render_cloud(fx, fy, fz);
    }
}
/* the ten flames of bouncing_fireball.inc.c, each a step behind the one before, and smaller; every other one here */
static NOINLINE void fireballs_drawn(const struct Enemy *e, s16 x, s16 y, s16 z, s16 vx, s16 vz) {
    s16 v = e->vy >> 8, low = e->floor + 30;
    u8 k, n;
    for (k = 1, n = 2; k < 5 && n <= e->timer; k++, n += 2) {
        s16 h = y - n * v - 2 * n * (n - 1);
        if (h < low) h = low + low - h;
        render_speck(x - n * vx, h, z - n * vz, render_flames[0], 183 - 37 * k);
    }
    render_cloud(x - 4 * vx, y, z - 4 * vz);
}
static u8 piranha_bubble(const struct Enemy *e) { /* how large, 16 is 1: with its breath */
    s16 t = e->timer % 56;
    return 16 + (t < 23 ? q15(64, cosine(t * 712)) : t > 31 ? q15(64, sine((t - 31) * 528)) : 0);
}

static NOINLINE void foe_drawn(const struct Enemy *e, s16 x, s16 y, s16 z, u16 a) {
    const struct FoeKind *k = FOE(e);
    if (e->kind >= PENGUIN) { person_drawn(e, x, y, z, a); return; }
    s16 scale = e->scale;
    if (e->kind == MOLE || e->kind == BLIZZARD) { /* out of the ground: what is under it is not drawn */
        s16 up = e->kind == MOLE ? y - 60 : y + e->jump + (q15(20, mag(sine(e->run)))), in;
        if (e->state == (e->kind == BLIZZARD) || scale < 16) return;
        in = e->floor - up + (e->kind == MOLE ? 78 : mul_8(28, scale));
        if (e->kind == BLIZZARD && mag(e->run) > 0x2400) { render_actor_flat(x, y, z, SHAPE_SNOWLIES, scale, 0); return; }
        render_actor_flat(x, up, z, k->shape + ((u16) (a + 0x1000) >> 13), scale, in > 0 ? in : 0);
        if (sAway[0] & 8 && sRows[e->row].param == 2 && e->kind == BLIZZARD && in < 100) render_actor_flat(x, up + 116, z, SHAPE_CAP + 2, scale + (scale >> 2), 0);
        return;
    }
    if (scale < 16 || (e->kind == SCUTTLE && e->state == 6) || (e->kind == BALL && !e->state) || (e->kind == BOMBER && !e->state) || (e->kind == FIREBALL && !e->state)) return;
    if (e->kind >= BIGBOO && boss_drawn(e, x, y, z, a)) return;
    if (e->kind == THROWER) { if (e->state) jet_drawn(x, y, z, e->yaw, e->run, e->size); return; }
    if (e->kind == FIREBALL) { s16 vx = q15(e->speed >> 8, sine(e->yaw)), vz = q15(e->speed >> 8, cosine(e->yaw)); y += 30; fireballs_drawn(e, x, y, z, vx, vz); }
    if (e->kind == SWOOP) { if (e->state == 0 || (e->state == 1 && e->timer < 7)) render_actor_flat(x, y - 90, z, SHAPE_HANGS, scale, 0); else render_actor_flat(x, y, z, SHAPE_SWOOP, scale, 0); return; }
    if (e->kind == LAKITU && e->state != 8) { s16 t = q15(2, cosine(sTime * 0x800)); render_actor_flat(x, y, z, SHAPE_LAKITU, scale, 0); render_actor_flat(x + t, y + t - 12, z, SHAPE_CLOUD, 512, 0); return; }
    if (e->kind == SKEETER && e->state < 2 && e->jump > e->floor) render_actor_flat(x, y - 10, z, SHAPE_RIPPLE, 205, 0);
    if (e->kind == BUBBA && ((e->run > 0 && e->run < 15) || e->run > 20)) { render_actor_flat(x, y, z, SHAPE_BITES + ((u16) (a + 0x1000) >> 13), scale, 0); return; }
    if (e->kind == POKEY) { u8 i; for (i = 0; i < e->wall; i++) { s16 t = sTime * 0x800 + i * 0x4000; render_actor_flat(x + q15(6, cosine(t)), y + 120 * (e->wall - 1 - i) + 66, z + q15(6, sine(t)), SHAPE_POKEY + (i > 0), 768, 0); } return; }
    if (e->kind == PIRANHA && e->state == 1) { render_speck(x + q15(180, sine(e->yaw)), y + 72, z + q15(180, cosine(e->yaw)), SHAPE_BUBBLE, piranha_bubble(e) << 4); render_cloud(x + q15(180, sine(e->yaw)), y, z + q15(180, cosine(e->yaw))); }
    if (e->kind == KOOPA) foe_flat(e);
    /* oGraphYOffset */
    y += e->kind == AMP || e->kind == SPITTER ? 40 : e->kind == FLYGUY ? 30 : e->kind == BOO ? mul_8(60, scale) : e->kind == BALL ? (scale < 200 ? 39 : 130) : e->kind == SPINY ? -17 : e->kind == BOMBER ? mul_8(40, scale) : 0;
    if (e->kind == BOMBER) { s16 s = e->run >> 2; y += mul_8(40, s); render_low = 256 + s; render_thin = 256 - (e->wall == 3 ? s << 2 : s); }
    if (e->kind == BOO && e->state != 8) seen_through((e->scale - 153) * 5 / 2);
    render_actor_flat(x, y, z, k->shape == SHAPE_FLAME ? render_flames[0] : (e->kind == BULLY && e->size == 2 ? SHAPE_CHILLBULLY : k->shape) + (k->what & T_ONE ? 0 : (u16) (a + 0x1000) >> 13), scale, e->kind == BULLY && e->state == 8 ? e->floor - y : 0);
    render_fade = 0; render_low = render_thin = 256;
}
