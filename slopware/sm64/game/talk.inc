/* What signs and characters say, the choice of a star, cannons: part of objects.c. tools/dialogs.py has the texts.
   While a text is there the game stands still: game_step asks objects_talking */
static struct { u8 on, page, pages, ask, done, text; } sTalk;     /* done: 1 read, or yes; 2 no */
static const char *sText;           /* the page */
static u8 sStars[16] FAR;               /* bits: each course's stars that he has */
static u16 sNearTalk;                /* the step in which he stood before someone */
int objects_near_talk(void) { return sNearTalk && sNearTalk == sTime; }
static s16 sSaid, sGiven;           /* the row that talks now; bits: which Toads have given theirs */
static void film_begins(void), lid_film_step(void);
static u16 sLidless;                /* bits: whose cannons are open: the areas' */
static const u8 kMain[ROM_LEVELS] = { 1, 2, 4, 0, 0, 10, 3, 7, 13, 11, 0, 0, 0, 0, 0, 5, 6, 8, 8, 8, 12, 14, 15, 9, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 3, 7, 10, 13, 13, 12, 12, 12, 11 };

/* The original's box (render_dialog_entries): it opens in 12 steps, turning (signs: white, in 9, from its middle), its pages scroll in 8, it closes in 9.
   To read a sign he first turns to it, in 11 */
