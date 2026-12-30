/* More of them: part of objects.c, before foe(). size: the original's second parameter; a row's b: what else it needs */
static u16 home_or_him(const struct Enemy *e, s16 limit, s16 dx, s16 dz) { /* it does not go further than that from where it belongs */
    const struct Placed *p = &sRows[e->row];
    return mag(mx - p->x) > limit || mag(mz - p->z) > limit ? turn_to(p->z - (s16) (e->z >> 16), p->x - (s16) (e->x >> 16)) : turn_to(-dz, -dx);
}
static NOINLINE void foe_dies(struct Enemy *e) { foe_to(e, 8); e->wall = 0; if (e->row != 255) sGone[e->row >> 3] |= 1 << (e->row & 7); }

/* 0 stands, 1 walks, 2 runs from him, 3 has lost its shell and slides, 4 runs about without; size: 1 with the shell, 0 without, 4 the tiny ones */
static NOINLINE void koopa(struct Enemy *e, u8 turn, s16 dx, s16 dz, s16 far) {
    s16 d = turn_to(-dz, -dx) - e->yaw, to = 0;
    e->timer++;
    if (e->size == 0 && e->state < 3) foe_to(e, 4);
    if (e->wall) e->wall--;
    if (e->state < 2 && far < 300 && mag(d) < 0x3000) foe_to(e, 2);
    switch (e->state) {
        case 0: if (e->timer > 40) { foe_to(e, 1); e->target = e->yaw + (chance() & 1 ? 0x2000 : -0x2000); e->run = 60 + (chance() & 63); } break;
        case 1: to = 3 * 256; foe_turn(e, e->target, 0x200); if (e->timer > e->run) foe_to(e, 0); break;
        case 2:
            to = 17 * 256;
            if (e->timer > 30 && far > 800) { foe_to(e, 0); break; }
            if (!e->wall) e->target = turn_to(dz, dx);
            foe_turn(e, e->target, 0x400);
            break;
        case 3: if (e->timer > 60) foe_to(e, 4); slow_to(&e->speed, 0, 128); if (e->speed > 5 * 256 && !(e->timer & 3)) smoke(e->x >> 16, e->y >> 16, e->z >> 16, 256); break;
        default: {
            u8 i;
            to = 20 * 256;
            if (!e->wall) {
                e->target = far < 800 ? turn_to(dz, dx) : e->target;
                if (!(e->timer & 63)) e->target += (chance() & 0x3FFF) - 0x2000;
                for (i = 0; i < LOOT; i++) if (sLoot[i].on == L_SHELL) { /* back to its shell */
                    s16 sx = sLoot[i].x - (s16) (e->x >> 16), sz = sLoot[i].z - (s16) (e->z >> 16);
                    e->target = turn_to(sz, sx);
                    if (mag(sx) < 50 && mag(sz) < 50) { sLoot[i].on = 0; e->size = 1; foe_to(e, 0); }
                }
            }
            foe_turn(e, e->target, 0x600);
        }
    }
    if (e->state != 3) slow_to(&e->speed, to, 256);
    if (e->speed > 1024 && !(sTime & 7)) sound_at(SND_KOOPA_WALK, dx, dz);
    if (!enemy_walk(e, turn)) { e->target = e->yaw + 0x8000; e->wall = 20; e->speed = 0; }
}

/* 0 looks for him, 1 runs, 2 slows down, 3 goes home, 4 thrown, 5 has him, 6 stands, 9 is carried */
static NOINLINE void chuckya(struct Enemy *e, u8 turn, s16 dx, s16 dy, s16 dz, s16 far) {
    const struct Placed *p = &sRows[e->row];
    struct MarioState *m = gMarioState;
    u16 him = turn_to(-dz, -dx);
    s16 d = him - e->yaw, x = e->x >> 16, y = e->y >> 16, z = e->z >> 16;
    u8 home = mag(mx - p->x) > 2000 || mag(mz - p->z) > 2000;
    e->timer++;
    if (sHolds == e && sCarried && e->state != 4) e->state = 9;
    switch (e->state) {
        case 0: e->speed = 0; if (home) { foe_to(e, 3); break; } foe_turn(e, him, 0x400); if (e->timer > 40 || mag(d) < 0x1000) foe_to(e, 1); break;
        case 1: slow_to(&e->speed, 30 * 256, 1024); if (mag(d) > 0x4000) foe_to(e, 2); if (home) foe_to(e, 3); break;
        case 2: slow_to(&e->speed, 0, 1024); if (e->timer > 48) foe_to(e, 0); break;
        case 3:
            if (mag(x - p->x) < 500 && mag(z - p->z) < 500) e->speed = 0; else { e->speed = 10 * 256; foe_turn(e, turn_to(p->z - z, p->x - x), 0x800); }
            if (!home) foe_to(e, 0);
            break;
        case 4: { /* it breaks where it lands */
            struct Surface *s;
            f32 h;
            e->x += (s32) q15(e->speed, sine(e->yaw)) * 256; e->z += (s32) q15(e->speed, cosine(e->yaw)) * 256;
            e->vy -= 4 * 256; e->y += (s32) e->vy << 8;
            h = find_floor(e->x >> 16, (s16) (e->y >> 16) + 100, e->z >> 16, &s);
            if (!s || (s16) (e->y >> 16) <= WHOLE(h) || e->timer > 60) { sound_at(SND_CHUCKYA_DEATH, dx, dz); foe_dies(e); }
            return;
        }
        case 5: { /* turns with him, then throws him forward */
            u8 thrown = 0;
            if (m->controller->stickMag < 30.0f) e->target = 0; else if (!e->target && m->controller->stickMag > 40.0f) { e->target = 1; e->walk++; }
            if (m->input & INPUT_A_PRESSED) e->walk++;
            e->yaw += 0x400;
            if (e->walk > 10) thrown = 10; else if (e->timer > e->run) thrown = 40;
            mx = x + q15(110, sine(e->yaw)); mz = z + q15(110, cosine(e->yaw)); my = y + 100;
            RAW(m->marioObj->header.gfx.pos[0]) = RAW(m->pos[0]) = (s32) mx << 16;
            RAW(m->marioObj->header.gfx.pos[1]) = RAW(m->pos[1]) = (s32) my << 16;
            RAW(m->marioObj->header.gfx.pos[2]) = RAW(m->pos[2]) = (s32) mz << 16;
            sUsed.oMoveAngleYaw = e->yaw; m->faceAngle[1] = e->yaw;
            if (thrown) {
                m->marioObj->oInteractStatus |= INT_STATUS_MARIO_UNK2 | INT_STATUS_MARIO_UNK6;
                m->forwardVel = m->vel[1] = thrown == 40 ? 40.0f : 10.0f;
                if (thrown == 40) sound_on(SND_KING_THROW, 230);
                foe_to(e, 6);
            }
            return;
        }
        case 6: e->speed = 0; if (e->timer > 100) foe_to(e, 0); break;
        case 9:
            if (sCarried == 2 && m->heldObj) { e->x = (s32) mx << 16; e->z = (s32) mz << 16; e->y = (s32) (my + 110) << 16; e->yaw = m->faceAngle[1]; }
            else if (m->action != ACT_PICKING_UP) { sHolds = 0; sCarried = 0; foe_to(e, 6); }
            return;
    }
    if (e->speed > 256) sound_at(SND_CHUCKYA_MOVE, dx, dz);
    if (e->speed && !enemy_walk(e, turn)) foe_to(e, 2);
    if (!sCarried && sHolds == e) sHolds = 0;
    if (!touches(dx, dy, dz, 187, 100) || e->state == 6) return;
    if (mag(d) <= 0x2AAA) {
        if (sCarried || m->invincTimer || (m->action & (ACT_FLAG_AIR | ACT_FLAG_INVULNERABLE | ACT_FLAG_ATTACKING | ACT_FLAG_INTANGIBLE))) return;
        use(e->row, x, y, z, e->yaw);
        m->interactObj = m->usedObj = &sUsed; m->faceAngle[1] = e->yaw;
        sound_on(SND_OOOF, 230);
        foe_to(e, 5); e->speed = 0; e->walk = e->target = 0; e->run = 20 + (chance() & 31);
        set_mario_action(m, ACT_GRABBED, 0);
    } else if (grabs()) sHolds = e; else { if (sHolds == e) sHolds = 0; shoved(x, z, 182); }
}

