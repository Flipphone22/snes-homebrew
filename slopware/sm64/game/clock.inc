/* Part of objects.c. What an area keeps while he is in another one of the same course, and the clockwork in Tick Tock Clock, which goes as
   fast as the clock's minute hand said when he jumped into it: ttc_*.inc.c, clock_arm.inc.c */
static u8 stays_gone(u16 i) { /* the original's set_object_respawn_info_bits: whatever was deleted, but for what makes itself anew */
    const struct Placed *p = &sRows[i];
    u8 k = p->kind;
    if (!gone(i) || sBack[i >> 3] >> (i & 7) & 1) return 0;
    if (IS_FOE(k)) return k != FIREPLANT && k != CHOMP;
    return k == COIN || k == RED || k == SECRET || k == SWITCH || (k == BOX && !p->b) || (k == XBOX && p->a >= 4 && p->a != 8 && p->a < 10) || (k == ONEUP && !p->a && !p->b)
        || (k == TRIGGER && !p->param) || (k == PLATFORM && p->move == WHOMP);
}
static NOINLINE void kept_from(u8 n) { /* before the new area's rows are there: the last one's */
    struct Kept *q = KEPT;
    u16 i;
    u8 k;
    if (q->magic != KEPT_MAGIC) { q->magic = KEPT_MAGIC; q->speed = 0; q->level = 255; }
    if (q->level == 255 || q->level == n || kCourse[q->level] != kCourse[n]) { q->hundred = 0; for (k = 0; k < 4; k++) q->area[k] = 255; }
    else {
        q->hundred = sHundred;
        for (k = 0; k < 3 && q->area[k] != 255 && q->area[k] != q->level; k++) {}
        q->area[k] = q->level;
        for (i = 0; i < 32; i++) q->gone[k][i] = 0;
        for (i = 0; i < sCount; i++) if (stays_gone(i)) q->gone[k][i >> 3] |= 1 << (i & 7);
    }
    q->level = n; q->last = 255; q->belt.v = q->belt.to = q->belt.wait = q->belt.t = 0; q->belt.at = 0;
}
static NOINLINE void kept_to(void) {
    const struct Kept *q = KEPT;
    u16 i;
    u8 k;
    sHundred = q->hundred;
    for (k = 0; k < 4 && q->area[k] != q->level; k++) {}
    if (k == 4) return;
    for (i = 0; i < sCount; i++) if (q->gone[k][i >> 3] >> (i & 7) & 1) {
        const struct Placed *p = &sRows[i];
        show(i, 0);
        if (p->kind == BOX) door_shown(p->param, 0);
        if (p->kind == RED) gReds++;
        if (p->kind == SECRET) sSecrets++;
    }
    for (i = 0; i < sCount; i++) if ((sRows[i].kind == REDSTAR && gReds == 8) || (sRows[i].kind == SECRETSTAR && sSecrets == 5)) show(i, 1);
}

/* ---------- the clock's speed: 0 slow, 1 fast, 2 as it likes, 3 stands still */
static void clock_set(void) { /* the minute hand's roll: counted down from 0xFFFF */
    u16 roll = -0x180 * sTime;
    KEPT->speed = roll < 0xAAA ? 3 : roll < 0x6AA4 ? 1 : roll < 0x954C ? 2 : roll < 0xF546 ? 0 : 3;
}
static s16 some(s16 from, s16 step, s16 n) { return from + step * (s16) ((chance() & 0x7FFF) % n); }    /* random_mod_offset */
static s16 either(void) { return chance() & 1 ? 1 : -1; }