static u8 folk_turns(u8 i, s16 by);
enum { B_OPEN, B_GROWS, B_SHRINKS, B_SCROLLS, B_TURNS, B_FACES };
static s16 sAtX, sAtY, sAtZ;              /* where the one is that may talk to him now */
static struct { u8 state, t, sign, lines, rows; s16 turn; s32 dx, dz; const char *old, *next; } sBox FAR;   /* set when a text begins */
static char sFilled[200] FAR;
static u8 sBoxAt[4] FAR2;           /* x, y, w, h of what is said */
static __attribute__((noinline)) const char *row_of(const char *t, u8 n) { while (n && *t) if (*t++ == '\n') n--; return t; }
static __attribute__((noinline)) void publish(const char *t) { /* 0: no text */
    sText = t;
#ifndef ON_PC
    SHARED(118) = (u16) (u32) t; SHARED(120) = (u32) t >> 16; TEXT_REQ = TEXT_REQ + 1;
    HUD_REQ = HUD_REQ + 1;
#endif
}
static __attribute__((noinline)) void rows(const char *old, const char *t, u8 k, u8 down) { /* the page t; before that the last one, k rows further up, and down pixels lower: then the row that the box cuts off below is not there yet. On a sign it is black: 7 */
    u8 i = 0, n;
    const char *q;
    const u8 *pairs = texts() + 256;        /* + 2 * 128: tools/dialogs.py */
    u8 left[16], c, d;
    if (sBox.sign) sFilled[i++] = 7;
    sFilled[i++] = t[0]; sFilled[i++] = t[1]; sFilled[i++] = t[2] + down;          /* 1, x, y */
    for (n = 0; n < sBox.lines - (down != 0); n++) {
        if (n) sFilled[i++] = '\n';
        q = !old ? row_of(t + 3, n) : n + k < sBox.lines ? row_of(old + 3, n + k) : row_of(t + 3, n + k - sBox.lines);
        for (; *q && *q != '\n' && i < 192; q++) if (*q == '%' && sMissing) { if (sMissing > 9) sFilled[i++] = '0' + sMissing / 10; sFilled[i++] = '0' + sMissing % 10; } else {
            left[0] = *q; d = 1;
            do { c = left[--d]; if (c & 0x80) { left[d++] = pairs[2 * c + 1]; left[d++] = pairs[2 * c]; } else sFilled[i++] = c; } while (d);
        }
    }
    sFilled[i] = 0;
    texts_done();
    publish(sFilled);
}
static __attribute__((noinline)) const char *page_at(u8 n) {
    const char *t = (const char *) texts();
    t += ((const u16 *) t)[sTalk.text] + 6;
    for (; n; n--) while (*t++) {}
    return t;
}
static void page(u8 n) { sTalk.page = n; rows(0, page_at(n), 0, 0); }
static void talk_begins(u8 n, u8 sign) {
    const u8 *t = texts();
    u8 i;
    t += ((const u16 *) t)[n];
    for (i = 0; i < 4; i++) sBoxAt[i] = t[2 + i];
    sTalk.on = 1; sTalk.done = 0; sTalk.text = n; sTalk.pages = t[0]; sTalk.ask = t[1]; sTalk.page = 0;
    sBox.lines = (t[5] * 2 - 8) >> 4; sBox.sign = sign; sBox.state = B_GROWS; sBox.t = 0; sBox.old = 0;
    texts_done();
    if (n == 17 || n == 114 || n == 117 || n == 150 || n == 67 || n == 92 || n == 93) song_softer(2, 1);     /* a boss, before the fight */
}
static void talk_over(void) { song_softer(2, 0); sTalk.on = 0; sTalk.done = sBox.rows; sMissing = 0; }
static void talk_ends(u8 how) { /* sBox.rows: the answer */
    sBox.rows = how; sBox.state = B_SHRINKS; sBox.t = 0; publish(0); sound_on(SND_MESSAGE_GONE, 220);
}
static u8 voice(u8 n) { /* who says it */
    static const u8 kSays[][2] = { { 4, SND_BUDDY }, { 5, SND_KOOPA_TALK }, { 6, SND_KOOPA_TALK }, { 7, SND_KOOPA_TALK }, { 9, SND_KOOPA_TALK }, { 31, SND_KOOPA_TALK }, { 41, SND_KOOPA_TALK }, { 47, SND_BUDDY },
        { 105, SND_BUDDY }, { 106, SND_BUDDY }, { 37, SND_PENGUIN }, { 55, SND_PENGUIN }, { 56, SND_PENGUIN }, { 57, SND_PENGUIN }, { 58, SND_PENGUIN }, { 59, SND_PENGUIN }, { 132, SND_PENGUIN },
        { 79, SND_UKIKI }, { 100, SND_UKIKI }, { 101, SND_UKIKI }, { 161, SND_YOSHI_TALK }, { 150, SND_WIGGLER_TALK }, { 151, SND_WIGGLER_TALK }, { 152, SND_WIGGLER_TALK }, { 168, SND_WIGGLER_TALK },
        { 67, SND_BOWSER_LAUGH }, { 92, SND_BOWSER_LAUGH }, { 93, SND_BOWSER_LAUGH }, { 119, SND_BOWSER_LAUGH }, { 120, SND_BOWSER_LAUGH }, { 121, SND_BOWSER_LAUGH }, { 163, SND_BOWSER_LAUGH }, { 114, SND_GRUNT }, { 115, SND_GRUNT }, { 117, SND_EYEROK } };
    u8 i;
    for (i = 0; i < sizeof(kSays) / 2; i++) if (kSays[i][0] == n) return kSays[i][1];
    return SND_MESSAGE;
}
/* text n: 0 as long as it is there or he is not ready, then once 1, or 2 for the second answer */
static __attribute__((noinline)) u8 say_as(u8 n, u8 sign) {
    struct MarioState *m = gMarioState;
    u32 g = m->action & ACT_GROUP_MASK;
    if (sTalk.done && sTalk.text == n) { u8 r = sTalk.done; sTalk.done = 0; return r; }
    if (sTalk.on || (g != ACT_GROUP_STATIONARY && g != ACT_GROUP_MOVING && m->action != ACT_PUNCHING) || (m->action & ACT_FLAG_AIR)) return 0;
    if (m->action == ACT_PUNCHING || (g == ACT_GROUP_MOVING && !m->heldObj)) set_mario_action(m, ACT_IDLE, 0);
    m->forwardVel = 0.0f;
    talk_begins(n, sign);
    if (sign) { /* interact_text, act_reading_sign */
        const struct Placed *p = &sRows[sSaid - 1];
        sBox.state = B_TURNS; sBox.turn = (s16) (p->yaw + 0x8000 - m->faceAngle[1]) / 11;
        sBox.dx = (((s32) (p->x + q15(105, sine(p->yaw))) << 16) - RAW(m->pos[0])) / 11; sBox.dz = (((s32) (p->z + q15(105, cosine(p->yaw))) << 16) - RAW(m->pos[2])) / 11;
    } else { sBox.state = B_FACES; sBox.turn = voice(n); }
    return 0;
}
static u8 say(u8 n) { return say_as(n, 0); }
int objects_course(int area) { return kMain[area]; }
void objects_say(u8 n) { if (sTalk.on) return; talk_begins(n, 0); sound_on(SND_MESSAGE, 220); }
u8 gChosen;                         /* the course that he goes into: which star is still to be asked (screen_stars) */
void objects_choose(int area) { /* the first star that he has not, as long as nothing else is chosen */
    u8 c = kMain[area], n = 0;
    gChosen = 0;
    if (!c || c == kMain[gLevel]) return;
    while (n < 5 && sStars[c] >> n & 1) n++;
    gAct = 1 << n; gChosen = c;
}
static void lid_film_step(void);
static void star_film(void);
int objects_talking(u16 pressed, s16 side) { /* 1: the game waits */
    static s8 sSide;
    s8 way = side > 0 ? 1 : side < 0 ? -1 : 0, turned = way != sSide ? way : 0;
    sSide = way;
    if (sFilming && sFilming != 4) { if (sFilming == 1) lid_film_step(); else star_film(); return 1; }
    if (!sTalk.on) return 0;
#ifdef TOUR             /* for measuring only: nobody presses a button */
    sBox.rows = 1; talk_over(); publish(0); return 0;
#endif
    sBox.t++;
    switch (sBox.state) {
        case B_TURNS: {
            struct MarioState *m = gMarioState;
            m->faceAngle[1] += sBox.turn; RAW(m->pos[0]) += sBox.dx; RAW(m->pos[2]) += sBox.dz;
            m->marioObj->header.gfx.angle[1] = m->faceAngle[1]; m->marioObj->header.gfx.pos[0] = m->pos[0]; m->marioObj->header.gfx.pos[2] = m->pos[2];
            if (sBox.t == 11) { sBox.state = B_GROWS; sBox.t = 0; sound_on(SND_MESSAGE, 220); }
            return 1;
        }
        case B_FACES: { /* act_reading_npc_dialog: he turns to who talks; a Buddy first to him */
            struct MarioState *m = gMarioState;
            u8 i, there = 1;
            s16 d = (s16) turn_to(sAtZ - mz, sAtX - mx) - (s16) m->faceAngle[1];
            for (i = 0; i < FOLK; i++) if (sSaid && sFolk.row[i] == sSaid && sRows[sSaid - 1].kind == SIGNPOST) there = folk_turns(i, 0x1000);
            m->faceAngle[1] += d > 0x800 ? 0x800 : d < -0x800 ? -0x800 : d; m->marioObj->header.gfx.angle[1] = m->faceAngle[1];
            if (there && sBox.t > 7) { sound_on(sBox.turn, 220); sBox.state = B_GROWS; sBox.t = 0; }
            return 1;
        }
        case B_GROWS: if (sBox.t >= (sBox.sign ? 9 : 12)) { sBox.state = B_OPEN; sBox.t = 0; page(0); } return 1;
        case B_SHRINKS: if (sBox.t >= 9) talk_over(); return 1;
        case B_SCROLLS: {
            u8 up = sBox.t * sBox.lines * 2;        /* pixels, as gDialogScrollOffsetY */
            if (sBox.t >= 8) { sBox.state = B_OPEN; sBox.t = 0; page(sTalk.page); }
            else rows(sBox.old, sBox.next, (up + 15) >> 4, -up & 15);
            return 1;
        }
    }
    if (sTalk.ask && sTalk.page >= sTalk.pages - 1) {
        if (turned) { page(sTalk.pages - (turned < 0)); sound_on(SND_NEXT_PAGE, 220); }
        else if (pressed & (A_BUTTON | B_BUTTON)) talk_ends(sTalk.page == sTalk.pages ? 2 : 1);
    } else if (pressed & (A_BUTTON | B_BUTTON)) {
        if (sTalk.page + 1 < sTalk.pages) { sBox.old = page_at(sTalk.page); sBox.next = page_at(++sTalk.page); texts_done(); sBox.state = B_SCROLLS; sBox.t = 0; sound_on(SND_NEXT_PAGE, 220); }
        else talk_ends(1);
    }
    return 1;
}
static const u8 *sShade;            /* the level's: tools/shades.py */
#define SHADES ((const u8 *) ROM(ROM_SHADES))       /* 45 of 256, dark; 45: which is the white one, 255 none; 45 times the nearest to white and to black; the white ones */
static void shades(int n) { sShade = SHADES + 256 * n; }
NOINLINE void objects_shade(u8 *picture, u8 x, u8 y, u8 w, u8 h) { /* the original's black boxes: what is behind them is seen */
    picture += WIDTH * y + x;
#ifndef ON_PC
    if (w & 1) { u8 *q = picture + w - 1, i; for (i = h; i; i--, q += WIDTH) *q = sShade[*q]; }       /* it does two at a time */
    if (w < 2 || !h) return;
    render_shade.to = (u16) (u32) picture; render_shade.table = (u32) sShade; render_shade.w = w & 254; render_shade.h = h;
    render_shade_box();
#else
    for (; h; h--, picture += WIDTH) { u8 i; for (i = 0; i < w; i++) picture[i] = sShade[picture[i]]; }
#endif
}
static s16 part(s16 v, u8 k) { return (s16) ((s32) v * 2 / k); }
static __attribute__((noinline)) void box(u8 *picture) { /* render_dialog_box_type */
    const u8 *dark = sShade;
    u8 a = 0, k = 2, x = sBoxAt[0], y = sBoxAt[1], w = sBoxAt[2], h = sBoxAt[3];       /* a: 0 to 12 twelfths of the turn; k: twice its scale: so much smaller */
    if (sBox.state == B_TURNS || sBox.state == B_FACES) return;
    if (sBox.sign) { u8 n = SHADES[45 * 256 + gLevel]; if (n < 45) sShade = SHADES + 45 * 259 + 256 * n; }
    if (sBox.state == B_GROWS) k = sBox.sign ? 38 - 4 * sBox.t : 38 - 3 * sBox.t;
    if (sBox.state == B_SHRINKS) k = 2 + 4 * sBox.t;
    if (k > 2 && sBox.sign) { u8 ww = part(w, k), hh = part(h, k); objects_shade(picture, x + (w - ww) / 2, y + (h - hh) / 2, ww, hh); }
    else if (k > 2) { /* turned about a place near its corner */
        u16 turn = (u16) (((s32) (k - 2) << 16) / 36);      /* 90 times 4 degrees at 19 times smaller */
        s16 c = part(cosine(turn), k), s = part(sine(turn), k), px[4], py[4], r, i, y0 = 32767, y1 = -32768;
        for (i = 0; i < 4; i++) { /* in sixteenths */
            s16 u = ((i == 1 || i == 2 ? w : 0) - 3) * 16, v = ((i & 2 ? h : 0) - 2) * 16;
            px[i] = (x + 3) * 16 + q15(u, c) + q15(v, s); py[i] = (y + 2) * 16 - q15(u, s) + q15(v, c);
            if (py[i] < y0) y0 = py[i];
            if (py[i] > y1) y1 = py[i];
        }
        y0 >>= 4; y1 >>= 4;
        if (y0 < 0) y0 = 0;
        if (y1 > HEIGHT - 1) y1 = HEIGHT - 1;
        for (r = y0; r <= y1; r++) {
            s16 at = r * 16 + 8, l = 32767, e = -32768;
            for (i = 0; i < 4; i++) {
                u8 j = (i + 1) & 3; s16 q;
                if ((py[i] <= at) == (py[j] <= at)) continue;
                q = px[i] + (s16) ((s32) (px[j] - px[i]) * (at - py[i]) / (py[j] - py[i]));
                if (q < l) l = q;
                if (q > e) e = q;
            }
            l >>= 4; e >>= 4;
            if (l < 0) l = 0;
            if (e > WIDTH) e = WIDTH;
            if (e - l >= 2) objects_shade(picture, l, r, e - l, 1);
        }
    } else {
        objects_shade(picture, x, y, w, h);
        if (sBox.state == B_OPEN && sTalk.page + 1 < sTalk.pages && !(sBox.t & 8)) { /* more: a triangle */
            u8 *at = picture + WIDTH * (y + h - 6) + x + w - 10, c = SHADES[45 * 257 + 2 * gLevel + (sBox.sign != 0)], i, j;
            for (i = 0; i < 3; i++) for (j = i; j < 5 - i; j++) at[WIDTH * i + j] = c;
        }
    }
    sShade = dark;
}
void objects_box(u8 *picture) { /* what is behind the words; and where a cannon aims */
    u16 n;
    if (FILM->kind == FILM_END) for (n = 0; n < WIDTH * 11 / 2; n++) ((u16 *) picture)[n] = ((u16 *) (picture + WIDTH * (HEIGHT - 11)))[n] = 0xF0F0;    /* sEndCutsceneVp: an eighth above and below is black */
    if (sTalk.on) {
        box(picture);
        return;
    }
    if (gMarioState->action == ACT_IN_CANNON && sUsed.oAction == 1) {
        u8 *at = picture + WIDTH * (HEIGHT / 2) + WIDTH / 2;
        s16 i; /* render_hud_cannon_reticle: four dark triangles that point to the middle */
        for (n = 5; n < 9; n++) for (i = 5 - (s16) n; i <= (s16) n - 5; i++) {
            at[i * WIDTH + n] = sShade[at[i * WIDTH + n]]; at[i * WIDTH - (s16) n] = sShade[at[i * WIDTH - (s16) n]];
            at[i + (s16) (WIDTH * n)] = sShade[at[i + (s16) (WIDTH * n)]]; at[i - (s16) (WIDTH * n)] = sShade[at[i - (s16) (WIDTH * n)]];
        }
    }
}
/* the n-th string of text t: tools/dialogs.py */
const char *objects_name(u8 text, u8 n) { /* there until the next */
    const u8 *t = texts();
    u8 i = 0;
    t += ((const u16 *) t)[text];
    for (i = 0; i < 4; i++) sBoxAt[i] = t[2 + i];
    i = 0;
    for (t += 6; n; n--) while (*t++) {}
    while (i < 199 && (sFilled[i] = t[i])) i++;
    sFilled[i] = 0;
    texts_done();
    return sFilled;
}
void objects_letter(u8 *picture) { objects_shade(picture, sBoxAt[0], sBoxAt[1], sBoxAt[2], sBoxAt[3]); }        /* the letter's box, as long as no other text is there */
s16 objects_deep(void) { return gMarioState->waterLevel - WHOLE(gMarioState->pos[1]); }
const char *objects_text(void) { return sTalk.on || sFilming ? "" : 0; }      /* the game waits */