static NOINLINE void heaveho(struct Enemy *e, u8 turn, s16 dx, s16 dy, s16 dz) { /* 0 winds up, 1 runs, slower and slower, 2 throws him */
    struct MarioState *m = gMarioState;
    s16 by = 256, d = turn_to(-dz, -dx) - e->yaw;
    e->timer++;
    if (e->state == 0) { e->speed = 0; if (e->timer > 118) foe_to(e, 1); return; }
    if (e->state == 2) { e->speed = 0; if (e->timer > 30) foe_to(e, 0); return; }
    if (e->timer > 150) { by = (302 - e->timer) * 5 / 3; if (by < 26) { foe_to(e, 0); return; } }
    e->speed = 10 * by;
    foe_turn(e, home_or_him(e, 1000, dx, dz), 4 * by);
    sound_at(SND_HEAVEHO_MOVE, dx, dz);
    enemy_walk(e, turn);
    if (!touches(dx, dy, dz, 157, 100)) return;
    if (mag(d) > 0x2AAA || m->invincTimer || (m->action & (ACT_FLAG_INVULNERABLE | ACT_FLAG_INTANGIBLE))) { shoved(e->x >> 16, e->z >> 16, 152); return; }
    sound_on(SND_HEAVEHO, 230); sound_on(SND_OOOF, 230);        /* over its back */
    mario_drop_held_object(m);
    use(e->row, e->x >> 16, e->y >> 16, e->z >> 16, e->yaw); m->interactObj = &sUsed;
    m->faceAngle[1] = e->yaw; m->forwardVel = -45.0f; m->vel[1] = 95.0f;
    set_mario_action(m, ACT_THROWN_FORWARD, 0);
    m->forwardVel = -45.0f; m->vel[1] = 95.0f; m->invincTimer = 30;
    foe_to(e, 2);
}

/* 0 in the snow, 1 comes up, 2 turns, 3 throws, 4 goes down, 5 falls over: he ran round it; size 1: it jumps to and fro */
/* 0 makes a snowball, 1 in the snow, 2 comes up, 3 turns with him, 4 throws, 5 goes down, 6 falls over: he ran round it, 7 jumps to and fro (size 1). jump: how high it is out of the ground,
   falls: how fast it rises; r: its timer; run: how far it leans, 65536 is once round, walk: that's speed; r2: how far from home it jumps */
