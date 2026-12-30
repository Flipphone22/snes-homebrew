/* More of what moves and can be stood on: part of objects.c, move() calls it. a, b, param: the row's; state, timer, vel, off: its own.
   AWAY: it is nowhere until he has gone away: moving() leaves it alone */
static int pounded(const struct Moving *o) { return o->ridden && (gMarioState->action == ACT_GROUND_POUND_LAND || (gMarioState->action == ACT_GROUND_POUND && gMarioState->actionState)); }
static void shift(struct Moving *o, s16 d, u16 yaw) { o->x += q15(d, sine(yaw)); o->z += q15(d, cosine(yaw)); }
static s16 far_from(s16 x, s16 z) { s16 a = mag(mx - x), b = mag(mz - z); return a > b ? a : b; }
#include "clock.inc"
static void to_home(struct Moving *o) { const struct Placed *p = &sRows[o->row]; o->x = p->x; o->y = p->y; o->z = p->z; o->yaw = p->yaw; o->pitch = o->roll = 0; }

static void in_hand(struct Moving *o, u8 on) { if (o->drawn != on) { o->drawn = on; door_shown(o->param, !on); } }    /* it moves, or it is one with the level */

static const char kTox[3][46] = { "FFRRBBRRBIFFFIBBLLFFLLBBBIFE", "FFLLLIRRRBBRBBIFFLE", "FFFFFIBBBBBLIRRBIFLE" };

static u8 hand_is(const struct Enemy *e);
static void reshape(struct Moving *o, u8 n) { /* what it is lists its floors, walls and ceilings as they are when it is not turned: when it has fallen over it is another one */
    const struct Mesh *was = o->mesh;
    o->mesh = mesh_at(sRows[o->row].mesh + n);
    if (o->mesh != was) { o->r = o->mesh->radius; o->stale = o->moved = 1; o->turns++; }
}

/* Switches: purple_switch.inc.c, capswitch.inc.c, blue_coin.inc.c. state: 0 up, 1 goes down, 2 ticks, 3 waits until he is off, 4 comes up, 5 stays down. off: which of its shapes;
   the level shows the first and the last. b, a purple one's: 0 opens the gate, 1 moves stairs, 2 shows boxes; a, a cap's: which */
static u8 is_down(u8 row) { u8 i; for (i = 0; i < 4; i++) if (sDown[i] == row + 1) return 1; return 0; }
static void set_down(u8 row, u8 on) { u8 i; for (i = 0; i < 4; i++) if (sDown[i] == (on ? 0 : row + 1)) { sDown[i] = on ? row + 1 : 0; return; } }
static void pressed_to(struct Moving *o, u8 n, u8 last) {
    if (n == o->off) return;
    if (!o->off) door_shown(o->param, 0); else if (o->off == last) door_shown(o->param + 1, 0);
    if (!n) door_shown(o->param, 1); else if (n == last) door_shown(o->param + 1, 1);
    o->drawn = n && n != last; o->off = n; reshape(o, n);
}
static NOINLINE void press(struct Moving *o) {
    const struct Placed *p = &sRows[o->row];
    struct MarioState *m = gMarioState;
    u8 kind = p->kind, last = kind == CAPSWITCH ? 4 : kind == SWITCH ? 9 : 3;
    s16 u = o->timer++;
    if (!o->vel) { o->vel = 1; if (kind == CAPSWITCH ? sCaps >> p->a & 1 : is_down(o->row)) { o->off = last; reshape(o, last); o->state = kind == CAPSWITCH || !p->b ? 5 : 3; } }
    switch (o->state) {
        case 0:
            if (!o->ridden || m->action & ACT_FLAG_SWIMMING) return;
            if (kind == SWITCH ? m->action != ACT_GROUND_POUND_LAND : kind == PURPLE && dist3(mx - o->x, 0, mz - o->z) > 127) return;
            o->state = 1; o->timer = 0;
            if (kind == SWITCH) sound_on(SND_SWITCH_DOOR_OPEN, 230); else if (kind == CAPSWITCH) sound_on(SND_CAP_SWITCH, 240);
            return;
        case 1:
            if (kind == SWITCH) {
                if (u < 3) pressed_to(o, u + 1, last); else o->drawn = 0;
                if (u < 6) return;
                show(o->row, 0); o->on = 0; puff(mx, my + 6, mz); appear(BLUE); sBlues = 241;
                return;
            }
            pressed_to(o, u < last ? u : last, last);
            if (u < last) return;
            gShake = 12; o->timer = 0; o->state = 5;
            if (kind == CAPSWITCH) {
                u16 i;
                sCaps |= 1 << p->a; jingle(SND_JINGLE_PUZZLE); puff(o->x, o->y + 40, o->z); bits(B_STARS + p->a, 12, o->x, o->y + 60, o->z, 30, 0, 50, 77);
                for (i = 0; i < sCount; i++) if (sRows[i].kind == XBOX && sRows[i].a == p->a) show(i, 1);
                return;
            }
            set_down(o->row, 1); sound_on(SND_PURPLE_SWITCH, 230);
            if (!p->b) { sGate = 1; sound_on(SND_CAGE_OPEN, 230); if (gLevel == 16) jingle(SND_JINGLE_PUZZLE); return; }
            o->state = 2;
            if (p->b == 2) { if (sShowing) hidden_boxes(0); sShower = o->row + 1; hidden_boxes(1); sShowing = 403; }
            else sTicks = o->row + 1;
            return;
        case 2:
            if (p->b == 1 && !o->ridden) { o->state = 4; o->timer = 0; sTicks = 0; }
            else if (u > 400) { o->state = 3; sTicks = 0; }
            return;
        case 3: if (o->ridden || (sShowing && sShower == o->row + 1)) return; o->state = 4; o->timer = 0; return;
        case 4: pressed_to(o, u < 3 ? 3 - u : 0, last); if (u >= 3) { o->state = 0; set_down(o->row, 0); } return;
    }
}