static u8 ready(u8 walks) { /* mario_can_talk */
    struct MarioState *m = gMarioState;
    s16 a;
    if (m->action & ACT_FLAG_IDLE) return 1;
    if (m->action != ACT_WALKING) return 0;
    if (walks) return 1;
    a = m->marioObj->header.gfx.animInfo.animID;
    return a == 0x80 || a == 0x7F || a == 0x6C;
}
static u8 can_talk(s16 dx, s16 dy, s16 dz, s16 r) { /* he stands before it */
    s16 d = turn_to(dz, dx) - gMarioState->faceAngle[1];
    return ready(1) && d >= -0x4000 && d <= 0x4000 && touches(dx, dy, dz, r + 37, 200);
}
static u8 star_here(s16 x, s16 y, s16 z, s16 row);
static s16 lid_of(void) { u16 i; for (i = 0; i < sCount; i++) if (sRows[i].kind == CANNON && sRows[i].a >= 0) return i; return -1; }
static void lid_off(u8 cannon) { if (gone(cannon)) return; show(sRows[cannon].a, 0); door_shown(sRows[sRows[cannon].a].param, 0); not_solid(sRows[cannon].a); }
static u8 folk_turns(u8 i, s16 by);
static u8 sTold FAR;               /* the cannons' Buddy has talked to him: level_state clears it */
static __attribute__((noinline)) void talker(u8 row, const struct Placed *p, s16 dx, s16 dy, s16 dz) { /* a sign, a Bob-omb Buddy, a Toad */
    static const u8 kNeeds[3] = { 12, 25, 35 };
    s16 n = p->a, lid = -1;
    sAtX = p->x; sAtZ = p->z;
    if (p->kind == SIGNPOST && p->param == 30 && sTime % 11 == 5 && sSaid != (s16) row + 1) sound_at(SND_BOBOMB_WALK, dx, dz);     /* he walks on the spot */
    u8 i = 3;
    if (p->kind == TOAD) {
        i = n == 82 ? 0 : n == 76 ? 1 : n == 83 ? 2 : 3;
        if (i < 3) { if (sGiven >> i & 1) n = 154 + i; else if (gStarCount < kNeeds[i] && sSaid != (s16) row + 1) i = 3; }
    } else if (n < 0) { lid = lid_of(); n = !sTold ? (gLevel == 0 ? 4 : 47) : gLevel == 0 ? 105 : 106; }      /* that they are open: only when he has said the other in this visit */
    if (sSaid != (s16) row + 1) {
        u8 sign = p->kind == SIGNPOST && p->param != 30;
        s16 r = sign ? 150 : p->kind == TOAD ? 80 : 100, d;
        if (!touches(dx, dy, dz, r + 37, sign ? 80 : p->kind == TOAD ? 100 : 60)) return;
        if (!sign) shoved(p->x, p->z, r + 27);      /* check_npc_talk */
        if (gMarioState->heldObj || (!ready(!sign) && !(gMarioState->input & INPUT_B_PRESSED && sNearTalk == (u16) (sTime - 1)))) return;     /* the button has made him punch by now */
        d = sign ? (s16) (p->yaw + 0x8000 - gMarioState->faceAngle[1]) : (s16) (turn_to(dz, dx) - gMarioState->faceAngle[1]);
        if (d > 0x4000 || d < -0x4000) return;
        if (sign) { d = (s16) turn_to(-dz, -dx) - (s16) p->yaw; if (d > 0x4000 || d < -0x4000) return; }     /* check_read_sign: he stands before it */
        sNearTalk = sTime;
        if (!(gMarioState->input & INPUT_B_PRESSED)) return;
        sSaid = row + 1; sTalk.done = 0; if (p->kind == SIGNPOST) sound_on(SND_READ_SIGN, 230);
    }
    if (p->kind == SIGNPOST && p->param == 30 && sTalk.done && sTalk.text >= 105 && sTalk.text <= 106) n = sTalk.text;     /* the one after the film */
    if (!say_as(n, p->kind == SIGNPOST && p->param != 30)) return;
    if (p->a < 0 && (n == 4 || n == 47)) sTold = 1;
    if (n < 105 && lid >= 0 && !gone(sRows[lid].a)) { /* and then he says that it is ready: lid_film_step */
        sLidless |= 1 << kMain[gLevel];
        film_begins();
        return;
    }
    sSaid = 0;
    if (i < 3 && !(sGiven >> i & 1)) { sGiven |= 1 << i; star_here(p->x, p->y + 160, p->z, p->b); }
}