static NOINLINE void blizzard(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    const struct Placed *p = &sRows[e->row];
    u16 him = turn_to(-dz, -dx);
    s16 far = dist3(dx, dy, dz), d;
    u8 down = !e->vy && (s16) (e->y >> 16) <= e->floor;
    e->timer++;
    switch (e->state) {
        case 0: if (e->timer > 14) foe_to(e, e->jump < 0 ? 1 : 3); break;
        case 1: if (far < 1000) { foe_to(e, 2); sound_at(SND_SNOW_SAND2, dx, dz); e->yaw = him; e->falls = 42; e->r = 0; snows(8, e->x >> 16, e->floor, e->z >> 16, 17, 25, 200); } break;
        case 2:
            if (e->r) { e->r--; break; }
            if ((e->jump += e->falls) > 24) { e->y += (s32) (e->jump - 24) << 16; e->jump = 24; e->vy = e->falls * 256; foe_to(e, 3); snows(8, e->x >> 16, e->floor, e->z >> 16, 22, 20, 200); }
            else if ((e->falls -= 10) < 0) { e->falls = 47; e->r = 5; }
            break;
        case 3:
            if (!down) break;
            foe_turn(e, him, 0x600);
            d = him - e->yaw;
            if (d) { e->walk += d < 0 ? -8 : 8; e->run += e->walk; }
            else if (e->run) { d = e->run; slow_to(&e->walk, d < 0 ? 1000 : -1000, 80); e->run += e->walk; if ((d ^ e->run) < 0) e->run = e->walk = 0; }
            if (e->run) { if (mag(e->run) > 0x3000) foe_to(e, 6); }
            else if (far > 1500) { foe_to(e, 5); e->walk = 300; }
            else if (e->timer > 60 && mag((s16) (him - e->yaw)) < 0x800) foe_to(e, 4);
            break;
        case 4:
            if (e->timer == 7) {
                u16 side = e->yaw - 0x4000;
                sound_at(SND_SCUTTLEBUG_ALERT, dx, dz); d = far > 800 ? 800 : far;
                shot(L_SNOW, (s16) (e->x >> 16) + q15(70, sine(side)), (s16) (e->y >> 16) + 140, (s16) (e->z >> 16) + q15(70, cosine(side)), e->yaw + 4000 - d * 4, 40, d * 3 / 40 - 20, 0);
            }
            if (e->timer > 21) foe_to(e, 0);
            break;
        case 5: e->run += e->walk; e->walk += e->run < 0 ? 150 : -150; e->jump -= 4; if (e->jump <= -200) { e->jump = -200; e->run = e->walk = 0; foe_to(e, 0); } break;
        case 6:
            if (mag(e->run) < 0x4000 && e->walk) { e->walk += e->run < 0 ? -40 : 40; d = e->run; if (mag(e->walk) > 0x4000 - mag(d)) e->run = d < 0 ? -0x4000 : 0x4000; else e->run += e->walk; }
            else if (e->walk) { e->walk = 0; e->run = e->run < 0 ? -0x4000 : 0x4000; sound_at(SND_SNOW_SAND1, dx, dz);
                if (sAway[0] & 8 && p->param == 2) hat_new(e->x >> 16, (s16) (e->y >> 16) + 105, e->z >> 16, e->yaw + (e->run < 0 ? 0x4000 : 0xC000), 10 * 256); }
            if (e->timer < 30) break;
            if (e->timer == 30) sound_at(SND_SHRINKS, dx, dz);
            if (e->scale) { e->scale -= 8; if (e->scale <= 0) { e->scale = 0; if (!e->wall) coins_fly(3, e->x >> 16, e->y >> 16, e->z >> 16); e->wall = 1; } }
            else if (far > 1000) { foe_to(e, 0); e->scale = 256; e->jump = -200; e->run = e->walk = 0; }
            break;
        case 7:
            if (e->r) {
                foe_turn(e, e->target, 3400);
                if (!--e->r) {
                    sound_at(SND_BLIZZARD, dx, dz);
                    if (e->r2 > 700) { e->target += 0x8000; e->vy = 25 * 256; e->r = 30; e->r2 = 0; } else { e->speed = 10 * 256; e->vy = 50 * 256; }
                    e->y += 0x10000;
                }
            } else if (down) { sound_at(SND_SNOW_SAND1, dx, dz); e->r2 = e->r2 ? dist3((s16) (e->x >> 16) - p->x, 0, (s16) (e->z >> 16) - p->z) : 700; e->speed = 0; e->r = 15; }
            break;
    }
    if (e->vy || (s16) (e->y >> 16) > e->floor) {
        foe_flies(e); e->vy -= 3 * 256;
        if (e->vy < 0 && (s16) (e->y >> 16) <= e->floor) { e->y = (s32) e->floor << 16; e->vy = 0; }
    }
}

static struct { s16 x, y, z; u8 n; } sMoles FAR;     /* where the last one was hit, how many in a row */
/* 0 looks for a hole, 1 comes up, 2 takes a stone, 3 looks round, 4 throws, 5 jumps into its hole, 6 is gone in it, 7 jumped out. walk: 1 + its hole, run: 1 + the last one; size 0: it has no stones */
static void earth(struct Enemy *e, u8 up) { bits(B_PIECE, 3, e->x >> 16, e->floor, e->z >> 16, 6, up + 7, 15, 50); }       /* monty_mole_spawn_dirt_particles */
static NOINLINE void mole(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    s16 up = (s16) (e->y >> 16) - e->floor, far;
    e->timer++;
    if (e->state == 0) {
        u16 i, n = 0;
        s16 best = -1, min = e->size ? 200 : gMarioState->forwardVel < 8.0f ? 100 : 500;
        u8 k;
        for (i = 0; i < sCount; i++) if (sRows[i].kind == MOLEHOLE && !(i + 1 == e->run && e->timer < 30) && within(sRows[i].x - mx, sRows[i].y - my, sRows[i].z - mz, 1500) && !within(sRows[i].x - mx, sRows[i].y - my, sRows[i].z - mz, min)) {
            for (k = 0; k < ENEMIES; k++) if (sEnemies[k].on && sEnemies[k].kind == MOLE && sEnemies[k].state && sEnemies[k].walk == i + 1) break;
            if (k == ENEMIES && chance() % ++n == 0) best = i;
        }
        if (best < 0) return;
        e->x = (s32) sRows[best].x << 16; e->y = (s32) (e->floor = sRows[best].y) << 16; e->z = (s32) sRows[best].z << 16; e->walk = best + 1;
        dx = sRows[best].x - mx; dy = e->floor - my; dz = sRows[best].z - mz;
        e->yaw = turn_to(-dz, -dx); sound_at(SND_MOLE, dx, dz);
        if (min > 100 || !within(dx, dy, dz, 500) || (chance() & 1)) { foe_to(e, 1); e->vy = 3 * 256; } else { foe_to(e, 7); e->vy = 50 * 256; }
        earth(e, min > 100 ? 10 : 20);
        return;
    }
    e->y += (s32) e->vy << 8;
    switch (e->state) {
        case 1: if (up >= 47) { e->y = (s32) (e->floor + 50) << 16; e->vy = 0; if (e->timer > 23) foe_to(e, 2); } break;
        case 2: if (e->timer > 9) foe_to(e, e->size && mag((s16) (turn_to(-dz, -dx) - e->yaw)) < 0x4000 ? 4 : 3); break;
        case 3: if (e->timer > 79 || (within(dx, dy, dz, 1000) && mag((s16) (turn_to(-dz, -dx) - e->yaw)) < 0x4000)) { foe_to(e, 5); e->vy = 40 * 256; } break;
        case 4:
            if (e->timer == 11) {
                far = dist3(dx, dy, dz); if (far > 600) far = 600;
                sound_at(SND_GRUNT, dx, dz);
                shot(L_ROCK, (s16) (e->x >> 16) + q15(80, sine(e->yaw - 0x4000)), e->floor + 30, (s16) (e->z >> 16) + q15(80, cosine(e->yaw - 0x4000)), e->yaw + 500 - far / 10, 40, far * 2 / 25 + 8, 0);
            }
            if (e->timer > 18) foe_to(e, 3);
            break;
        case 5: e->vy -= 6 * 256; if (e->vy < 0 && up < 120) { foe_to(e, 6); earth(e, 15); } break;
        case 6: slow_to(&e->vy, -4 * 256, 128); if (up <= 0) { foe_to(e, 0); e->vy = 0; e->run = e->walk; e->walk = 0; } break;
        case 7: e->vy -= 4 * 256; if (e->vy < 0 && up < 50) { e->y = (s32) (e->floor + 50) << 16; e->vy = 0; foe_to(e, 3); } break;
    }
}
static void mole_hit(struct Enemy *e) { /* eight, each near the one before: a mushroom */
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16;
    if (sMoles.n) { if (!within(x - sMoles.x, y - sMoles.y, z - sMoles.z, 1500)) sMoles.n = 0; else if (sMoles.n == 7) { jingle(SND_JINGLE_PUZZLE); mushroom(2, x, y, z, e->yaw, 0, 0); } }
    sMoles.n++; sMoles.x = x; sMoles.y = y; sMoles.z = z;
    puff(x, y, z); foe_to(e, 0); e->vy = 0; e->run = e->walk; e->walk = 0;
}