/* bowser_puzzle_piece.inc.c: 26 turns of 26 steps: a piece slides away in one and back in another. a: which, and + 32 * where to. 1: now it begins to slide */
static NOINLINE u8 piece_at(const struct Placed *p, u16 t, s16 *at) {
    u8 k = p->a & 31, l = p->a >> 8 & 31, way = (p->a >> 5) & 3, u, d;
    s16 n = 0;
    at[0] = p->x; at[1] = p->y; at[2] = p->z;
    if (k == 31) return 0;
    t %= 676; d = t % 26; u = t / 26;
    if (u == k || u == l) { n = d < 20 ? 0 : d > 22 ? 480 : (d - 19) * 120; if (u == l) n = 480 - n; if (d < 20 && !(d & 1)) at[1] -= 6; }
    else if (u > k && u < l) n = 480;
    if (way == 0) at[0] -= n; else if (way == 1) at[0] += n; else if (way == 2) at[2] -= n; else at[2] += n;
    return (u == k || u == l) && d == 20;
}
static u8 sPieces[1] FAR;
static NOINLINE void puzzle(void) { /* all fourteen, however far: the two that may move, and one of the others each step */
    u8 i, n = 0, turn = sTime % 676 / 26, other = sTime % 14;
    const struct Placed *p;
    for (i = sTime == 1 ? 0 : sPieces[0]; i < sCount && !(sRows[i].kind == PLATFORM && sRows[i].move == PUZZLE); i++) {}
    sPieces[0] = i;
    for (p = &sRows[i]; i < sCount && n < 14; i++, p++) if (p->kind == PLATFORM && p->move == PUZZLE) {
        if ((p->a & 31) == turn || (p->a >> 8 & 31) == turn || n == other) {
            s16 at[3];
            if (piece_at(p, sTime, at)) sound_at(SND_PUZZLE_MOVES, at[0] - mx, at[2] - mz);
            render_piece(p->param, at[0], at[1], at[2]);
        }
        n++;
    }
}
/* SPIN's b 2: rotating_block_fire_bars, two arms of four flames that turn with it; 3: the bridge over the rainbow is a flamethrower too, blue, 75 steps of 136 */
static s16 jet_run(void) { u8 t = sTime % 136; return t > 74 ? 0 : (t < 15 ? t : t < 60 ? 15 : 75 - t) * 95; }
static NOINLINE void spin_burns(struct Moving *o) {
    s16 s = sine(o->yaw), c = cosine(o->yaw), d;
    s8 way;
    if (o->b == 3) { d = jet_run(); if (d && o->reach < 2000) jet_drawn(o->x, o->y, o->z, o->yaw, d, 1); return; }
    if (o->reach > 3100) return;
    for (way = 0; way < 2; way++, s = -s, c = -c) {
        for (d = 200; d <= 650; d += 150) render_speck(o->x + q15(d, s), o->y + 100, o->z + q15(d, c), render_flames[0], 219);
        render_cloud(o->x + q15(425, s), o->y + 100, o->z + q15(425, c));
    }
}
static NOINLINE void spin_hits(struct Moving *o) {
    s16 dx = mx - o->x, dy = my - o->y, dz = mz - o->z, s = sine(o->yaw), c = cosine(o->yaw), along;
    if (o->b == 3) { along = jet_run(); if (along) { jet_burns(dx, dy, dz, o->yaw, along, 1); if (!(sTime & 7)) sound_at(SND_BLOW_FIRE, -dx, -dz); } return; }
    if (mag(dx) > 750 || mag(dz) > 750 || dy < -110 || dy > 150) return;
    along = mag(q15(dx, s) + q15(dz, c));
    if (along > 113 && along < 737 && mag(q15(dx, c) - q15(dz, s)) < 80) burn();
}
static NOINLINE void hexring(struct Moving *o) { /* bhv_lll_rotating_hexagonal_ring_loop: it stops under him, and the volcano spits */
    static const u8 kNext[4] = { 1, 2, 3, 0 };
    s16 s = sine((o->timer > 128 ? 128 : o->timer) << 7) >> 7, v = o->state == 0 ? 256 : o->state == 1 ? 256 - s : o->state == 2 ? 0 : s;
    u8 on = o->state ? o->timer > 128 : o->ridden;
    o->yaw -= v; o->timer++;
    if (o->state == 2) {
        if (o->timer % 3 == 0) { u16 a = wild(); s16 k = 20 + (wild() & 31); bit(0, B_LAVA, o->x, o->y + 550, o->z, q15(k, sine(a)), 10 + (wild() & 63) * 3 / 4, q15(k, cosine(a)), 110 + wild() % 220); }
        if (wild() % 10 == 0) sound_at(SND_VOLCANO_EXPLOSION, o->x - mx, o->z - mz);
        if (!o->ridden && !on) { o->state = 3; o->timer = 0; return; }
    }
    if (on) { o->state = o->state == 2 && !o->ridden ? 0 : kNext[o->state]; o->timer = 0; }
}
/* Dorrie: round the lake, or where he looks who stands on her; pounded, she lowers her head, and lifts him who climbs on it */
static void dorrie(struct Moving *o) {
    const struct Placed *p = &sRows[o->row];
    s16 hx = p->x - 2000 - o->x, hz = p->z - o->z, ahead = q15(mx - o->x, sine(o->yaw)) + q15(mz - o->z, cosine(o->yaw)), d, k;
    u16 home, to;
    if (!o->timer && !o->state && !o->f[0]) { o->f[0] = (s32) o->x << 16; o->f[2] = (s32) o->z << 16; }
    k = q15(sDorrie.speed << 6, sine(o->yaw)); o->f[0] += (s32) k << 6;
    k = q15(sDorrie.speed << 6, cosine(o->yaw)); o->f[2] += (s32) k << 6;
    home = turn_to(hz, hx); d = root(mul_32(hx >> 1, hx >> 1) + mul_32(hz >> 1, hz >> 1)) << 1;
    k = q15(q15(440, cosine(sDorrie.neck)), cosine(o->yaw - home));
    if (d < 1650 + k || d > 2300 + k) {
        d = d < 1650 + k ? 1650 + k : 2300 + k;
        o->f[0] = (s32) (p->x - 2000 - q15(d, sine(home))) << 16; o->f[2] = (s32) (p->z - q15(d, cosine(home))) << 16;
    }
    o->x = o->f[0] >> 16; o->z = o->f[2] >> 16;
    if (o->ridden && o->off >= 0) o->vel = pounded(o) ? -15 : -6;
    o->off += o->vel;
    if (o->vel < 3) o->vel++;
    k = o->ridden ? -17 : 0;
    if (o->vel > 0 && o->off > k) o->off = k;
    o->y = p->y + o->off;
    o->timer++;
    if (o->state == 0) {
        s16 fast;
        sDorrie.neck = -0x26F4;
        if (ahead < 320 && pounded(o)) { sound_on(SND_DORRIE, 230); reshape(o, 1); o->state = 1; o->timer = 0; sDorrie.speed = sDorrie.turn = 0; sDorrie.frame = 0; return; }
        if (o->ridden) { to = gMarioState->faceAngle[1]; fast = 160; }
        else { k = 0x4000 - (s16) turn_to(2000, d - 2000); if ((s16) (o->yaw - home) < 0) k = -k; to = home + k; fast = 80; }
        slow_to(&sDorrie.speed, fast, 8);
        slow_to(&sDorrie.turn, (s16) (to - o->yaw) / 50, 5);
        o->yaw += sDorrie.turn;
    } else if (o->state == 1) {
        if (sDorrie.frame < 35) { sDorrie.frame++; sDorrie.neck += 0x115; return; }
        if (o->ridden && o->off == -17 && ahead > 780 && set_mario_npc_dialog(MARIO_DIALOG_LOOK_UP) == MARIO_DIALOG_STATUS_START) {
            sUsed.oPosX = o->x; sUsed.oPosZ = o->z; gMarioState->usedObj = &sUsed; sDorrie.lifts = 1; o->state = 2;
        }
        else if (o->ridden) { if (ahead > 320) o->timer = 0; }
        else if (o->timer > 150) { sDorrie.lifts = 0; o->state = 2; }
        if (o->state == 2) { o->timer = 0; sDorrie.raise = 0; reshape(o, 0); }
    } else {
        if (++sDorrie.frame >= 78) { o->state = 0; o->timer = 0; return; }       /* her third animation: at 74 her head is up */
        if (sDorrie.lifts && sDorrie.frame < 74) {
            u16 was = sDorrie.neck;
            s16 a, b;
            if (set_mario_npc_dialog(MARIO_DIALOG_LOOK_UP) != MARIO_DIALOG_STATUS_SPEAK) { sDorrie.frame--; return; }     /* he looks up first */
            sDorrie.raise += 0x1CC;
            if (sDorrie.frame == 73) set_mario_npc_dialog(MARIO_DIALOG_STOP);
            sDorrie.neck -= mag(q15(370, sine(sDorrie.raise)));
            a = q15(440, cosine(sDorrie.neck)) - q15(440, cosine(was)); b = q15(440, sine(sDorrie.neck)) - q15(440, sine(was));
            RAW(gMarioState->pos[0]) += (s32) q15(a, sine(o->yaw)) << 16; RAW(gMarioState->pos[1]) -= (s32) b << 16; RAW(gMarioState->pos[2]) += (s32) q15(a, cosine(o->yaw)) << 16;
        }
    }
}