/* A cannon rests 340 below its hole's edge. He falls into it, it comes up in 68 steps, swings round and leans over, and he aims: opened_cannon_act_0 to 6, the decomp's
   act_in_cannon. sIn: 1 + its row; sUp: the steps since then */
static u8 sUp FAR;
static s16 sPit FAR;                /* 1 + the row of the resting cannon that is drawn: level_state clears it */
static void pit(s16 row, u8 on) { sPit = on ? row + 1 : 0; }
/* over its hole's edge its mouth, 104 below that, is seen */
static u8 steep(const struct Placed *p) { s16 a = mag(gView.x - p->x) >> 1, b = mag(gView.z - p->z) >> 1, h = (gView.y - p->y) >> 1, d = a > b ? a + (b >> 1) : b + (a >> 1); return h > (d >> 1) + (d >> 4); }
static struct { u8 t; s16 lid; s32 eye[3], look[3], back[6]; } sFilm FAR;    /* the lid slides away: its row, the steps, the camera; t is cleared by lid_film */
/* The cannon that he is in, or that rests in its pit, and the lid that slides away; the rows behind the cannon's: its base, its barrel, the lid.
   What is still below the ground is drawn before the ground, what is above it afterwards, its corners moved up along it to the ground: sCut */
static s16 sCut[57][4] FAR;
static u8 cannon_drawn(void) { /* how many shapes */
    static s16 t[3][3];
    const struct Placed *p;
    struct Moving d;
    s16 row = sIn ? sIn - 1 : sPit - 1, x, y, z, i, *cut = sCut[0];
    u8 k, pass, n = 0, up = sIn ? sUp : 0;
    if (row < 0 || (sIn && sUp >= 120)) return 0;
    p = &sRows[row];
    x = p->x; z = p->z; y = p->y - 340 + 5 * (up < 68 ? up : 68);
    if (up && up < 72) { s16 q = up & 2 ? 1 : -1; if (up > 67) q *= 2; x += q; z += q; }
    render_parts();
    if (sFilming != 1 || sFilm.t >= 60) for (pass = 0; pass < 2; pass++) for (k = 0; k < 2; k++) {
        const struct Mesh *m = mesh_at(sRows[row + 1 + k].mesh);
        u8 below = y + m->box[1][0] < p->y, above = y + m->box[1][1] > p->y;
        if (pass ? !above : !below) continue;
        d.yaw = p->yaw; d.pitch = d.roll = 0; d.r = 0; d.turns = 0; d.mesh = m;
        if (up >= 74) d.yaw += (s16) ((s32) sine((up < 89 ? up - 74 : 15) * 0x400) * 0x4000 >> 15);
        if (up >= 98 && k) d.pitch = (s16) ((s32) sine((up < 114 ? up - 98 : 16) * 0x400) * 0x2000 >> 15);
        turned(&d);
        { u8 a, b; for (a = 0; a < 3; a++) for (b = 0; b < 3; b++) t[a][b] = d.axes[a][b]; }
        render_rot = d.rot;
        if (pass && below) {
            const s16 *v = (const s16 *) ((const u8 *) m + m->at_verts); s16 *to = cut;
            for (i = 0; i < m->verts; i++, v += 4, cut += 4) {
                s16 h = p->y - y - (d.pitch ? q15(v[0], t[0][1]) + q15(v[1], t[1][1]) + q15(v[2], t[2][1]) : v[1]);
                cut[0] = v[0]; cut[1] = v[1]; cut[2] = v[2]; cut[3] = 0;
                if (h > 0) cut[1] += d.pitch ? (s16) ((s32) h * 32767 / t[1][1]) : h;
            }
            render_actor_part(m, x, y, z, t, p->y + 60, to);
        } else render_actor_part(m, x, y, z, t, pass ? p->y + 60 : p->y - 60, 0);
        n++;
    }
    render_parts();
    if (sFilming == 1 && sFilm.t < 140) {
        u8 a = sFilm.t;
        render_actor_moved(toggles(sThings->clusters + sRows[p->a].param - 1), a < 90 ? 0 : (a - 90) * 4, a < 60 ? 0 : a < 90 ? -((a - 60) >> 1) : -15); n++;
    }
    return n;
}
/* The cannon on the mountain turns and shoots water bombs, which touch nothing: bhv_water_bomb_cannon_loop, bhv_bubble_cannon_barrel_loop, water_bomb_act_shot_from_cannon.
   row: 1 + its own, 0: he is far away; rest, wait: steps; back: how far its barrel is thrown back, by: how fast; fly: the bomb's steps left */