/* 0 looks round, 1 has seen him; he runs round it until it is dizzy: run, walk; 5 dies. size 1: the large one, it has a star */
static NOINLINE void mri(struct Enemy *e, s16 dx, s16 dz, s16 far) {
    u16 him = turn_to(-dz, -dx), was = e->yaw;
    s16 d;
    e->timer++;
    if (e->state == 5) {
        e->yaw += 0x1000;
        if (e->timer > 64) e->scale -= e->size ? 16 : 8;
        if (e->timer < 96) return;
        if (e->size) { show(sRows[e->row].b, 1); sound_on(SND_STAR_APPEARS, 255); jingle(SND_JINGLE_APPEARS); } else drop(L_BLUE, e->x >> 16, e->y >> 16, e->z >> 16, 0, 0);
        sound_at(SND_DYING_ENEMY, dx, dz);
        foe_dies(e); e->on = 0;
        return;
    }
    if (e->state == 0) {
        e->yaw += 256;
        if (far < 700 && mag((s16) (him - e->yaw)) < 1024) { foe_to(e, 1); e->run = e->walk = 0; e->target = 0; }
        return;
    }
    foe_turn(e, him, 0x800);
    d = (s16) (e->yaw - was) >> 3;                                /* 65536 is once round */
    if (!d || (d ^ e->walk) < 0) { e->run = 0; e->timer = 0; }
    if ((s16) was < 0 && (s16) e->yaw >= 0 && d > 0) sound_at(SND_MRI_SPINNING, dx, dz);
    e->walk = d; e->run += mag(d);
    if (e->run >= 8192) { foe_to(e, 5); sound_at(SND_MRI_DIES, dx, dz); return; }
    if (e->timer > 120) { e->run = 0; e->timer = 0; }
    if (e->run < 625) { if (++e->target > 75) { e->target = 0; sound_at(SND_MRI_SHOOT, dx, dz); shoot(e, 20); } } else e->target = 0;
    if (far > 800) foe_to(e, 0);
}

static NOINLINE void swoop(struct Enemy *e, u8 turn, s16 dx, s16 dy, s16 dz) { /* 0 hangs, 1 drops and turns over, 2 flies at him */
    const struct Placed *p = &sRows[e->row];
    u16 him = turn_to(-dz, -dx);
    e->timer++;
    if (e->state == 0) {
        slow_to(&e->scale, 256, 13);
        if (e->scale == 256 && within(dx, dy, dz, 1500) && foe_turn(e, him, 800)) { foe_to(e, 1); e->vy = -12 * 256; sound_at(SND_SWOOP, dx, dz); }
        return;
    }
    if (!(e->timer & 3)) sound_at(SND_SWOOP_DIVES, dx, dz);
    if (e->state == 1) { if (e->timer > 13) { foe_to(e, 2); e->speed = 10 * 256; e->vy = -10 * 256; } }
    else if (!within(dx, dy, dz, 2000) && !within(mx - p->x, my - p->y, mz - p->z, 2000)) { /* home */
        foe_to(e, 0); e->scale = 0; e->speed = e->vy = 0;
        e->x = (s32) p->x << 16; e->y = (s32) p->y << 16; e->z = (s32) p->z << 16;
        return;
    } else {
        if (e->wall) e->wall--;
        else if (e->vy) { e->target = him; if (dy < 200) { slow_to(&e->vy, 0, 128); if (!e->vy) e->speed = 20 * 256; } else slow_to(&e->vy, -10 * 256, 128); }
        if (turn & 1) {
            struct WallCollisionData c;
            RAW(c.x) = e->x; RAW(c.y) = e->y; RAW(c.z) = e->z; c.offsetY = 0.0f; c.radius = 50.0f;
            if (find_wall_collisions(&c)) { e->x = RAW(c.x); e->z = RAW(c.z); if (!e->vy && !e->wall && into(&c, e->yaw)) { e->target = off_wall(c.walls[0], e->yaw); e->wall = 30; } }
        }
        foe_turn(e, e->target + q15(3000, cosine(sTime * 4000)), 1200);
    }
    foe_flies(e);
}

static NOINLINE void pokey(struct Enemy *e, u8 turn, s16 dx, s16 dz, s16 far) { /* wall: how many parts, the head among them; 1: the head was hit */
    s16 y = e->y >> 16, x = e->x >> 16, z = e->z >> 16, dy;
    u8 i, hit;
    if (!e->wall) e->wall = 5;
    e->timer++;
    if (e->state == 1) { if (e->timer > 4) { e->timer = 0; if (!--e->wall) { sGone[e->row >> 3] |= 1 << (e->row & 7); e->on = 0; } } return; }
    e->speed = 5 * 256;
    if (e->wall < 5) { if (e->timer > 100) { e->timer = 0; e->wall++; } } else e->timer = 0;
    if (turn & 1) {
        s16 d = far < 200 ? 0x4000 : far > 1800 ? 0 : 0x4000 - (far - 200) * 10;
        u16 to = turn_to(-dz, -dx);
        e->target = home_or_him(e, 1000, dx, dz);
        if (e->target == to) e->target += (s16) (to - e->yaw) > 0 ? -d : d;
    }
    foe_turn(e, e->target, 0x200);
    if (!enemy_walk(e, turn)) e->yaw += 0x4000;
    if (far > 200) return;
    for (i = 0; i < e->wall; i++) { /* from the head on */
        dy = y + 120 * (e->wall - 1 - i) - my;
        if (!touches(dx, dy - 30, dz, 157, 60)) continue;
        hit = attack(dx, dy + my, dz);
        if (hit) {
            if (hit == 2 || hit == 3) { RAW(gMarioState->pos[1]) = (s32) (dy + my + 60) << 16; gMarioState->vel[1] = 30.0f; gMarioState->flags &= ~MARIO_UNKNOWN_08; sound_on(SND_BOUNCE, 220); }
            sound_on(SND_DYING_ENEMY, 230);
            if (i == 0) { e->state = 1; e->timer = -20; drop(L_BLUE, x, y, z, 0, 0); } else { e->wall--; e->timer = 0; }
            return;
        }
        if (touches(dx, dy, dz, 97, 60)) { hurt(x, dy + my, z, 2); return; }
    }
}