/* The fins' corners between two poses, 60 steps for there and back; where a painting's waves are made when there are some (it is far from the lake) */
static NOINLINE const s16 *stroke(const struct Mesh *m, const struct Mesh *to, u16 t) {
    const s16 *a = (const s16 *) ((const u8 *) m + m->at_verts), *b = (const s16 *) ((const u8 *) to + to->at_verts);
    s16 *v = (s16 *) WAVES->v, w = (32767 - cosine(t * 1092)) >> 1;
    u8 n;
    if (!t || WAVES->state) return 0;
    for (n = m->verts; n; n--, a += 4, b += 4, v += 4) { v[0] = a[0] + q15(b[0] - a[0], w); v[1] = a[1] + q15(b[1] - a[1], w); v[2] = a[2] + q15(b[2] - a[2], w); }
    return (const s16 *) WAVES->v;
}
/* The post, some of it in the ground: that is left out, and the ground is drawn before it, though its middle is below. Its corners are where a cannon's are, which is drawn only near one or in one: then all of it is drawn.
 * Not in WAVES: only some levels have that (tools/squeeze.c) */
static NOINLINE void post_drawn(struct Moving *o) {
    const struct Mesh *m = o->mesh;
    const s16 *a = (const s16 *) ((const u8 *) m + m->at_verts);
    s16 *v = sCut[0], ground = sRows[o->row].y, low = ground - o->y;
    u8 n;
    if (!sIn && !sPit) for (n = m->verts; n; n--, a += 4, v += 4) { v[0] = a[0]; v[1] = a[1] < low ? low : a[1]; v[2] = a[2]; }
    render_parts();
    render_actor_part(m, o->x, o->y, o->z, o->axes, ground + 60, sIn || sPit ? 0 : sCut[0]);
    render_parts();
}
/* Her body, her fins, which beat (halfway between two poses: tools/objects.py, dorrie), her neck and her head, which stays level. kNeck: how far the neck is down each five steps of
 * her third animation, which the original stops at 35 while the head lies there; from the joints of actors/dorrie/anims. Far away a picture is enough */
static NOINLINE u8 dorrie_drawn(struct Moving *o) {
    static const s16 kNeck[17] = { 0, 649, 2304, 4522, 6860, 8875, 10135, 10640, 10566, 10030, 9116, 7597, 5610, 3505, 1638, 400, 0 };
    static s16 axes[2][3][3];
    u16 of = sRows[o->row].mesh + 2, frame = o->state ? sDorrie.frame : 0;
    s16 sy = sine(o->yaw), cy = cosine(o->yaw), down = 0, s, c, y, z;
    u8 k, ahead, clear;
    if (o->reach > 3000) { render_actor_flat(o->x, o->y, o->z, SHAPE_DORRIE + ((u16) (o->yaw - gView.yaw + 0x1000) >> 13), 256, 0); return 0; }
    if (frame < 80) { k = frame / 5; down = kNeck[k] + (kNeck[k + 1] - kNeck[k]) * (s16) (frame - k * 5) / 5; }
    fresh(o);
    s = sine(down); c = cosine(down);
    axes[1][0][0] = cy; axes[1][0][1] = 0; axes[1][0][2] = -sy;
    axes[1][1][0] = q15(s, sy); axes[1][1][1] = c; axes[1][1][2] = q15(s, cy);
    axes[1][2][0] = q15(c, sy); axes[1][2][1] = -s; axes[1][2][2] = q15(c, cy);
    ahead = q15(gView.x - o->x, sy) + q15(gView.z - o->z, cy) > 0;
    clear = gView.y < o->y || render_clear;             /* else the water hides the fins */
    render_parts();
    for (k = 0; k < 4; k++) {
        u8 what = ahead ? k : k == 0 ? 3 : k == 1 ? 2 : k - 2;           /* fins, body, neck, head; or head, neck, fins, body: the nearer the later */
        render_rot = o->rot;
        if (what == 0) { if (clear) render_actor_part(mesh_at(of + 1), o->x, o->y, o->z, o->axes, o->y, stroke(mesh_at(of + 1), mesh_at(of + 2), o->state ? 0 : (u16) o->timer % 60)); }
        else if (what == 1) { render_actor_part(mesh_at(of), o->x, o->y, o->z, o->axes, o->y, 0); if (o->ridden && gView.y > o->y) render_ridden(); }
        else {
            y = 147; z = 278;                           /* where the neck begins; its end is 364 above and 240 before that */
            if (what == 3) { y += q15(364, c) - q15(240, s); z += q15(240, c) + q15(364, s); }
            else render_rot = 2;
            render_actor_part(mesh_at(of + what + 1), o->x + q15(z, sy), o->y + y, o->z + q15(z, cy), what == 2 ? axes[1] : o->axes, o->y + y, 0);
        }
    }
    render_parts();
    return 3 + clear;
}