static NOINLINE s16 dist3(s16 dx, s16 dy, s16 dz);
static struct { s16 row, pitch, high, yaw, to, back, by, at[3], go[3]; u8 rest, wait, fly; } sGun FAR2;
static void gun(u8 row, const struct Placed *p, s16 far, s16 dx, s16 dz) {
    s16 d;
    if (!sGun.row) {
        if (far >= 2000) return;
        sGun.row = row + 1; sGun.pitch = sGun.high = 0x1C00; sGun.yaw = p->yaw; sGun.to = 0; sGun.back = sGun.by = 0; sGun.rest = sGun.wait = sGun.fly = 0;
    } else if (far > 2500) { sGun.row = 0; return; }
    if (sGun.rest) sGun.rest--;
    else {
        d = sGun.high - sGun.pitch; sGun.pitch += d > 0x80 ? 0x80 : d < -0x80 ? -0x80 : d;
        d = sGun.to - sGun.yaw; sGun.yaw += d > 0x100 ? 0x100 : d < -0x100 ? -0x100 : d;
        if (sGun.yaw == sGun.to) {
            if (sGun.wait) sGun.wait--;
            else {
                sound_at(SND_CANNON_SHOT, dx, dz);
                sGun.rest = 70; sGun.wait = 60;
                sGun.high = 0x1000 + 0x400 * (chance() & 3);
                sGun.to = p->yaw - 0x2000 + 0x1000 * (chance() % 5);
            }
        }
    }
    if (sGun.fly) { sGun.at[0] += sGun.go[0]; sGun.at[1] += sGun.go[1]; sGun.at[2] += sGun.go[2]; sGun.fly--; }
    sGun.back += sGun.by;
    if (sGun.back > 0) { d = -5 - sGun.by; sGun.by += d < -18 ? -18 : d; }
    else {
        sGun.back = 0;
        if (!sGun.rest) sGun.by = 0;
        else if (!sGun.by) {
            s16 flat_ = q15(100, sine(sGun.pitch));
            sGun.by = 35; sGun.fly = 100; if (far < 1500) gShake = 8;
            sGun.at[0] = p->x; sGun.at[1] = p->y; sGun.at[2] = p->z;
            sGun.go[0] = q15(flat_, sine(sGun.yaw)); sGun.go[1] = q15(100, cosine(sGun.pitch)); sGun.go[2] = q15(flat_, cosine(sGun.yaw));
            bit(0, B_BUBBLE, p->x, p->y + 236, p->z, sGun.go[0] / 5, 0, sGun.go[2] / 5, 512)->t = 20;
        }
    }
}
static u8 gun_drawn(void) {
    static s16 t[3][3];
    const struct Placed *p = &sRows[sGun.row - 1];
    struct Moving d;
    u8 a, b;
    d.yaw = sGun.yaw; d.pitch = sGun.pitch; d.roll = 0; d.r = 0; d.turns = 0; d.mesh = mesh_at(sRows[sGun.row].mesh);
    turned(&d);
    for (a = 0; a < 3; a++) for (b = 0; b < 3; b++) t[a][b] = d.axes[a][b];
    render_rot = d.rot;
    render_parts();
    render_actor_part(d.mesh, p->x - q15(sGun.back, t[1][0]), p->y - q15(sGun.back, t[1][1]), p->z - q15(sGun.back, t[1][2]), t, p->y + 60, 0);
    render_parts();
    if (sGun.fly && sGun.fly < 99) render_actor_flat(sGun.at[0], sGun.at[1] + 32, sGun.at[2], SHAPE_BOMB, sGun.fly > 95 ? 130 : 205, 0);
    return 1;
}
static void raise_begins(void), raise_step(void);
static void cannon(u8 row, const struct Placed *p, s16 dx, s16 dy, s16 dz) {
    struct MarioState *m = gMarioState;
    if (!sIn && p->b >= 0 && (p->a < 0 || gone(p->a))) { u8 on = mag(dx) < 500 && mag(dz) < 500 && steep(p); if (on ? sPit != row + 1 : sPit == row + 1) pit(row, on); }
    if (p->a == -2) gun(row, p, dist3(dx, dy, dz), dx, dz);
    if (p->b < 0 && dy < 300 && dy > -300) away_from(p->x, p->z, 220);      /* the one that shoots water bombs */
    if (sIn || p->b < 0 || (p->a >= 0 && !gone(p->a)) || (m->action & ACT_GROUP_MASK) == ACT_GROUP_CUTSCENE || !touches(dx, dy - 340, dz, 187, 150)) return;
    mario_stop_riding_and_holding(m);
    use(row, p->x, p->y - 340, p->z, p->b << 8);
    sUsed.oMoveAnglePitch = 0; sUsed.oMoveAngleYaw = p->b << 8; sUsed.oAction = 0;
    m->interactObj = m->usedObj = &sUsed;
    sIn = row + 1; sUp = 0; sPit = 0; raise_begins();
    set_mario_action(m, ACT_IN_CANNON, 0);
}
static void cannon_step(void) {
    struct MarioState *m = gMarioState;
    if (!sIn) return;
    if (m->action != ACT_IN_CANNON) { if (m->action == ACT_SHOT_FROM_CANNON) { sound_on(SND_CANNON_SHOT, 250); } sIn = 0; return; }
    if (sUp >= 131) return;
    if (sUp < 122) raise_step();
    if (sUp == 70) gShake = 12;
    if (sUp == 0) sound_on(SND_CANNON1, 240);
    if (sUp == 68) sound_on(SND_CANNON2, 240);
    if (sUp == 94) sound_on(SND_CANNON3, 240);
    if (++sUp == 120) { sUsed.oMoveAngleYaw += (s16) ((s32) sine(15 * 0x400) * 0x4000 >> 15); sUsed.oMoveAnglePitch = 0x2000; sUsed.oAction = 1; }
}
/* vec3f_get_dist_and_angle and its inverse, of 16.16 */
static NOINLINE void polar(const s32 *from, const s32 *to, s32 *d, s16 *pitch, u16 *yaw) {
    f32 v[3], h;
    u8 i, n = 0;
    for (i = 0; i < 3; i++) RAW(v[i]) = (to[i] >> 1) - (from[i] >> 1);
    while (v[0] > 90.0f || v[0] < -90.0f || v[1] > 90.0f || v[1] < -90.0f || v[2] > 90.0f || v[2] < -90.0f) { for (i = 0; i < 3; i++) RAW(v[i]) >>= 1; n++; }
    h = sqrtf(v[0] * v[0] + v[2] * v[2]);
    *yaw = turn_to(v[2], v[0]); *pitch = turn_to(h, v[1]);
    h = sqrtf(h * h + v[1] * v[1]);
    *d = RAW(h) << (n + 1);
}
static NOINLINE void at_polar(s32 *to, const s32 *from, s32 d, s16 pitch, u16 yaw) {
    s32 h = scaled(d, cosine(pitch));
    to[0] = from[0] + scaled(h, sine(yaw)); to[1] = from[1] + scaled(d, sine(pitch)); to[2] = from[2] + scaled(h, cosine(yaw));
}
static void looks(const s32 *eye, const s32 *at) {
    s32 d; s16 pitch;
    u16 yaw;
    polar(at, eye, &d, &pitch, &yaw);
    gView.x = eye[0] >> 16; gView.y = eye[1] >> 16; gView.z = eye[2] >> 16; gView.yaw = yaw; gView.pitch = pitch;
}
/* cutscene_enter_cannon_raise: from where the camera was, round it, nearer and lower */
static struct { s32 d, eye[3], look[3]; s16 pitch, up; u16 yaw; } sRaise FAR;
static NOINLINE void raise_begins(void) {
    s32 from[3], to[3];
    from[0] = (s32) sUsed.oPosX << 16; from[1] = (s32) sUsed.oPosY << 16; from[2] = (s32) sUsed.oPosZ << 16;
    to[0] = (s32) gView.x << 16; to[1] = (s32) gView.y << 16; to[2] = (s32) gView.z << 16;
    polar(from, to, &sRaise.d, &sRaise.pitch, &sRaise.yaw);
    sRaise.up = 0;
    { u8 i; for (i = 0; i < 3; i++) { sRaise.eye[i] = to[i]; sRaise.look[i] = from[i]; } }
}
static NOINLINE void raise_step(void) {
    s32 at[3];
    s16 up = 5 * (sUp < 68 ? sUp : 68), k = sUp < 98 ? 0 : sUp < 114 ? sUp - 98 : 16;
    struct Surface *s;
    f32 fx, fy, fz;
    at[0] = (s32) sUsed.oPosX << 16; at[1] = (s32) sUsed.oPosY + up << 16; at[2] = (s32) sUsed.oPosZ << 16;
    slow_to(&sRaise.pitch, 0, 0x80);
    at_polar(sRaise.eye, at, sRaise.d, sRaise.pitch, sRaise.yaw);
    if (sRaise.d < 395L << 16) sRaise.d += 5L << 16; else if (sRaise.d > 405L << 16) sRaise.d -= 5L << 16; else sRaise.d = 400L << 16;
    sRaise.yaw += 0x40; sRaise.up += 2; sRaise.eye[1] += (s32) sRaise.up << 16;
    k = (s16) ((s32) sine(k * 0x400) * 0x2000 >> 15);       /* how far it leans */
    at_polar(sRaise.look, at, 100L << 16, 0x4000 - k, sUsed.oMoveAngleYaw + (sUp < 74 ? 0 : (s16) ((s32) sine((sUp < 89 ? sUp - 74 : 15) * 0x400) * 0x4000 >> 15)));
    RAW(fx) = sRaise.eye[0]; RAW(fy) = sRaise.eye[1] + (500L << 16); RAW(fz) = sRaise.eye[2];
    fy = find_floor(fx, fy, fz, &s);
    if (s && sRaise.eye[1] < RAW(fy) + (100L << 16)) sRaise.eye[1] = RAW(fy) + (100L << 16);
}
u16 objects_aim(void) { return sIn && sUp >= 122 && sUp < 130 ? (130 - sUp) * 100 : 0; }
/* after game_camera_place: 1: the camera is ours */
int objects_view(void) {
    if (film_view()) return 1;
    if (paintings() && paint_view()) return 1;
    if (!sFilming && !sIn) return 0;
    if (sFilming) { looks(sFilm.eye, sFilm.look); return 1; }
    if (!sIn || sUp >= 122 || gMarioState->action != ACT_IN_CANNON) return 0;
    looks(sRaise.eye, sRaise.look);
    if (gShake) { u8 k = 12 - gShake; if (k & 1) gView.pitch += (k & 2 ? -1 : 1) * (0x60 - 8 * k); }
    return 1;
}
static void objects_reach(u8 quarters) { /* 0: as it was set */
#ifndef ON_PC
    if (!quarters) { menu_loaded(); return; }
#endif
    render_texture_reach(gLevel, quarters ? quarters : 4);
}
static NOINLINE void film_from(u8 which) {
    u8 k;
    sFilming = which; sFilm.t = 0;
    for (k = 0; k < 3; k++) sFilm.eye[k] = (s32) (k == 0 ? gView.x : k == 1 ? gView.y : gView.z) << 16;
    sFilm.look[0] = (s32) mx << 16; sFilm.look[1] = (s32) (my + 125) << 16; sFilm.look[2] = (s32) mz << 16;
    for (k = 0; k < 3; k++) { sFilm.back[k] = sFilm.eye[k]; sFilm.back[k + 3] = sFilm.look[k]; }
}
static void film_begins(void) { /* of the nearest lid */
    s16 d = 32767, i;
    sFilm.lid = -1;
    for (i = 0; i < (s16) sCount; i++) if (sRows[i].kind == CANNON && sRows[i].a >= 0) {
        s16 a = mag((sRows[i].x >> 2) - (mx >> 2)) + mag((sRows[i].z >> 2) - (mz >> 2));
        if (a < d) { d = a; sFilm.lid = i; }
    }
    if (sFilm.lid < 0) return;
    film_from(1);
    door_shown(sRows[sRows[sFilm.lid].a].param, 0);
    pit(sFilm.lid, 1); objects_reach(255);        /* the game waits: time enough for textures everywhere */
}
static void lid_film_step(void) { /* cutscene_prepare_cannon, cannon_door_act_opening */
    const struct Placed *p = &sRows[sFilm.lid];
    u8 t = ++sFilm.t, i, n = t < 171 ? 171 - t : 1;
    s32 lid[3], d, e;
    s16 pitch, tilt;
    u16 yaw, turn;
    lid[0] = (s32) p->x << 16; lid[1] = (s32) p->y << 16; lid[2] = (s32) p->z << 16;
    if (t < 141) { /* cutscene_goto_cvar_pos */
        s32 look[3];
        polar(lid, sFilm.eye, &d, &pitch, &yaw);
        for (i = 0; i < 3; i++) look[i] = sFilm.look[i];
        if (d > 8000L << 16) { d = 1200L << 16; pitch = 0x2000; for (i = 0; i < 3; i++) look[i] = lid[i]; if (gLevel == 20) yaw = turn_to(p->z, p->x); }
        else {
            s32 far; s16 a; u16 b;
            polar(sFilm.eye, look, &e, &tilt, &turn); polar(sFilm.eye, lid, &far, &a, &b);
            e += (far - e) / 10; tilt += (s16) (a - tilt) / 15; turn += (s16) (b - turn) / 15;
            at_polar(look, sFilm.eye, e, tilt, turn);
        }
        d += ((300L << 16) - d) / 20; pitch += (0x2000 - pitch) / 32;
        at_polar(sFilm.eye, lid, d, pitch, yaw);
        for (i = 0; i < 3; i++) sFilm.look[i] = look[i];
        if (t == 60) sound_on(SND_CANNON_UP, 240);
        if (t == 140) { u16 k; for (k = 0; k < sCount; k++) if (sRows[k].kind == CANNON && sRows[k].a >= 0) lid_off(k); }
        return;
    }
    if (t == 141) polar(sFilm.eye, sFilm.back, &d, &pitch, &yaw); else d = 0;
    if (d > 8000L << 16) n = 1;
    for (i = 0; i < 3; i++) { sFilm.eye[i] += (sFilm.back[i] - sFilm.eye[i]) / n; sFilm.look[i] += (sFilm.back[i + 3] - sFilm.look[i]) / n; }
    if (t < 171) return;
    sFilming = 0; sPit = 0; objects_reach(0);
    if (sSaid) { u8 text = gLevel == 0 ? 105 : 106; talk_begins(text, 0); sound_on(voice(text), 220); }
}