static struct Enemy *foe_new(u8 kind, s16 x, s16 y, s16 z, u16 yaw) { /* one without a row */
    u8 i;
    struct Enemy *e;
    i = room_for(300);
    if (i < ENEMIES) {
        e = &sEnemies[i];
        static struct Placed p;
        p.kind = kind; p.param = 0; p.x = x; p.y = y; p.z = z; p.yaw = yaw;
        e->on = 1; e->row = 255; e->kind = kind; e->state = e->size = e->wall = 0; e->timer = e->speed = e->vy = 0; e->yaw = e->target = yaw;
        e->x = (s32) x << 16; e->y = (s32) y << 16; e->z = (s32) z << 16; e->floor = y;
        foe_start(e, &p);
        sFoes = 1;
        return e;
    }
    return 0;
}

static NOINLINE void lakitu(struct Enemy *e, s16 dx, s16 dy, s16 dz, s16 far) { /* 300 above him; timer: until the next Spiny; at most three */
    s16 fast = WHOLE(gMarioState->forwardVel), n = 0;
    u8 i;
    fast += fast >> 2; if (fast < 8) fast = 8;
    { s16 v = (far > 500 ? 500 : far) / 25; if (v > fast) fast = v; if (fast > 40) fast = 40; }
    e->speed = fast << 8; sound_at(SND_LAKITU_FLY, dx, dz);
    slow_to(&e->vy, dy < 300 ? 4 * 256 : -4 * 256, 102);
    foe_turn(e, home_or_him(e, 2000, dx, dz), 0x400);
    foe_flies(e);
    if (e->timer) { e->timer--; return; }
    for (i = 0; i < ENEMIES; i++) if (sEnemies[i].on && sEnemies[i].kind == SPINY) n++;
    if (n < 3 && far < 500) {
        struct Enemy *s = foe_new(SPINY, e->x >> 16, (s16) (e->y >> 16) + 35, e->z >> 16, turn_to(-dz, -dx));
        if (s) { s->speed = 10 * 256; s->vy = 30 * 256; s->state = 1; sound_at(SND_LAKITU, dx, dz); }
        e->timer = 130 + (chance() & 63);
    }
}

static NOINLINE void spiny(struct Enemy *e, u8 turn) { /* 1 falls, 0 walks */
    if (e->state == 1) {
        struct Surface *s;
        f32 h;
        e->vy -= 1024; if (e->vy < -75 * 256) e->vy = -75 * 256;
        foe_flies(e);
        h = find_floor(e->x >> 16, (s16) (e->y >> 16) + 100, e->z >> 16, &s);
        if (!s || ++e->timer > 200) { e->on = 0; return; }
        if ((s16) (e->y >> 16) <= WHOLE(h)) { e->floor = WHOLE(h); e->y = (s32) e->floor << 16; e->vy = 0; foe_to(e, 0); sound_at(SND_SPINY_UNK59, (e->x >> 16) - mx, (e->z >> 16) - mz); }
        return;
    }
    e->speed = 256; foe_turn(e, e->target, 0x80);
    if (!(++e->timer & 127)) e->target += chance() & 1 ? 0x2000 : -0x2000;
    if (!enemy_walk(e, turn)) e->target = e->yaw + 0x8000;
}

static u16 row_angle(u8 row) { return row * 0x2F00; }
/* a bowling ball. size 0: it comes from a place, along the row's path (b), again and again; 9: it rolls to and fro where it is */
static NOINLINE void ball(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    const struct Placed *p = &sRows[e->row];
    const s16 *q;
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, tx, tz;
    struct Surface *s;
    if (e->state == 0) { /* waits for its turn */
        e->x = (s32) p->x << 16; e->y = (s32) p->y << 16; e->z = (s32) p->z << 16;
        if (e->size == 9) { foe_to(e, 1); return; }
        if (++e->timer < 60 || (mag(p->x - mx) < 800 && mag(p->z - mz) < 800) || p->y < my) return;
        foe_to(e, 1); e->wall = 0; e->speed = p->a * 256; e->vy = 0;
        return;
    }
    if (e->size == 9) { /* in the pit: run, walk are its speeds, 256 is 1 */
        f32 fx, fy, fz, h;
        e->x += (s32) e->run * 256; e->z += (s32) e->walk * 256;
        gLevelOnly = 1; h = find_floor(e->x >> 16, y + 150, e->z >> 16, &s); gLevelOnly = 0;
        if (!s) { e->state = 0; e->run = e->walk = 0; return; }
        e->floor = WHOLE(h);
        if (y > e->floor + 20) { e->vy -= 12 * 256; e->y += (s32) e->vy << 8; if ((s16) (e->y >> 16) < e->floor) e->y = (s32) e->floor << 16; }
        else {
            s16 nx = s->normal.x * 1024.0f, nz = s->normal.z * 1024.0f;
            e->vy = 0; e->y = (s32) e->floor << 16;
            e->run += nx * 3; e->walk += nz * 3;
            sound_at(SND_BALL_ROLLS, dx, dz);
            if (!nx && !nz) { u16 a = turn_to(e->walk, e->run); if (!e->run && !e->walk) a = p->yaw + row_angle(e->row); e->run = q15(28 * 256, sine(a)); e->walk = q15(28 * 256, cosine(a)); }
            if (e->run > 70 * 256) e->run = 70 * 256; if (e->run < -70 * 256) e->run = -70 * 256;
            if (e->walk > 70 * 256) e->walk = 70 * 256; if (e->walk < -70 * 256) e->walk = -70 * 256;
        }
        RAW(fx) = e->x; RAW(fy) = e->y; RAW(fz) = e->z;
        if (sTime & 1 && f32_find_wall_collision(&fx, &fy, &fz, 60.0f, 100.0f)) { s16 px = WHOLE(fx) - (s16) (e->x >> 16), pz = WHOLE(fz) - (s16) (e->z >> 16); if (mag(px) > mag(pz)) e->run = -e->run; else e->walk = -e->walk; e->x = RAW(fx); e->z = RAW(fz); }
        if (touches(dx, dy, dz, 137, 150)) hurt(x, y, z, 2);
        return;
    }
    q = (const s16 *) (sBase + ((const u16 *) (sBase + sThings->at_paths))[p->b]) + 1;       /* points; before them: how many */
    tx = q[3 * e->wall] - x; tz = q[3 * e->wall + 2] - z;
    if (mag(tx) < 120 && mag(tz) < 120) { if (++e->wall >= q[-1]) { if (e->size == 9) e->wall = 0; else { foe_to(e, 0); return; } } }
    foe_turn(e, turn_to(tz, tx), 0x400);
    e->x += (s32) q15(e->speed, sine(e->yaw)) * 256; e->z += (s32) q15(e->speed, cosine(e->yaw)) * 256;
    if ((sTime & 1) || e->vy < 0) { f32 h; gLevelOnly = 1; h = find_floor(e->x >> 16, y + 100, e->z >> 16, &s); gLevelOnly = 0; if (s) e->floor = WHOLE(h); }
    if (y > e->floor + 20) { e->vy -= 1408; e->y += (s32) e->vy << 8; if ((s16) (e->y >> 16) < e->floor) { e->y = (s32) e->floor << 16; e->vy = e->vy < -30 * 256 ? 10 * 256 : 0; sound_at(SND_KING_STEP, dx, dz); } }
    else { slow_to(&e->speed, y - e->floor > 2 ? 70 * 256 : p->a * 256, y - e->floor > 2 ? 256 : 32); e->y = (s32) e->floor << 16; }
    if (touches(dx, dy, dz, e->size == 4 ? 67 : 137, e->size == 4 ? 45 : 150)) hurt(x, y, z, 2);
}