/* phase: how far it leans. A Whomp: walks to and fro, falls on him, and lies: then he may pound it. a: how far it goes; state 9: it is dead */
static void whomp(struct Moving *o) {
    const struct Placed *p = &sRows[o->row];
    s16 dx = mx - o->x, dz = mz - o->z, far = far_from(o->x, o->z), d = (u16) turn_to(dz, dx) - o->yaw, speed = 3;
    u8 king = o->param & 1, run = 0;    /* f[0]: how often he must still be pounded; p->b: his star */
    o->timer++;
    if (king && o->state) { boss_song(); if (my < o->y - 1000 && o->state != 5) { to_home(o); o->phase = 0; o->state = 0; o->vel = 0; } }
    switch (o->state) {
        case 0: if (king) { sAtX = o->x; sAtY = o->y; sAtZ = o->z; o->f[0] = 3; if (far < 600 && mag(my - o->y) < 1000 && say(114)) { o->state = 2; o->timer = 0; } } else if (far < 500) o->state = 1; break;
        case 2: /* the king is always after him, but stays on his tower */
            o->yaw += d > 0x200 ? 0x200 : d < -0x200 ? -0x200 : d;
            if (o->timer > 30 && d < 0x2000 && d > -0x2000) { if (far < 1500) speed = 9; if (far < 300 && mag(my - o->y) < 400) { o->state = 3; o->timer = 0; break; } }
            { s16 x = o->x, z = o->z; shift(o, speed, o->yaw); if (mag(o->x - p->x) > o->a || mag(o->z - p->z) > o->a) { o->x = x; o->z = z; } }
            run = speed;
            break;
        case 1:
            if (far_from(p->x, p->z) < 3000 && (mag(o->x - p->x) > o->a || mag(o->z - p->z) > o->a)) { o->state = 7; o->timer = 0; break; }
            if (d < 0x2000 && d > -0x2000) { if (far < 1500) speed = 9; if (far < 300 && mag(my - o->y) < 400) { o->state = 3; o->timer = 0; break; } }
            shift(o, speed, o->yaw);
            run = speed;
            break;
        case 7: run = 3; if (o->timer <= 32) o->yaw += 0x400; else { shift(o, 3, o->yaw); if (o->timer > 74) o->state = 1; } break;
        case 3: if (o->timer > 14) { o->state = 4; o->timer = 0; o->vel = 40; o->off = 0; sound_at(SND_KING_JUMP, dx, dz); } break;
        case 4:
            if (o->timer >= 8) { o->off += 0x100; o->phase += o->off; if (o->phase > 0x4000) { o->phase = 0x4000; o->state = 5; } }
            /* and it falls */
        case 5:
            o->vel -= 4; o->y += o->vel;
            if (o->y < p->y) { o->y = p->y; o->vel = 0; if (o->state == 5) { o->state = 6; o->timer = 0; o->b = 0; sound_at(SND_KING_HIT, dx, dz); } }
            break;
        case 6:
            if (king) {
                if (!o->f[0]) { if (say(115)) { puffs(o->x, o->y, o->z, 200); breaks(o->x, o->y, o->z); sound_on(SND_DYING_ENEMY, 240); show(o->row, 0); o->on = 0; leaves_star(p); } break; }
                if (o->b) { o->y += o->b & 1 ? 8 : -8; if (++o->b > 10) { o->y = p->y; o->b = 0; o->state = 8; } break; }
                if (pounded(o)) {
                    sound_on(SND_KING_GONE, 240); puffs(mx, my, mz, 100); breaks(mx, my, mz); o->b = 1;
                    --o->f[0]; break;
                }
                if (o->timer > 100 || (gMarioState->action == ACT_SQUISHED && o->timer > 30)) o->state = 8;
                break;
            }
            if (pounded(o)) { breaks(o->x, o->y, o->z); coins_fly(5, o->x, o->y + 100, o->z); sound_on(SND_DYING_ENEMY, 240); puffs(o->x, o->y, o->z, 100); show(o->row, 0); o->on = 0; break; }
            if (o->ridden) { if (!o->b) { o->b = 1; coins_fly(1, mx, my, mz); } } else o->b = 0;
            if (o->timer > 100 || (gMarioState->action == ACT_SQUISHED && o->timer > 30)) o->state = 8;
            break;
        case 8: o->phase -= 0x200; if (!o->phase || o->phase > 0x8000) { o->phase = 0; o->state = king ? 2 : 1; o->timer = 0; } break;
    }
    if (o->state == 0) run = 3;
    if (o->state == 3) o->f[1] = o->timer < 14 ? o->timer : 14;         /* its arms go up */
    else if (run) { /* 50 steps, or three at once: its feet come down at 0 and at 23 */
        s16 was = o->f[1], now = was + run / 3;
        if (now >= 50) now -= 50;
        if ((now < was || (was < 23 && now >= 23)) && far < 1500) sound_at(SND_KING_STEP, dx, dz);
        o->f[1] = now;
    }
    reshape(o, o->phase > 0x2000);
}
static s16 sLeaf[3][3];         /* in bank 40, for render_actor_mesh: objects.c, leaf */
static void whomp_mesh(const struct Mesh *m, s16 x, s16 y, s16 z, s16 (*t)[3], u8 king) {
    static const s16 kOwn[3][3] = { { 32767, 0, 0 }, { 0, 32767, 0 }, { 0, 0, 32767 } }, kHalf[3] = { 16384, 16384, 16384 };
    u8 i, k;
    render_rot = 2;
    for (i = 0; i < 3; i++) for (k = 0; k < 3; k++) sLeaf[i][k] = king ? t[i][k] : t[i][k] >> 1;
    if (king) render_actor_mesh(m, x, y, z, sLeaf);
    else render_actor_grown(m, x, y, z, sLeaf, 16384, (s16 (*)[3]) kOwn, t, kHalf);
}
/* It is stiff: walking it only rocks to and fro and up and down, which is this table, each five steps of actors/whomp/anims: degrees round, degrees over, how high the middle of
 * its foot is. For its jump the arms go up: three shapes, tools/objects.py. They are as large as the king; 1: it is drawn as a mesh */
static NOINLINE u8 whomp_drawn(const struct Moving *o) {
    static const s8 kRock[11][3] = { { -18, 0, 44 }, { -11, -4, 53 }, { 1, -6, 59 }, { 11, -3, 51 }, { 20, 0, 44 }, { 20, 0, 46 }, { 2, 8, 61 }, { -11, 6, 56 }, { -18, 1, 44 }, { -18, 0, 44 }, { -18, 0, 44 } };
    static const u8 kNod[8] = { 0, 3, 7, 8, 6, 3, 1, 0 };
    struct Moving d;
    u8 king = o->param & 1, k, up = o->state >= 3 && o->state != 7;
    s16 high = 45, x = o->x, y = o->y, z = o->z, t = o->f[1], w;
    u16 a = o->yaw - gView.yaw;
    if (o->reach > (king ? 3000 : 2000) || !render_mesh_room()) {
        render_actor_flat(x, y, z, (o->phase > 0x2000 ? SHAPE_WHOMPLIES : SHAPE_WHOMP) + ((u16) (a + 0x1000) >> 13), king ? 512 : 256, 0);
        return 0;
    }
    d.yaw = o->yaw; d.pitch = o->phase; d.roll = 0; d.r = 0; d.turns = 0; d.mesh = mesh_at((o->param >> 1) + (!up ? 0 : t < 5 ? 0 : t < 11 ? 1 : 2));
    if (up) d.pitch += kNod[t >> 1 & 7] * 182;
    else {
        k = t / 5; w = t - k * 5;
        d.yaw += (kRock[k][0] * 5 + (kRock[k + 1][0] - kRock[k][0]) * w) * 36;
        d.roll = (kRock[k][1] * 5 + (kRock[k + 1][1] - kRock[k][1]) * w) * 36;
        high = (kRock[k][2] * 5 + (kRock[k + 1][2] - kRock[k][2]) * w) / 5;
    }
    if (king) high <<= 1;
    turned(&d);
    if (o->phase) { w = q15(high, sine(o->phase)); x += q15(w, sine(o->yaw)); z += q15(w, cosine(o->yaw)); high = q15(high, cosine(o->phase)); }
    whomp_mesh(d.mesh, x, y + high, z, d.axes, king);
    return 1;
}