/* ---------- a star flies to its place. sFilming 2: out of what was beaten, 3: of the red coins or the secrets, there the camera goes to it */
static struct Enemy *foe_new(u8 kind, s16 x, s16 y, s16 z, u16 yaw);
static struct Enemy *sFlier;
#if defined(SCRIPT) || defined(ON_PC) || defined(MARKS) || defined(TOUR)
static u8 sFilms;                                       /* only the scripts that say so wait for it: 1 @ 32767 ACT STARS 1 */
void objects_films(u8 how) { sFilms = how & 1; KEPT->speed = how >> 1 & 3; if (how & 8) sKeys |= 3; }
#else
#define sFilms 1
#endif
static NOINLINE u8 star_flies(s16 row, u8 red, s16 x, s16 y, s16 z) { /* 0: it is not to, or there is no room */
    struct Enemy *e;
    if (!sFilms || sFilming || !(e = foe_new(LOOSE, x, y, z, 0))) return 0;
    sFlier = e; e->scale = 256; e->vy = 0; e->timer = 0; e->run = x; e->jump = y; e->falls = z;
    film_from(red ? 3 : 2); sFilm.lid = row; objects_reach(255);
    return 1;
}
static void star_film(void) {
    struct Enemy *e = sFlier;
    const struct Placed *p = &sRows[sFilm.lid];
    u8 t = ++sFilm.t, i;
    s32 at[3], home[3];
    if (t > 200) { /* the camera goes back */
        for (i = 0; i < 3; i++) sFilm.look[i] += (sFilm.back[i + 3] - sFilm.look[i]) / (216 - t);
        if (t < 215) return;
        goto end;
    }
    if (e->on == 0) { t = 200; goto over; }
    if (t < 23) { e->y = (s32) e->jump << 16; e->wall = 0; }
    home[0] = (s32) p->x << 16; home[1] = (s32) p->y << 16; home[2] = (s32) p->z << 16;
    if (t > 22 && t < 54) {
        u8 k = t - 23;
        s16 n = k + 1, y = e->jump + mul_32(p->y - e->jump, n) / 30 + q15(400, sine((u16) k * 1092));
        e->x = (s32) (e->run + mul_32(p->x - e->run, n) / 30) << 16; e->y = (s32) y << 16; e->z = (s32) (e->falls + mul_32(p->z - e->falls, n) / 30) << 16;
        sound_on(SND_STAR_HUM, 200);
        if (k == 30) jingle(SND_JINGLE_APPEARS);
    } else if (t >= 54 && !e->wall) {
        u8 k = t - 54;
        e->y += (s32) (k < 20 ? 20 - k : -10) << 16; sound_on(SND_STAR_HUM, 200);
        if (e->y < home[1]) { e->y = home[1]; e->wall = 1; sound_on(SND_STAR_APPEARS, 255); }
    } else if (e->wall && ++e->wall > 21) { t = 200; goto over; }
    if (!e->wall && t > 22) sparkle(e->x >> 16, e->y >> 16, e->z >> 16);
    at[0] = e->x; at[1] = e->y; at[2] = e->z;
    if (sFilming == 2) { at[1] += 50L << 16; for (i = 0; i < 3; i++) sFilm.look[i] += (at[i] - sFilm.look[i]) / 10; return; }
    if (t == 31) { /* cutscene_red_coin_star_warp */
        s32 d; s16 pitch; u16 from = turn_to(sFilm.eye[2] / 65536 - p->z, sFilm.eye[0] / 65536 - p->x), yaw = turn_to(mz - p->z, mx - p->x);
        yaw += mag((s16) (yaw - from + 0x4000)) < mag((s16) (yaw - from - 0x4000)) ? 0x4000 : -0x4000;
        at_polar(sFilm.eye, home, 557L << 16, 0x1000, yaw);     /* 400 at 60 degrees */
    }
    for (i = 0; i < 3; i += 2) sFilm.look[i] += (at[i] - sFilm.look[i]) / 100 * 15;
    if (t < 31) sFilm.look[1] += (at[1] - sFilm.look[1]) / 10; else sFilm.look[1] = home[1] + (at[1] - home[1]) / 5 * 4;
    return;
over:
    e->on = 0; show(sFilm.lid, 1); sFilm.t = t;
    if (sFilming == 2) return;
end:
    sFilming = 0; objects_reach(0);
}