static NOINLINE void bomb_bursts(struct Enemy *e) { bits(B_BURST, 5, e->x >> 16, (e->y >> 16) + 25, e->z >> 16, 20 + (wild() & 63), 15, 10, 512); gShake = 4; foe_to(e, 0); e->scale = 0; }
static NOINLINE void bomber(struct Enemy *e, s16 far, s16 dx, s16 dy, s16 dz) { /* a water bomb falls before him, bounces twice. size: how far, / 50 */
    if (e->state == 0) {
        struct Surface *s;
        const struct Placed *p = &sRows[e->row];
        s16 r = 50 * e->size + 200, d = 100 + 28 * WHOLE(gMarioState->forwardVel);
        e->scale = 0;
        if (mag(mx - p->x) > r || mag(mz - p->z) > r || my - p->y > 1000) return;
        if (e->timer) { e->timer--; return; }
        if (d > 1000) d = 1000;
        e->x = (s32) (mx + q15(d, sine(gMarioState->faceAngle[1]))) << 16; e->z = (s32) (mz + q15(d, cosine(gMarioState->faceAngle[1]))) << 16;
        e->floor = WHOLE(*(f32 []) { find_floor(e->x >> 16, my + 500, e->z >> 16, &s) });
        if (!s) return;
        e->y = (s32) (p->y + 2000) << 16; e->vy = -40 * 256; e->scale = 256; e->speed = 0; e->wall = 0; e->h = 0; e->run = 0; sound_at(SND_SOMETHING_LANDING, dx, dz);
        foe_to(e, 1);
        return;
    }
    e->vy -= 1024; if (e->vy < -75 * 256) e->vy = -75 * 256;
    foe_flies(e);
    if (e->vy < 0 && (s16) (e->y >> 16) <= e->floor) { /* water_bomb_act_drop. run: how far it is stretched, 1000 is 1; walk: ten times how fast; h: it lies there */
        e->y = (s32) e->floor << 16; e->vy = 0;
        if (!e->h) {
            e->h = 1; e->wall++; e->yaw = turn_to(-dz, -dx); e->speed = 10 * 256; e->walk = -400; gShake = 4;
            sound_at(e->wall < 3 ? SND_WATER_BOMB : SND_DIVING_IN_WATER, dx, dz);
        }
        e->walk += 150 - e->wall * 28; e->run += e->walk;
        if (e->run < -800) { bomb_bursts(e); e->timer = chance() & 31; return; }
        if (e->run > 100) e->vy = e->walk * 46;
    } else { e->h = 0; slow_to(&e->run, 0, 8); }
    if (touches(dx, dy, dz, 117, 50)) { hurt(e->x >> 16, e->y >> 16, e->z >> 16, 1); sound_at(SND_DIVING_IN_WATER, dx, dz); bomb_bursts(e); e->timer = 50; }
}

/* flames from a wall: 60 steps, then 74 nothing. size: 2 slower, 3 downwards, 4 straight up. walk, run: from where to where it burns */
static NOINLINE void jet_burns(s16 dx, s16 dy, s16 dz, u16 yaw, s16 run, u8 kind) { /* from it to him. A flame: 50 to all sides, 25 down */
    s16 s, c, along;
    if (kind == 4) { if (mag(dx) < 80 && mag(dz) < 80 && dy > -185 && dy < run) burn(); return; }
    s = sine(yaw); c = cosine(yaw);
    along = q15(dx, s) + q15(dz, c);
    if (along < -87 || along > run + 87) return;
    if (kind == 3) { s16 down = mul_q15(along, 9657); dy += down < 300 ? down : 300; }
    if (mag(q15(dx, c) - q15(dz, s)) < 87 && dy > (kind == 3 ? -310 : -185) && dy < (kind == 3 ? 50 : 0)) burn();
}
static NOINLINE void thrower(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    s16 v = e->size == 2 ? 50 : 95;
    e->timer++;
    if (e->state == 0) { if (e->timer > 60) foe_to(e, 1); return; }
    e->run = (e->timer < 15 ? e->timer : e->timer < 60 ? 15 : 75 - e->timer) * v;      /* its end comes back */
    if (e->size == 3) e->run = e->run * 3 / 4;
    if (e->timer > 74) { foe_to(e, 0); return; }
    if (!(e->timer & 7)) sound_at(SND_BLOW_FIRE, dx, dz);
    jet_burns(-dx, -dy, -dz, e->yaw, e->run, e->size);
}