enum { C_LIFT, C_PIT, C_COG, C_CUBE, C_BELT, C_SPIN, C_BAR, C_HAND, C_PENDULUM };
static NOINLINE void clockwork(struct Moving *o) {
    const struct Placed *p = &sRows[o->row];
    u16 t = sTime, u;
    s16 d, dx = p->x - mx, dz = p->z - mz;
    u8 how = KEPT->speed, near = far_from(p->x, p->z) < 1500;
    switch (o->param) {
        case C_LIFT: /* a: how high */
            if (how < 2) o->y = p->y + (how ? swing(t, o->a / 10, 0) * 10 : swing(t, o->a / 6, 0) * 6);
            else if (how == 2) {
                if (!o->vel) o->vel = 1;
                d = 6 * o->vel;
                if (o->timer > o->b) { o->vel = either(); o->b = some(30, 30, 6); o->timer = 0; } else if (o->timer < 5) d = 0;
                o->timer++; o->off += d;
                if (o->off < 0) { o->off = 0; o->vel = -o->vel; } else if (o->off > o->a) { o->off = o->a; o->vel = -o->vel; }
                o->y = p->y + o->off;
            }
            break;
        case C_PIT: { /* state: it goes down */
            static const s16 kPit[2][4] = { { 11, 20, 9, 30 }, { 18, 15, 11, 15 } };
            const s16 *k = kPit[how == 1];
            if (how == 3) { o->y = p->y + 330; break; }
            if (++o->timer <= o->b) break;
            o->off += o->state ? -k[2] : o->vel ? k[0] : 0; o->vel = 1;
            if (o->off <= 0) { o->off = 0; o->state = 0; o->b = k[1]; o->timer = 0; }
            else if (o->off >= 330) { o->off = 330; o->state = 1; o->b = how == 2 ? some(10, 20, 6) : k[3]; o->timer = 0; }
            o->y = p->y + o->off;
            break;
        }
        case C_COG: /* a: 1 or -1 */
            if (how < 2) o->yaw = p->yaw + (how ? 400 : 200) * o->a * t;
            else if (how == 2) { if (o->vel == o->b) { o->b = some(0, 200, 7) * either(); } else slow_to(&o->vel, o->b, 50); o->yaw += o->vel * o->a; }
            break;
        case C_CUBE: /* a: its sides. It dips, waits a moment, and turns on. vel, off: 2 is 1; phase: how often */
            if (how == 3) break;
            if (o->state == 0) { if (o->timer == 0 && !o->b) o->b = how ? how == 1 ? 40 : 0 : 120; if (++o->timer > o->b) { o->state = 1; o->vel = -10; } }
            if (o->state == 1) { o->vel++; o->off += o->vel; if (o->off >= 0) { o->off = 0; o->state = 2; o->timer = 0; } o->y = p->y + (o->off >> 1); }
            else if (o->state == 2) { if (++o->timer >= 6) { o->state = 3; if (near) sound_at(SND_ROTATING_BLOCK_ALERT, dx, dz); } }
            else if (o->state == 3) {
                u = (u16) (0x10000L * o->phase / o->a); d = u - o->roll;
                if (d) o->roll += d > 1200 ? 1200 : d < -1200 ? -1200 : d;
                else { if (++o->phase >= o->a) o->phase = 0; o->state = 0; o->timer = 0; if (how == 2) o->b = some(5, 20, 7); if (near) sound_at(SND_BLOCK, dx, dz); }
            }
            break;
        case C_BELT: { /* it carries him; all go alike */
            struct Kept *q = KEPT;
            if (q->last != (u8) t) {
                q->last = t; q->belt.t++; q->belt.at += how == 0 ? 50 : how == 1 ? 100 : how == 2 ? q->belt.v : 0;
                if (how != 2) {}
                else if (q->belt.t > q->belt.wait) { slow_to(&q->belt.v, 0, 10); if (!q->belt.v) { q->belt.wait = some(10, 20, 7); q->belt.to = 50 * either(); q->belt.t = 0; } }
                else if (q->belt.t > 5) slow_to(&q->belt.v, q->belt.to, 10);
            }
            d = how == 0 ? 50 : how == 1 ? 100 : how == 2 ? q->belt.v : 0;
            if (near) sound_at(SND_LIFT, dx, dz);
            if (o->ridden && d) { s32 v = (s32) d * 5505; RAW(gMarioState->pos[0]) += scaled(v, sine(p->yaw)); RAW(gMarioState->pos[2]) += scaled(v, cosine(p->yaw)); }     /* 0.084 of it */
            break;
        }
        case C_SPIN:
            if (how < 2) o->pitch = (how ? 600 : 200) * t;
            else if (how == 2) { if (o->timer > o->b) { o->vel = 200 * either(); o->b = some(30, 30, 4); o->timer = 0; } else if (o->timer > 5) o->pitch += o->vel; o->timer++; }
            break;
        case C_BAR: { /* a: how long it waits more; off, vel: 64 is 1 */
            s16 was = o->off;
            if (how == 3) { o->off = 16000; goto out; }
            if (!o->b) o->b = how == 1 ? 30 : 55;
            o->timer++; o->off += o->vel;
            if (o->state == 0) {
                if (o->timer > o->b) {
                    if (o->a) o->a--;
                    else { if (how == 2) { static const u8 kWait[4] = { 1, 12, 55, 100 }; o->b = kWait[chance() & 3]; if (chance() & 1) o->a = some(20, 1, 100); } o->state = 1; o->vel = -512; }
                }
            } else if (o->state == 1) { o->vel += 47; if (o->vel > 0) { if (o->a) { o->a--; o->vel = 0; } else { o->state = 2; o->vel = 1856; } } }
            else if (o->state == 2) {
                if ((o->off == 16000 || ((16000 - o->off) ^ (16000 - was)) < 0) && o->vel > -512 && o->vel < 512) { o->state = 3; o->vel = 0; o->timer = 0; }
                else {
                    d = o->off < 16000 ? 410 : -410; if ((o->vel ^ d) < 0) d = d < 0 ? -963 : 963; o->vel += d;
                    if (how == 2 && (o->off ^ was) < 0 && !(chance() & 3)) { o->off = o->vel = 0; o->state = 0; o->timer = 0; }     /* it only pretended */
                }
            } else if (o->timer > 30) { o->vel = -320; if (o->off < 0) { o->off = o->vel = 0; o->state = 0; o->timer = 0; } }
out:        o->x = p->x; o->z = p->z; shift(o, o->off >> 6, 0x4000 - p->yaw);
            break;
        }
        case C_HAND: { /* a: how far it turns each time */
            u16 n = o->a == 0x444 ? how ? 11 : 41 : how ? 17 : 21;
            if (how < 2) { u = t % n; d = u * 0xC8 > (u16) o->a ? o->a : u * 0xC8; o->yaw = p->yaw - t / n * o->a - d; if (!u && near) sound_at(SND_CLOCK, dx, dz); }
            else if (how == 2) { /* phase: how far, vel: which way, state: for how long still, b: the wait */
                if (o->state) o->state--;
                o->timer++;
                d = p->yaw + o->phase - o->yaw;
                if (d) o->yaw += d > 0xC8 ? 0xC8 : d < -0xC8 ? -0xC8 : d;
                else if (o->timer > o->b) {
                    if (!o->state) { if (chance() & 3) { o->vel = -o->a; o->state = some(90, 60, 4) > 255 ? 255 : 90; } else { o->vel = o->a; o->state = some(30, 30, 3); } }
                    o->phase += o->vel; o->timer = 0; o->b = some(10, 20, 3);
                    if (near) sound_at(SND_CLOCK, dx, dz);
                }
            }
            break;
        }
        case C_PENDULUM: { /* a: how far. b: a quarter's steps */
            s16 q, h;
            if (how == 3) { o->roll = 6371; break; }
            if (how == 2) { /* each swing at another speed; vel: it rests */
                if (!o->b) o->b = 32;
                if (o->vel) { o->vel--; h = 0; }
                else if (++o->timer >= 2 * o->b) { o->timer = 0; o->state ^= 1; o->b = chance() % 3 ? 32 : 18; if (chance() & 1) o->vel = some(5, 1, 30); }
                h = o->timer; q = o->b; u = o->state;
            } else { q = how ? 24 : 32; h = t % (4 * q); u = 0; if (h >= 2 * q) { h -= 2 * q; u = 1; } }
            if (h == 15 && near) sound_at(SND_PENDULUM, dx, dz);
            d = h < q ? h : 2 * q - h;
            d = (s32) o->a * (q * q - d * d) / (q * q); if (h > q) d = -d;
            o->roll = u ? -d : d;
        }
    }
}