/* ---------- the key in the door: act_unlocking_key_door, cutscene_unlock_key_door, bhv_bowser_key_unlock_door_loop. sFilming 4: nothing waits */
static void key_begins(const struct Placed *p, u16 turn) {
    struct Kept *q = KEPT;
    q->key[3] = p->yaw + turn; q->key[1] = my;      /* where he will stand */
    q->key[0] = p->x + q15(75, cosine(p->yaw)); q->key[2] = p->z + q15(75, sine(p->yaw));
    q->high = 104L << 16;
    film_from(4);
}
static void key_place(s32 *to, s16 x, s32 y, s16 z) { /* from him on, turned as he is */
    const s16 *k = KEPT->key;
    s16 s = sine(k[3]), c = cosine(k[3]);
    to[0] = (s32) (k[0] + q15(x, c) + q15(z, s)) << 16; to[1] = ((s32) k[1] << 16) + y; to[2] = (s32) (k[2] + q15(z, c) - q15(x, s)) << 16;
}
static void key_film(void) {
    struct Kept *q = KEPT;
    u8 t = ++sFilm.t, i;
    s32 eye[3], look[3];
    if (t < 124) {
        key_place(eye, -206, 108L << 16, -234); key_place(look, 48, q->high, 193);      /* offset_rotated turns z round */
        if (t >= 70 && t <= 110) q->high += ((140L << 16) - q->high) / 100 * 7;
    } else for (i = 0; i < 3; i++) { eye[i] = sFilm.back[i]; look[i] = sFilm.back[i + 3]; }
    for (i = 0; i < 3; i++) { sFilm.eye[i] += (eye[i] - sFilm.eye[i]) / 10; sFilm.look[i] += (look[i] - sFilm.look[i]) / 10; }
    if (t >= 160 && gMarioState->action != ACT_UNLOCKING_KEY_DOOR) sFilming = 0;
}
static void key_drawn(void) { /* bowser_key_seg3_anim_unlock_door, each second step of it */
    static const s8 kKey[24][3] = { { -6, 60, -98 }, { -6, 60, -98 }, { -6, 60, -94 }, { -6, 60, -90 }, { -6, 60, -88 }, { -14, 65, -88 }, { -29, 78, -88 }, { -43, 89, -91 }, { -48, 96, -100 }, { -52, 97, -109 }, { -54, 91, -113 }, { -56, 83, -116 },
        { -58, 74, -118 }, { -58, 65, -118 }, { -54, 54, -109 }, { -48, 44, -97 }, { -46, 40, -93 }, { -48, 54, -100 }, { -37, 105, -116 }, { -24, 96, -115 }, { -13, 123, -89 }, { -3, 127, -56 }, { 1, 127, -43 }, { 0, 127, -49 } };
    s16 f = gMarioState->marioObj->header.gfx.animInfo.animFrame, size;
    const s8 *k;
    s32 at[3];
    if (gMarioState->action != ACT_UNLOCKING_KEY_DOOR || f < 38) return;
    size = f < 49 ? 51 : f < 58 ? 51 + (f - 53) * 30 : 270; if (size < 60) size = 60;
    k = kKey[f >= 84 ? 23 : (f - 38) >> 1];
    key_place(at, k[0], (s32) (k[1] + (f >= 76 ? 64 : 0)) << 16, k[2]);
    render_actor_flat(at[0] >> 16, at[1] >> 16, at[2] >> 16, SHAPE_KEY, size >> 2, 0);     /* its middle is there */
}