static NOINLINE void fireball(struct Enemy *e, u8 turn, s16 dx, s16 dy, s16 dz) { /* out of the lava, then in jumps */
    const struct Placed *p = &sRows[e->row];
    e->timer++;
    if (e->state == 0) {
        if (e->timer < e->run) return;
        e->x = (s32) p->x << 16; e->y = (s32) p->y << 16; e->z = (s32) p->z << 16;
        foe_to(e, 1); e->vy = 30 * 256; e->speed = 0; e->floor = p->y; e->yaw = p->yaw;
        return;
    }
    e->vy -= 1024;
    foe_flies(e);
    if (turn & 2 && e->speed) { struct Surface *s; f32 h = find_floor(e->x >> 16, (s16) (e->y >> 16) + 80, e->z >> 16, &s); if (!s) { foe_to(e, 0); return; } e->floor = WHOLE(h); }
    if (e->vy < 0 && (s16) (e->y >> 16) <= e->floor) {
        e->y = (s32) e->floor << 16;
        if (e->timer > 100) { foe_to(e, 0); e->run = 100 + (chance() & 63); return; }
        e->vy = 50 * 256; e->speed = 30 * 256; sound_at(SND_BLOW_FIRE, dx, dz);
    }
    if (touches(dx, dy - 25, dz, 87, 25)) burn();
}

/* 0 away, or shrinks, 1 grows and spits. size 1: large. run: it was hit, turns so long before it shrinks, walk: how fast; wall: one of the two that may be there; h: it is dead */
static NOINLINE void fireplant(struct Enemy *e, s16 dx, s16 dy, s16 dz) {
    s16 full = e->size ? 512 : 128, x = e->x >> 16, y = e->y >> 16, z = e->z >> 16;
    u8 i, n = 0;
    e->timer++;
    if (e->state == 0) {
        if (e->run) { e->yaw += e->walk; slow_to(&e->walk, 0, 200); if (!--e->run) sound_at(SND_SHRINKS, dx, dz); return; }
        if (e->scale) { slow_to(&e->scale, 0, full / 25); return; }
        if (e->wall) {
            e->wall = 0;
            if (!e->h) return;
            puff(x, y, z); sound_at(SND_DYING_ENEMY, dx, dz); coins_fly(2, x, y, z); e->on = 0; sGone[e->row >> 3] |= 1 << (e->row & 7);
            if (++sPlants == 5) { show(sRows[e->row].b, 1); sound_on(SND_STAR_APPEARS, 255); jingle(SND_JINGLE_APPEARS); }
            return;
        }
        if (e->timer < 100 || within(dx, dy, dz, 100) || !within(dx, dy, dz, 800)) return;
        for (i = 0; i < ENEMIES; i++) if (sEnemies[i].on && sEnemies[i].kind == FIREPLANT && sEnemies[i].wall) n++;
        if (n > 1) return;
        foe_to(e, 1); e->wall = 1; e->h = 0; e->yaw = turn_to(-dz, -dx); sound_at(SND_PLANT, dx, dz);
        return;
    }
    slow_to(&e->scale, full, full / 25);
    if (e->scale == full) {
        if (e->timer > 80) { sound_at(SND_PIRANHA_PLANT_SHRINK, dx, dz); foe_to(e, 0); return; }
        if (e->timer < 50) foe_turn(e, turn_to(-dz, -dx), 0x400);
        else if (e->timer == 56) { sound_at(SND_FLAME_BLOWN, dx, dz); spit(e, full * 15 >> 7, full * 35 >> 6, full * 91 >> 8, -8); }
    }
    if (e->scale < full / 2 || !touches(dx, dy, dz, e->size ? 197 : 77, e->size ? 320 : 80)) return;
    i = attack(dx, y, dz);
    if (!i || i == 5) { if (touches(dx, dy, dz, e->size ? 137 : 62, e->size ? 300 : 75)) hurt(x, y, z, 2); return; }
    if (i == 2) { bounced(y + (e->size ? 320 : 80), 30); sound_on(SND_BOUNCE, 220); }
    foe_to(e, 0);
    if (e->size) { e->h = 1; e->run = 80; e->walk = 8000; return; }
    sound_on(SND_DYING_ENEMY, 230); puff(x, y, z); coins_fly(1, x, y, z);
    e->on = 0; sGone[e->row >> 3] |= 1 << (e->row & 7);
}

/* a small box to be carried. size 1: it jumps about. 4 thrown, 9 carried; it breaks at a wall, or where it lands when it is the other */
static NOINLINE void crate(struct Enemy *e, u8 turn, s16 dx, s16 dy, s16 dz) {
    struct MarioState *m = gMarioState;
    u8 broke = 0;
    if (sHolds == e && sCarried && e->state != 4) e->state = 9;
    e->timer++;
    if (e->state == 9) {
        if (sCarried == 2 && m->heldObj) { e->x = (s32) (mx + q15(50, sine(m->faceAngle[1]))) << 16; e->z = (s32) (mz + q15(50, cosine(m->faceAngle[1]))) << 16; e->y = (s32) (my + 60) << 16; e->yaw = m->faceAngle[1]; }
        else if (m->action != ACT_PICKING_UP && m->action != ACT_DIVE && m->action != ACT_DIVE_SLIDE && m->action != ACT_DIVE_PICKING_UP) { sHolds = 0; sCarried = 0; foe_to(e, 0); }
        return;
    }
    if (e->state == 4) {
        struct Surface *s;
        f32 fx, fy, fz, h;
        s16 y;
        e->vy -= 1024; foe_flies(e);
        RAW(fx) = e->x; RAW(fy) = e->y; RAW(fz) = e->z;
        if (e->speed && f32_find_wall_collision(&fx, &fy, &fz, 30.0f, 50.0f)) broke = 1;
        y = e->y >> 16;
        h = find_floor(e->x >> 16, y + 80, e->z >> 16, &s);
        if (!s) { e->on = 0; return; }
        e->floor = WHOLE(h);
        if (y <= e->floor) { if (e->vy < -1024) sound_at(SND_BOX_LANDING_2, dx, dz); e->y = (s32) e->floor << 16; e->vy = 0; if (e->size) broke = 1; slow_to(&e->speed, 0, 200); if (e->speed > 20 * 256) { sound_at(SND_SLIDING, dx, dz); if (e->timer & 1) smoke((e->x >> 16) + about(80), y, (e->z >> 16) + about(80), 256); } if (!e->speed) foe_to(e, 0); }
        if (e->timer > 150) foe_to(e, 0);
    } else if (e->size) { /* jumps now and then */
        if (e->vy || (s16) (e->y >> 16) > e->floor) { e->vy -= 1024; e->y += (s32) e->vy << 8; if ((s16) (e->y >> 16) <= e->floor) { e->y = (s32) e->floor << 16; e->vy = 0; e->timer = 0; } }
        else if (e->timer > 45) { e->vy = 17 * 256; e->timer = 0; }
    }
    if (!broke && touches(dx, dy, dz, e->size ? 112 : 97, e->size ? 125 : 100)) { u8 hit = struck(dx, dy + my, dz); if (hit == 3 || hit == 4) broke = 1; }
    if (broke) {
        sound_on(SND_BREAK_BOX, 230);
        puff(e->x >> 16, e->y >> 16, e->z >> 16);
        breaks_small(e->x >> 16, e->y >> 16, e->z >> 16);
        coins_fly(e->size ? 5 : 3, e->x >> 16, e->y >> 16, e->z >> 16);
        sGone[e->row >> 3] |= 1 << (e->row & 7); e->on = 0;
        if (sHolds == e) sHolds = 0;
        return;
    }
    to_hold(e, e->size ? 75 : 60, e->size ? 125 : 100);
}