static u8 lid_rests(const struct Moving *o) { return o->pitch == (o->a < sNext && !sWrong ? 0xC000 : 0); }
static __attribute__((noinline)) void move_more(struct Moving *o) {
    const struct Placed *p = &sRows[o->row];
    struct MarioState *m = gMarioState;
    u16 t = sTime, u;
    s16 d;
    switch (o->move) {
        case BAR: { /* offset, speed: 64 is 1 */
            s16 was = o->off;
            o->timer++; o->off += o->vel;
            if (o->state == 0) { if (o->timer > 55) { if (o->a) o->a--; else { o->state = 1; o->vel = -512; } } }
            else if (o->state == 1) { o->vel += 47; if (o->vel > 0) { if (o->a) { o->a--; o->vel = 0; } else { o->state = 2; o->vel = 1856; } } }
            else if (o->state == 2) {
                if ((o->off == 16000 || ((16000 - o->off) ^ (16000 - was)) < 0) && o->vel > -512 && o->vel < 512) { o->state = 3; o->vel = 0; o->timer = 0; }
                else { d = o->off < 16000 ? 410 : -410; if ((o->vel ^ d) < 0) d = d < 0 ? -963 : 963; o->vel += d; }
            } else if (o->timer > 30) { o->vel = -320; if (o->off < 0) { o->off = o->vel = 0; o->state = 0; o->timer = 0; } }
            o->x = p->x; o->z = p->z; shift(o, o->off >> 6, 0x4000 - p->yaw);
            break;
        }
        case CLOCKWORK: clockwork(o); break;
        case HAND: u = t % o->b; d = u * 0xC8 > o->a ? o->a : u * 0xC8; o->yaw = p->yaw - t / o->b * o->a - d; if (!u && far_from(p->x, p->z) < 1500) sound_at(SND_CLOCK, p->x - mx, p->z - mz); break;
        case PENDULUM: { s16 h = t & 63, q = h < 32 ? h : 64 - h; d = (s32) o->a * (1024 - q * q) >> 10; if (h > 32) d = -d; o->roll = t & 64 ? -d : d; if (h == 0 && far_from(p->x, p->z) < 1500) sound_at(SND_PENDULUM, p->x - mx, p->z - mz); break; }
        case WING: if (!(t & 63)) sound_at(SND_BOAT_ROCK, p->x - mx, p->z - mz); d = sine(t << 10) >> 2; o->yaw = o->param ? p->yaw - d : p->yaw + d; o->pitch = cosine(t << 10) >> 4; break;
        case PILLAR: /* falls over him: 0 stands, 1 turns, 2 falls */
            o->timer++;
            if (o->state == 0) { if (far_from(p->x, p->z) < 1300) { in_hand(o, 1); o->state = 1; o->timer = 0; o->yaw = turn_to(mz - p->z, mx - p->x); sound_at(SND_POUND_ROCK, p->x - mx, p->z - mz); } break; }
            if (o->state == 1) {
                u16 to = turn_to(mz + q15(500, cosine(m->faceAngle[1])) - p->z, mx + q15(500, sine(m->faceAngle[1])) - p->x);
                d = to - o->yaw; o->yaw += d > 0x400 ? 0x400 : d < -0x400 ? -0x400 : d;
                if (o->timer > 10) o->state = 2;
                break;
            }
            o->off += 4; o->vel += o->off; o->pitch += o->vel;
            for (d = 300; d < 1600; d += 400) { /* its four parts */
                s16 w = q15(d, sine(o->pitch)), x = p->x + q15(w, sine(o->yaw)), y = p->y + q15(d, cosine(o->pitch)), z = p->z + q15(w, cosine(o->yaw));
                if (touches(x - mx, y - my, z - mz, 187, 300)) hurt(x, y, z, 2);
            }
            if (o->pitch > 0x3900) { sound_on(SND_BIG_POUND, 240); show(o->row, 0); o->on = 0; }
            break;
        case PUSHBOX: /* four steps' width along the axis he pushes to */
            if (o->x == p->x && o->z == p->z) o->phase = 0;
            if (!(m->action & ACT_FLAG_AIR) && (m->flags & MARIO_UNKNOWN_31) && mag(my - o->y) < 200 && far_from(o->x, o->z) < 230) {
                struct Surface *s;
                f32 h;
                u16 to = (m->faceAngle[1] + 0x2000) & 0xC000;
                d = turn_to(o->z - mz, o->x - mx) - m->faceAngle[1];
                if (d > 0x4000 || d < -0x4000) break;
                gLevelOnly = 1; h = find_floor(o->x + q15(150, sine(to)), o->y + 50, o->z + q15(150, cosine(to)), &s); gLevelOnly = 0;
                if (s && mag(WHOLE(h) - o->y) < 8) { shift(o, 4, to); sound_on(SND_METAL_BOX_PUSH, 200); }
            }
            break;
        case STAIRS: /* five shapes, a: which are there while its switch is on; b: 1 + the switch's row */
            /* animated_floor_switch.inc.c. vel: 1 its switch has been heard, 2 they are to come; pressed again they fold up once and come back */
            u = sTicks == o->b;
            if (o->vel & 1) { if (!u) o->vel &= ~1; o->timer = o->vel & 2 ? o->a : 0; }
            else if (u) o->vel = (o->vel ^ 2) | 1;
            if (o->timer) { if (o->timer < 60 ? !(o->timer & 7) : o->timer % 15 == 0) sound_on(o->timer < 60 ? SND_SWITCH_TICK_SLOW : SND_TICK, 200); if (!--o->timer) o->vel &= ~2; if (o->off < 9) o->off++; }
            else { o->off -= 2; if (o->off < 0) { o->off = 0; o->vel |= 2; } }
            d = o->off >> 1;
            if (o->state != d) { o->state = d; reshape(o, d); }
            break;
        case TOX: { /* rolls over the sand */
            const char *q = kTox[o->param];
            char c;
            o->timer++;
            if (o->state & 1 || q[o->state >> 1] == 'I') { /* it lies */
                o->y = p->y + 3;
                if (o->timer > 20) { o->timer = 0; o->state = o->state & 1 ? o->state + 1 : o->state + 2; if (q[o->state >> 1] == 'E') o->state = 0; }
                break;
            }
            c = q[o->state >> 1];
            o->y = p->y + 3 + q15(99, sine(o->timer << 12));
            if (c == 'F' || c == 'B') { shift(o, c == 'F' ? 64 : -64, p->yaw); o->pitch += c == 'F' ? 0x800 : -0x800; }
            else { shift(o, c == 'R' ? -64 : 64, p->yaw + 0x4000); d = c == 'R' ? 0x800 : -0x800; o->roll += (s16) o->pitch < 0 ? -d : d; }
            if (o->timer >= 8) { o->timer = 0; o->state++; sound_at(SND_UNK46, o->x - mx, o->z - mz); }
            break;
        }
        case BOMP: /* a: how fast it comes out */
            u = (t + o->row * 37) % 169;
            if (u < 16) d = u < 5 ? u * 25 : 120;
            else if (u < 78) { d = 120 + (u - 16) * o->a; if (d > 500) d = 500; if (u == 16) sound_at(SND_BOMP, o->x - mx, o->z - mz); }
            else { if (u == 78) sound_at(SND_BOMP, o->x - mx, o->z - mz); d = 500 - (u - 78) * 10; if (d < 0) d = 0; }
            o->x = 3330 + d;
            break;
        case TUMBLE: case DONUT: /* a piece of a bridge. While nobody has been on it the level shows it */
            o->timer++;
            if (o->state == AWAY) { if (far_from(p->x, p->z) > 1200) { door_shown(o->param, 1); o->on = 0; } break; }
            if (o->state == 0) {
                if (!o->ridden) { o->timer = 0; if (o->y != p->y) o->y = p->y; break; }
                if (o->move == DONUT) o->y = p->y + (t & 1 ? 4 : -4);
                if (o->timer > (o->move == DONUT ? 15 : 5)) { o->state = 1; o->drawn = 1; o->timer = 0; door_shown(o->param, 0); if (o->move == TUMBLE) sound_on(SND_PLATFORM_, 230); o->a = o->row & 1 ? 0x80 : -0x80; o->b = 0; }
                break;
            }
            if (o->move == TUMBLE) { if (o->off < 0x400) o->off += 0x80; if (o->b > -0x400 && o->b < 0x400) o->b += o->a; o->pitch += o->off; o->roll += o->b; o->vel -= 48; }
            else o->vel -= t % 5 < 3 ? 2 : 1;                   /* 16 is 1: 0.1 a step */
            o->phase += o->vel; o->y = p->y + ((s16) o->phase >> 4);
            if (o->move == DONUT && !(t & 3)) { /* it bursts on the ground */
                struct Surface *s;
                f32 h;
                gLevelOnly = 1; h = find_floor(o->x, o->y + 100, o->z, &s); gLevelOnly = 0;
                if (s && s->type != SURFACE_DEATH_PLANE && WHOLE(h) >= o->y - 8) { puffs(o->x, o->y, o->z, 150); breaks(o->x, o->y, o->z); sound_at(SND_DONUT, o->x - mx, o->z - mz); o->phase = 0x8000; o->y = p->y - 2000; }
            }
            if (o->y < p->y - (o->move == TUMBLE ? 1000 : 1500)) { o->state = AWAY; o->drawn = 0; o->vel = o->off = 0; o->phase = 0; o->y = p->y - 2500; o->pitch = o->roll = 0; }
            break;
        case THWOMP: /* 0 rises, 1 above, 2 falls, 3 lies, 4 below */
            o->timer++;
            if (o->state == 0) { o->y += 10; if (o->timer > o->a + 40) { o->state = 1; o->timer = 0; o->b = 10 + (chance() & 15) + (chance() & 15); } }
            else if (o->state == 1) { if (o->timer > o->b) { o->state = 2; o->vel = 0; } }
            else if (o->state == 2) { o->vel -= 4; o->y += o->vel; if (o->y < p->y) { o->y = p->y; o->state = 3; o->timer = 0; if (far_from(o->x, o->z) < 1500) sound_at(SND_THWOMP, o->x - mx, o->z - mz); } }
            else if (o->state == 3) { if (o->timer >= 10) { o->state = 4; o->timer = 0; o->b = 20 + (chance() & 7); } }
            else if (o->timer > o->b) { o->state = 0; o->timer = 0; }
            break;
        case HGRINDEL: /* jumps to and fro. phase: where it goes, off: how far it is */
            if (!o->state) { o->state = 1; o->phase = p->yaw; o->yaw = o->phase + 0x4000; }
            o->timer++;
            if (o->state == 1) {
                if (o->timer <= 60) break;
                if (o->off > 300) { o->phase += 0x8000; o->off = 0; o->state = 3; o->timer = 0; }
                else { o->state = 2; o->vel = 70; sound_at(SND_GRINDEL, o->x - mx, o->z - mz); }
            } else if (o->state == 3) { d = o->phase + 0x4000 - o->yaw; if (d) o->yaw += d > 0x400 ? 0x400 : d < -0x400 ? -0x400 : d; else { o->state = 1; o->timer = 0; } }
            else {
                o->vel -= o->vel < 0 ? 16 : 4; o->y += o->vel; shift(o, 11, o->phase); o->off += 11;
                if (o->y <= p->y) { o->y = p->y; o->state = 1; o->timer = 0; sound_at(SND_THWOMP, o->x - mx, o->z - mz); }
            }
            break;
        case BOARD: { /* he kicks it until it falls over */
            u8 hit = 0;
            if (o->state < 2 && touches(o->x - mx, o->y - my, o->z - mz, 137, 1200)) {
                d = p->yaw - m->faceAngle[1];
                if (d > 0x6000 || d < -0x6000) {
                    if (m->action == ACT_SLIDE_KICK || m->action == ACT_PUNCHING || m->action == ACT_MOVE_PUNCHING || m->action == ACT_SLIDE_KICK_SLIDE) hit = 1;
                    if (m->action == ACT_JUMP_KICK || m->action == ACT_WALL_KICK_AIR) hit = 2;
                }
            }
            o->timer++;
            if (o->state == 0) { if (hit) { o->state = 1; o->a = 1600; o->off = 0; o->timer = 0; sound_on(SND_BUTTON, 230); } break; }
            if (o->state == 1) {
                o->pitch = -q15(o->a, sine(o->off)); o->off += 0x400;
                if (o->timer > 30 && hit) { if (my > p->y + 160 && hit == 2) { o->state = 2; o->vel = 0; sound_on(SND_BUTTON, 230); } else { o->timer = 0; o->a = 1600; } }
                o->a -= 8; if (o->a < 0) { o->state = 0; o->pitch = 0; }
                break;
            }
            if (o->state == 2) { o->vel -= 0x80; o->pitch += o->vel; if ((s16) o->pitch < -0x4000 || (s16) o->pitch > 0) { o->pitch = -0x4000; o->state = 3; sound_on(SND_PLATFORM, 240); } }
            break;
        }
        case DRAW: u = t % 208; if (u == 0 || u == 104) sound_at(u ? SND_BOAT_TILT1 : SND_BOAT_TILT2, p->x - mx, p->z - mz); o->roll = u < 32 ? -u << 8 : u < 104 ? 0xE000 : u < 136 ? -(136 - u) << 8 : 0; break;
        case LOG: { /* he rolls it: a, b: the circle's middle it stays in; param: its size / 32 */
            s16 x = o->x, z = o->z;
            s32 dx, dz;
            if (o->ridden) { d = q15(mz - o->z, cosine(o->yaw)) + q15(mx - o->x, sine(o->yaw)); slow_to(&o->vel, d > 0 ? 0x200 : -0x200, 0x10); }
            else slow_to(&o->vel, mag(o->x - p->x) < 100 && mag(o->z - p->z) < 100 ? 0 : 0x100, 0x10);
            o->off += o->vel & 63; shift(o, (o->vel >> 6) + (o->off >> 6), o->yaw); o->off &= 63;
            dx = o->x - o->a; dz = o->z - o->b;
            if ((dx * dx + dz * dz) >> 10 > (s32) o->param * o->param) { o->x = x; o->z = z; }
            o->pitch += o->vel;
            if (o->vel && ((o->pitch & 0x1FFF) < 528)) sound_at(SND_UNKNOWN1_2, o->x - mx, o->z - mz);
            break;
        }
        case TRAPFLOOR: /* two leaves open under him; both stay open when he flies out of it */
            if (gMarioState->action == ACT_SPECIAL_EXIT_AIRBORNE) o->state = 4;
            if (o->state == 4) o->roll = -0x3C00;
            else if (o->state == 0) { if (o->ridden) { o->state = 1; o->vel = 0x400; sound_on(SND_TRAP, 230); for (u = 0; u < MOVING; u++) if (sMoving[u].on && sMoving[u].move == TRAPFLOOR && !sMoving[u].state) { sMoving[u].state = 1; sMoving[u].vel = 0x400; } } }
            else if (o->state == 1) { o->vel -= 0x100; o->roll += o->vel; if ((s16) o->roll < -0x4000) { o->roll = -0x4000; o->state = 2; } }
            else if (o->state == 2) { if (far_from(o->x, o->z) > 1000) o->state = 3; }
            else { o->roll += 0x400; if (!o->roll || (s16) o->roll > 0) { o->roll = 0; o->state = 0; } }
            break;
        case BBHTILT:
            o->timer++;
            if (o->ridden) { o->timer = 0; o->pitch += 2 * (mz - o->z); }
            else if (mag(o->pitch) < 3000 || o->timer > 15) slow_to((s16 *) &o->pitch, 0, 200);
            break;
        case CONTROL: { /* four arrows on it: where he stands it goes. state: 0 stops, 1 +z, 2 -z, 3 +x, 4 -x, 5 has hit a wall */
            s16 ax = mx - o->x, az = mz - o->z;
            if (o->state == 5) {
                d = q15(1820, sine(o->timer << 12)); if (o->b < 3) o->pitch = d; else o->roll = d;
                o->y = p->y + q15(20, sine(o->timer << 13));
                if (++o->timer >= 32) { o->state = o->b; o->pitch = o->roll = 0; o->y = p->y; }
                break;
            }
            if (o->off != o->vel) { o->off = o->vel; reshape(o, o->vel); }        /* the arrow that he pressed is 10 lower */
            if (!o->ridden) { if (far_from(o->x, o->z) > 400) o->timer++; if (o->timer > 150) { to_home(o); o->state = 0; o->vel = 0; o->timer = 0; } if (!o->state) { slow_to((s16 *) &o->pitch, 0, 200); slow_to((s16 *) &o->roll, 0, 200); } }
            else {
                o->timer = 0;
                if (mag(ax) < 100 && mag(az) > 130 && mag(az) < 280) u = az > 0 ? 1 : 2; else if (mag(az) < 100 && mag(ax) > 130 && mag(ax) < 280) u = ax > 0 ? 3 : 4; else u = o->state;
                if (u != o->state) { o->state = u; o->vel = u; sound_on(SND_MOVING_PLATFORM_SWITCH, 220); }
                o->pitch = az * 4; o->roll = -ax * 4;
            }
            if (o->state) {
                f32 x, y, z;
                s16 vx = o->state == 3 ? 10 : o->state == 4 ? -10 : 0, vz = o->state == 1 ? 10 : o->state == 2 ? -10 : 0;
                o->x += vx; o->z += vz; sound_at(SND_LIFT, ax, az);
                if (t & 1) { RAW(x) = (s32) (o->x + 30 * vx) << 16; RAW(y) = (s32) o->y << 16; RAW(z) = (s32) (o->z + 30 * vz) << 16; gLevelOnly = 1; u = f32_find_wall_collision(&x, &y, &z, 0.0f, 50.0f); gLevelOnly = 0;
                    if (u) { o->x -= 2 * vx; o->z -= 2 * vz; o->b = ((o->state - 1) ^ 1) + 1; o->state = 5; o->vel = 0; o->timer = 0; sound_on(SND_BLOCK, 230); } }
            }
            break;
        }
        case SQUISH: o->off = q15(0x40, sine(t * 0x80)); o->pitch = o->off * 0x40; break;
        case OCTA: { /* b steps on after 30: speeds up, goes a at 9 a step, slows, and back. param 1: it waits for him */
            s16 n = o->a, far;
            if (o->state == 0) { if (o->param && !o->ridden) { o->timer = 0; break; } o->state = 1; o->timer = 0; }
            u = o->timer++;
            d = u < 30 ? 0 : u < 60 ? (s32) (u - 30) * (u - 30) * 3 / 20 : u < n - 30 ? 135 + (u - 60) * 9 : u < n ? 135 + (n - 90) * 9 + 135 - (s32) (n - u) * (n - u) * 3 / 20 : 270 + (n - 90) * 9;
            far = 270 + (n - 90) * 9;
            if (o->off) d = far - d;
            if (u >= n) { o->off ^= 1; o->timer = 0; if (!o->off) o->state = 0; }
            slow_to(&o->vel, o->ridden ? 0x4000 : 0, 0x400);
            o->x = p->x + q15(d, sine(o->b)); o->z = p->z + q15(d, cosine(o->b)); o->y = p->y - q15(80, sine(o->vel));
            break;
        }
        case VOLTRAP: /* a slab that falls on him */
            o->timer++;
            if (o->state == 0) { if (far_from(p->x, p->z) < 1000) { o->state = 1; o->vel = o->off = 0; sound_at(SND_QUIET_POUND2, o->x - mx, o->z - mz); } }
            else if (o->state == 1) { o->off += 4; o->vel += o->off; o->pitch -= o->vel; if ((s16) o->pitch < -0x4000) { o->pitch = -0x4000; o->state = 2; o->timer = 0; sound_at(SND_BIG_POUND, o->x - mx, o->z - mz); } }
            else if (o->state == 2) { if (o->timer == 50) { o->state = 3; o->timer = 0; sound_at(SND_UNK45, o->x - mx, o->z - mz); } }
            else { if ((s16) o->pitch < 0) { o->pitch += 0x90; if ((s16) o->pitch > 0) o->pitch = 0; } if (o->timer >= 200) o->state = 0; }
            break;
        case SPINDEL: { /* rolls 20 times, slowest in the middle, and back. off: which time, b: which way */
            s16 n;
            o->timer++;
            if (o->state) { if (o->timer < 32) break; o->state = 0; o->off = 0; o->timer = 0; }
            n = mag(10 - o->off) - 6; if (n < 0) n = 0;
            if (o->timer >= n + 8) { o->timer = 0; if (++o->off == 20) { o->b ^= 1; o->state = 1; break; } n = mag(10 - o->off) - 6; if (n < 0) n = 0; }
            n = n > 2 ? 4 : n ? 2 : 1;
            if (o->timer >= n * 8) break;
            if (mag((o->pitch & 0x1FFF)) < 800) sound_at(SND_SPINDEL, o->x - mx, o->z - mz);
            o->z += o->b ? -(20 / n) : 20 / n; o->pitch += o->b ? -(1024 / n) : 1024 / n; o->y = p->y + mag(q15(23, sine(o->pitch << 2)));
            break;
        }
        case BOOKSHELF: if (o->state) { o->x += 5; sound_on(SND_ELEVATOR4, 230); if (++o->timer > 101) { show(o->row, 0); o->on = 0; } } break;
        case LIFT: /* the tower's: 140 steps up at 5, waits 60, down again */
            o->timer++;
            if (o->state & 1) sound_at(SND_ELEVATOR1, p->x - mx, p->z - mz);
            if (o->state == 0) { o->y = p->y; if (o->ridden) { o->state = 1; o->timer = 0; } }
            else if (o->state == 1) { if (o->timer > 140) { o->state = 2; o->timer = 0; } else o->y += 5; }
            else if (o->state == 2) { if (o->timer > 60) { o->state = 3; o->timer = 0; } }
            else if (o->timer > 140) o->state = 0; else o->y -= 5;
            break;
        case MOUND: /* snow slides down. a: how long until it begins */
            u = (t + o->a) % 256;
            o->x = p->x; o->y = p->y; o->z = p->z;
            if (u < 8) { s16 a = mag(o->x - mx) >> 1, b = mag(o->z - mz) >> 1, c = mag(o->y - my) >> 1; o->state = a + b + c - (a > b ? b : a) / 2 > 3000 || o->y + 1000 < my; }     /* none comes while he is far away, or high above */
            if (!o->state && u < 118) sound_at(SND_SINK_QUICKSAND, o->x - 40 * u - mx, o->z - mz);
            if (o->state) o->y -= 2500; else if (u < 118) o->x -= 40 * u; else if (u < 170) { o->x -= 4720 + (u - 118) * 5; o->y -= (u - 118) * 10; o->z -= 2; } else o->y -= 2500;
            break;
        case WHOMP: whomp(o); break;
        case FALLS: /* a piece of Bowser's platform in the Sky. b: which */
            if (!o->state) {
                in_hand(o, 0);
                if (!(sFalls >> o->b & 1)) break;
                in_hand(o, 1); o->state = 1; o->timer = 0; o->vel = 8;
            }
            if (o->timer == 0 || o->timer == 22) sound_on(SND_BOWSER_PLATFORM_2, 230);
            if (o->timer == 0 || o->timer == 12) puffs(p->x + o->mesh->mid[0], p->y, p->z + o->mesh->mid[2], 100);
            if (o->timer++ >= 22) o->vel -= 4;
            o->y += o->vel;
            if (o->y < p->y - 4000) { show(o->row, 0); o->on = 0; }
            break;
        case DRAIN: /* stands in the moat's corner until he pounds it down */
            if (sDrained || (!o->state && sPillars & pillar(o->row))) { o->y = p->y - 80; break; }
            if (!o->state) { if (pounded(o)) { o->state = 1; o->timer = 0; sound_on(SND_BUTTON, 230); } }
            else if (o->timer < 4) { o->timer++; o->y -= 20; if (o->timer == 4) pillar_down(o->row); }
            break;
        case DORRIE: dorrie(o); break;
        case ARENA: in_hand(o, sTiltX || sTiltZ); o->pitch = sTiltX; o->roll = sTiltZ; break;     /* Bowser tilts it */
        case WOOD: u = o->a + (t << 10); o->y = p->y + 30 - q15(30, cosine(u)); break;   /* the sum of 3 * its sine */
        case COFFIN: /* state 1: stands up, 2: stands, 3: falls back */
            o->timer++;
            if (o->state == 0) {
                in_hand(o, 0);
                if (o->timer > 60 && my - o->y < 200 && (far_from(o->x, o->z) > 100 || m->action == ACT_SQUISHED)) {
                    s16 ax = mx - o->x, az = mz - o->z, along, side;
                    along = q15(ax, cosine(o->yaw)) + q15(az, sine(o->yaw)); side = q15(az, cosine(o->yaw)) - q15(ax, sine(o->yaw));
                    if (mag(along) < 140 && side < 150 && side > -450) { sound_on(SND_ELEVATOR, 230); o->state = 1; o->vel = 0; in_hand(o, 1); }
                }
            } else if (o->state == 1) { if (o->vel < 1000) o->vel += 200; o->pitch += o->vel; if (o->pitch >= 0x4000) { o->pitch = 0x4000; o->state = 2; o->timer = 0; sound_on(SND_BUTTON, 230); } }
            else if (o->state == 2) { if (o->timer > 60) { o->state = 3; o->roll = 0; o->vel = 0; } else if (o->timer > 30) o->roll = t & 1 ? 200 : -200; }
            else { if (o->vel < 2000) o->vel += 200; o->pitch -= o->vel; if ((s16) o->pitch <= 0) { o->pitch = 0; o->state = 0; o->timer = 0; sound_on(SND_ELEVATOR, 230); ring(0, o->x + q15(200, sine(o->yaw - 0x4000)), o->y, o->z + q15(200, cosine(o->yaw - 0x4000))); } }
            break;
        case PUZZLE: { /* the level shows it: puzzle() */
            s16 at[3];
            piece_at(p, t, at);
            o->x = at[0]; o->y = at[1]; o->z = at[2];
            if (o->ridden && !sPuzzled && t % 676 == 675) { sPuzzled = 1; coins_fly(5, mx, my + 200, mz); }
            break;
        }
        case PYRAMID: /* it turns, faster and faster, rises, and bursts */
            if (!o->state) { if (sPlaces < 4) break; o->state = 1; o->timer = 0; in_hand(o, 1); }
            u = o->timer++;
            o->x = p->x + (u & 1 ? u & 2 ? -40 : 40 : 0);
            if (u < 60) o->y = p->y + mag(q15(10, sine(u << 13)));
            else { if (o->vel < 0x1800) o->vel += 0x100; else o->y += 5; o->yaw += o->vel; }
            if (!u) sound_on(SND_PYRAMID_SPINS, 230);
            if (u < 90 && !(u & 1)) { u16 w = wild(); s16 v = 25 + about(10); bit(u >> 1 & 1, B_PIECE, o->x, o->y, o->z, q15(v, sine(w)), 0, q15(v, cosine(w)), 205); }
            if (u == 150) { sound_on(SND_PYRAMID_BURSTS, 255); puffs(o->x, o->y, o->z, 690); for (d = 0; d < 20; d++) { u16 w = wild(); s16 v = 105 + about(50); bit(d & 1, B_PIECE, o->x, o->y, o->z, q15(v, sine(w)), 60 + about(80), q15(v, cosine(w)), 768)->t = 1; } show(o->row, 0); o->on = 0; }
            break;
        case HULL: o->pitch = hull_pitch(); break;
        case HANDBOX: { /* goes with Eyerok's hand */
            struct Enemy *e;
            o->y = p->y - 5000;
            for (e = sEnemies; e < sEnemies + ENEMIES; e++) if (e->on && e->kind == EYEROK && e->size == o->param && hand_is(e)) {
                reshape(o, hand_is(e) - 1);
                o->x = e->x >> 16; o->y = e->y >> 16; o->z = e->z >> 16; o->yaw = e->yaw;
            }
            break; }
        case SHIPBOX: { /* slides over the deck and back; the ship is at 820, 2375 */
            s16 a = p->z - 2375 + 815 - q15(815, cosine(t << 8)), b = p->y - 820, s, c;
            o->pitch = hull_pitch(); s = sine(o->pitch); c = cosine(o->pitch);
            o->y = 820 + q15(b, c) - q15(a, s); o->z = 2375 + q15(b, s) + q15(a, c);
            if (my > 1000) { sound_at(SND_BOAT_ROCKING1, o->x - mx, o->z - mz); if (mag(sine(t << 8)) > 4915) sound_at(SND_ROUGH_SLIDE, o->x - mx, o->z - mz); }
            if (!(t & 127)) o->state = 0;       /* it hurts once until it is at one of the ends */
            if (!o->state && touches(o->x - mx, o->y - my, o->z - mz, 167, 100)) { hurt(o->x, o->y, o->z, 1); o->state = 1; }
            break; }
        case LID: /* treasure_chest.inc.c. a: which: it opens when it was the right one, and all shut after a wrong one */
            if (o->a < sNext && !sWrong) { if ((s16) o->pitch > -0x4000) { o->pitch -= 0x200; if (o->pitch == 0xC000 && o->a < 4) number(o->a, o->x, o->y - 40, o->z); } }
            else if (o->pitch) { o->pitch += 0x800; if ((s16) o->pitch > 0) o->pitch = 0; }
            break;
        case PRESS: press(o); break;
        case GATE: /* a: to which side */
            if (!o->vel) { o->vel = 1; if (sGate == 2) { o->state = 2; o->yaw = p->yaw - o->a * 0x4000; door_shown(o->param, 0); door_shown(o->param + 1, 1); } }
            if (o->state == 0 && sGate) { o->state = 1; o->timer = 0; o->drawn = 1; door_shown(o->param, 0); }
            else if (o->state == 1) {
                if (o->timer++ < 64) o->yaw -= o->a * 0x100;
                else { o->state = 2; sGate = 2; o->drawn = 0; door_shown(o->param + 1, 1); }
            }
            break;
    }
}