/* the large fish. 0 swims about, 1 after him. run: it is about to bite, 30 to 0; walk: the water; jump: how steeply it swims, down is more, h: how steeply it wants to; falls, r: how fast it turns down, round;
   r2: so long it goes on; wall: it turns from a wall; h2: it is out of the water; speed: along the way it swims */
static NOINLINE void bubba(struct Enemy *e, u8 turn, s16 dx, s16 dy, s16 dz) {
    struct MarioState *m = gMarioState;
    const struct Placed *p = &sRows[e->row];
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, hx = p->x - x, hy = p->y - y, hz = p->z - z, limit = e->state ? 2500 : 2000, far = dist3(dx, dy, dz), d;
    u16 him = turn_to(-dz, -dx), steep = turn_to(dist3(dx, 0, dz), dy - 120), pitch;
    u8 facing = mag((s16) (him - e->yaw)) < 0x1000 && mag((s16) (steep + 0x800 - e->jump)) < 0x2000;
    if (dist3(hx, hy, hz) > limit) { him = turn_to(hz, hx); far = 25000; } else if (dist3(p->x - mx, p->y - my, p->z - mz) > limit) far = 20000;        /* treat_far_home_as_mario */
    if (!e->timer && !e->state && !e->walk) turn = 3;
    e->timer++;
    if (e->state == 0) {
        e->run = 0;
        e->h = turn_to(dist3(hx, 0, hz), -hy);
        slow_to(&e->speed, 5 * 256, 128);
        if (e->wall) { if (mag((s16) (e->yaw - e->target)) < 800) e->wall = 0; }
        else {
            if (far == 25000) { e->target = him; e->r2 = 20 + chance() % 30; }
            if (e->timer > 30 && far < 2000) foe_to(e, 1);
            else if (e->r2) e->r2--;
            else { e->target = away(e->yaw, 0x2000); e->r2 = 100 + chance() % 100; }
        }
    } else if (far > 2500) foe_to(e, 0);
    else if (e->run) {
        if (--e->run == 0) { sound_at(SND_BUBBA, dx, dz); foe_to(e, 0); }
        else if (e->run == 20) { d = 10000 - 20 * (e->walk - y); e->h -= d; e->jump = e->h; e->speed = 40 * 256; }
        else if (e->run > 20) { e->target = him; e->h = steep; foe_turn(e, him, 400); d = e->h - e->jump; e->jump += d > 400 ? 400 : d < -400 ? -400 : d; }
    } else {
        e->target = him;
        if (mag((s16) (m->faceAngle[1] - him)) < 0x3000) { u16 by = 0x4000 - (u16) turn_to(800, far - 800); e->target += (s16) (e->yaw - him) < 0 ? -by : by; }        /* he sees it: it goes round him */
        e->h = steep;
        if (far < 500 && mag((s16) (him - e->yaw)) < 3000 && mag((s16) (e->h - e->jump)) < 3000) { e->run = 30; e->speed = 0; } else slow_to(&e->speed, 20 * 256, 128);
    }
    if (turn & 1) {
        struct WallCollisionData c;
        f32 h, w;
        struct Surface *s;
        RAW(c.x) = e->x; RAW(c.y) = e->y; RAW(c.z) = e->z; c.offsetY = 10.0f; c.radius = 200.0f;
        if (find_wall_collisions(&c)) { e->x = RAW(c.x); e->z = RAW(c.z); if (!e->state && !e->wall && into(&c, e->yaw)) { e->wall = 1; e->target = off_wall(c.walls[0], e->yaw); } }
        h = find_floor(e->x >> 16, y + 100, e->z >> 16, &s); w = find_water_level(e->x >> 16, e->z >> 16);
        if (s) { e->floor = WHOLE(h) + 150; e->walk = WHOLE(w); }
    }
    pitch = e->jump;
    if (y < e->walk) {
        if (e->h2) { sound_at(SND_DIVING_INTO_WATER, dx, dz); bit(0, B_SPLASH, x, e->walk, z, 0, 0, 0, 512); bits(B_DROP, 8, x, e->walk, z, 9, 30, 16, 100); e->h2 = 0; e->speed = dist3(e->speed >> 4, e->vy >> 4, 0) << 4; }
        smooth(&e->falls, &pitch, e->h, 1638, 10, 50, 2000);
        smooth(&e->r, &e->yaw, e->target, 1638, 10, 50, 2000);
        e->jump = pitch;
        d = e->speed; e->speed = q15(d, cosine(pitch)); e->vy = -q15(d, sine(pitch));
        foe_flies(e); e->speed = d;
    } else { /* in the air it falls; speed is only across then */
        if (!e->h2) { e->h2 = 1; e->speed = q15(e->speed, cosine(pitch)); }
        e->vy -= 1024; foe_flies(e);
        e->jump = turn_to(e->speed >> 4, -(e->vy >> 4)); e->falls = 0;
    }
    y = e->y >> 16;
    if (y < e->floor) e->y = (s32) e->floor << 16;
    if (m->invincTimer || !touches(dx, dy, dz, 337, 200) || (m->action & (ACT_FLAG_INTANGIBLE | ACT_FLAG_INVULNERABLE))) return;
    if (e->run && e->run < 15 && facing && far < 250) { mario_drop_held_object(m); set_mario_action(m, ACT_EATEN_BY_BUBBA, 0); return; }
    if (touches(dx, dy, dz, facing ? 137 : 187, 200)) hurt(x, y, z, 1);
}
