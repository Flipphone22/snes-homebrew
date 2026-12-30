/* The last star, the ending and the credits: part of objects.c. Mario's own code is the decomp's (mario_actions_cutscene.c: act_jumbo_star_cutscene, act_end_peach_cutscene,
   act_credits_cutscene, act_end_waving_cutscene); here is what it calls (weak in src/stubs.c), the cameras (camera.c: cutscene_grand_star, cutscene_ending_*, cutscene_credits,
   cutscene_end_waving), Peach and the Toads, and level_update.c's way through the credits. Tables: tools/ending.py; pictures: tools/cutouts.py, princess() */
#include "ending.h"
#include "intro.h"
#include "level_update.h"
#include "seq_ids.h"
extern u8 gOver;
#ifdef ON_PC
static struct Film sFilmed;
struct Film *film_now(void) { return &sFilmed; }
static struct Object sCast[3];
#else
#define sCast ((struct Object *) 0x43F880)      /* the end of the castle grounds' place: tools/squeeze.c leaves it free */
typedef char room_for_the_cast[sizeof(struct Object) * 3 <= 0x780 ? 1 : -1];
#endif
static s16 sLeaf[3][3];         /* in bank 40, for render_actor_mesh: objects.c, leaf */
#define F FILM
/* Lakitu with his camera, in the opening and when they wave; the pipe */
struct Guide { f32 pos[3], along, off, fast; u16 t, swing, by, yaw, face; s16 pitch; u8 on, segment, pipe, faded; };
#ifdef ON_PC
static struct Guide sGuide_;
#define GUIDE (&sGuide_)
#else
#define GUIDE ((struct Guide *) (sCast + 3))
typedef char room_for_the_guide[sizeof(struct Object) * 3 + sizeof(struct Guide) <= 0x780 ? 1 : -1];
#endif
enum { PEACH_FLOATS = 395, PEACH_CLOSE = 411, PEACH_WAKES = 413, PEACH_TALKS = 420, PEACH_KISSES = 426, PEACH_CAKE = 433, PEACH_WAVES = 440, TOAD_WAVES = 445 };
static const struct Point kWindowFrom[] = { END_WINDOW_FROM }, kWindowTo[] = { END_WINDOW_TO }, kDescent[] = { END_DESCENT }, kRunFrom[] = { END_RUN_FROM }, kRunTo[] = { END_RUN_TO }, kUp[] = { END_UP }, kSky[] = { END_SKY },
    kWaveFrom[] = { END_WAVE_FROM }, kWaveTo[] = { END_WAVE_TO };
static const struct Point kFlyFrom[] = { INTRO_FLY_FROM }, kFlyTo[] = { INTRO_FLY_TO }, kPipeFrom[] = { INTRO_PIPE_FROM }, kPipeTo[] = { INTRO_PIPE_TO }, kGuideAt[] = { INTRO_GUIDE_AT }, kGuideLooks[] = { INTRO_GUIDE_LOOKS };
const struct Point kCreditFrom[] = CREDIT_FROM, kCreditTo[] = CREDIT_TO;
static const struct CreditsEntry kCredits[] = CREDITS;         /* levelNum and areaIndex are ours: the area, and where its camera begins */
static const char *const kPages[] = CREDIT_PAGES, *const kSays[] = PEACH_SAYS;
#define LAST_CREDIT (sizeof kCredits / sizeof *kCredits - 1)

/* ---------- a camera's way ---------- */
static NOINLINE void on_spline(const struct Point *p, f32 *to) { /* evaluate_cubic_spline */
    f32 u = F->along, v = 1.0f - u, b0 = v * v * v / 6.0f, b1 = u * u * u / 2.0f - u * u + 0.6666667f, b3 = u * u * u / 6.0f, b2 = 1.0f - b0 - b1 - b3;
    p += F->segment;
    to[0] = (b0 * p[0].x + b1 * p[1].x + b2 * p[2].x + b3 * p[3].x);
    to[1] = (b0 * p[0].y + b1 * p[1].y + b2 * p[2].y + b3 * p[3].y);
    to[2] = (b0 * p[0].z + b1 * p[1].z + b2 * p[2].z + b3 * p[3].z);
}
NOINLINE u8 film_way(const struct Point *from, const struct Point *to) { /* move_point_along_spline: the last one's speeds count. 1: at its end */
    f32 a = 0.0f, b = 0.0f;
    if (from) on_spline(from, F->eye);
    if (to) on_spline(to, F->look); else to = from;
    if (to[F->segment + 1].speed) a = 1.0f / to[F->segment + 1].speed;
    if (to[F->segment + 2].speed) b = 1.0f / to[F->segment + 2].speed;
    F->along += (b - a) * F->along + a;
    if (F->along >= 1.0f) { F->along -= 1.0f; F->segment++; if (to[F->segment + 3].index == -1) { F->segment = 0; return 1; } }
    return 0;
}
static void way_again(void) { F->segment = 0; F->along = 0.0f; }
static NOINLINE void put3(f32 *p, s16 x, s16 y, s16 z) { p[0] = x; p[1] = y; p[2] = z; }
static NOINLINE void eases(f32 *p, f32 to, u16 part) { RAW(*p) += (RAW(to) - RAW(*p)) / 256 * (s32) part; }        /* approach_f32_asymptotic; part: of 256 */
static NOINLINE void goes(f32 *p, f32 to, f32 by) { if (*p < to) { *p += by; if (*p > to) *p = to; } else { *p -= by; if (*p < to) *p = to; } }     /* camera_approach_f32_symmetric */
static NOINLINE void off_him(f32 *to, const f32 *d) { /* offset_rotated, with his yaw */
    struct MarioState *m = gMarioState;
    s16 s = sine(m->faceAngle[1]), c = cosine(m->faceAngle[1]);
    RAW(to[0]) = RAW(m->pos[0]) + scaled(RAW(d[0]), c) - scaled(RAW(d[2]), s);
    to[1] = m->pos[1] + d[1];
    RAW(to[2]) = RAW(m->pos[2]) - scaled(RAW(d[2]), c) - scaled(RAW(d[0]), s);
}

void film_new(void) { F->kind = F->star = F->cast = 0; F->shrunk = 255; film_window(0); F->fov = 45 * 256; }
void film_starts(u8 kind) {
    F->kind = kind; F->t = 0; F->shot = 0; F->said = 0; F->fov = 45 * 256;
    F->star = F->cast = 0;
    GUIDE->on = GUIDE->pipe = GUIDE->faded = 0;
    if (kind == FILM_STAR) { put3(F->eye, gView.x, gView.y, gView.z); put3(F->look, mx, my + 125, mz); }
    way_again();
}
void film_ends(void) {
    if (!F->kind) return;
    F->kind = 0; F->fov = 45 * 256; film_window(0);
    song_softer(8, 0);
    film_words(0);
#ifndef ON_PC
    menu_icons = 1; HUD_REQ = HUD_REQ + 1;
#endif
}

void film_window(u8 less) { /* act_credits_cutscene's sEndCutsceneVp, of 256 x 184 points here; less: up to 40 of 100 */
    u8 how = kCredits[F->entry].unk02;
    s16 w = 256 - (u16) (less * 82) / 32, h = 184 - (u16) (less * 59) / 32, dx = (less * 23) / 32, dy = (less * 39) / 64;
    if (F->shrunk == less) return;
    F->shrunk = less;
    F->seen[0] = F->seen[1] = 12800 / (100 - less);
    F->seen[2] = -(128 + (how & 0x10 ? dx : -dx) - w / 2);
    F->seen[3] = -(20 + 92 + (how & 0x20 ? dy : -dy) - h / 2);
}
#if defined(ON_PC)
void film_words(const char *page) {}
void film_fades(u8 into, u8 time) {}
#endif

/* ---------- what Mario's code calls ---------- */
struct Object *spawn_object_abs_with_rot(struct Object *parent, s16 unused, u32 model, const BehaviorScript *what, s16 x, s16 y, s16 z, s16 pitch, s16 yaw, s16 roll) {
    struct Object *o = sCast;
    if (F->kind == FILM_INTRO && model == MODEL_CASTLE_GROUNDS_WARP_PIPE) { GUIDE->pipe = 1; o->oPosY = y; return o; }
    if (F->kind != FILM_END && F->kind != FILM_WAVE) return parent;
    if (model == MODEL_NONE) { bit(0, B_GLINT, x + about(50), y + about(50), z + about(50), 0, 0, 0, 256); return o; }     /* generate_yellow_sparkles */
    if (model == MODEL_STAR) F->star = 1;
    else { if (model == MODEL_TOAD) o += x > 0 ? 1 : 2; F->cast = 1; }
    o->oPosX = x; o->oPosY = y; o->oPosZ = z; o->oFaceAngleYaw = 0; o->oOpacity = 255;
    o->header.gfx.pos[0] = x; o->header.gfx.pos[1] = y; o->header.gfx.pos[2] = z;
    o->header.gfx.angle[0] = o->header.gfx.angle[1] = o->header.gfx.angle[2] = 0;
    F->anim[o - sCast] = 255;
    return o;
}
void obj_mark_for_deletion(struct Object *o) { if (F->kind == FILM_INTRO) GUIDE->pipe = 0; if (F->kind == FILM_END) F->star = 0; }
void cur_obj_init_animation_with_sound(s32 anim) {
    u8 k = gCurrentObject - sCast;
    static const u8 kLast[2][12] = { { 99, 99, 99, 99, 99, 99, 99, 99, 49, 85, 135, 49 }, { 99, 111, 99, 111, 58, 58, 25, 25 } };
    static const u16 kLoops[2] = { 1 << 4 | 1 << 11, 0xF0 };
    if (k > 2) return;
    if (F->anim[k] != anim) { F->anim[k] = anim; F->frame[k] = 0; }
    else if (F->frame[k] < kLast[k != 0][anim]) F->frame[k]++;
    else if (kLoops[k != 0] >> anim & 1) F->frame[k] = 0;
    F->last = F->frame[k] + 1 >= kLast[k != 0][anim];
}
s32 cur_obj_check_if_near_animation_end(void) { return F->last; }
void play_cutscene_music(u16 seq) {
    seq &= 0xFF;
    song(seq == SEQ_EVENT_CUTSCENE_ENDING ? SONG_ENDING : seq == SEQ_EVENT_CUTSCENE_CREDITS ? SONG_CREDITS : SONG_VICTORY);
}
void seq_player_lower_volume(u8 player, u16 time, u8 part) { song_softer(8, 1); }
void seq_player_unlower_volume(u8 player, u16 time) { song_softer(8, 0); }
void set_cutscene_message(s16 x, s16 y, s16 n, s16 time) { film_words(kSays[n]); F->said = time + 8; }
void play_transition(s16 type, s16 time, u8 red, u8 green, u8 blue) { film_fades(type & 1, time); }
void bhv_end_peach_loop(void);
void bhv_end_toad_loop(void);

/* ---------- the cameras ---------- */
static NOINLINE void star_shot(void) { /* cutscene_grand_star: 360 steps, then cutscene_grand_star_fly */
    struct MarioState *m = gMarioState;
    f32 *near_ = F->a, *aim = F->b, goal[3], d[3];
    u16 t = F->t;
    u8 i;
    if (t < 360) {
        if (t < 110) { /* in front of him: 600 away, and round */
            s32 r, most; s16 up, to_up; u16 yaw, to_yaw;
            put3(d, 0, 150, -600);
            if (!t) { off_him(near_, d); near_[1] = 457.0f; }
            polar((s32 *) m->pos, (s32 *) near_, &most, &to_up, &to_yaw);
            polar((s32 *) m->pos, (s32 *) F->eye, &r, &up, &yaw);
            r += (most - r) / 10; up += (s16) (to_up - up) / 32; yaw += (s16) (to_yaw + 0x1200 - yaw) / 20;
            at_polar((s32 *) F->eye, (const s32 *) m->pos, r, up, yaw);
        }
        if (t == 110) { F->yaw = m->faceAngle[1]; put3(near_, 0, 0, 0); }
        if (t >= 110) {
            s16 s = sine(F->yaw), c = cosine(F->yaw);
            if (t < 160) { goes(&near_[2], -40.0f, 2.0f); near_[0] = 5.0f; }
            else { goes(&near_[2], 0.0f, 2.0f); near_[0] = 0.0f; eases(&F->eye[0], m->pos[0], 3); eases(&F->eye[2], m->pos[2], 3); }
            RAW(F->eye[0]) += scaled(RAW(near_[0]), c) - scaled(RAW(near_[2]), s);
            RAW(F->eye[2]) -= scaled(RAW(near_[2]), c) + scaled(RAW(near_[0]), s);
        }
        eases(&F->look[0], m->pos[0], 128); eases(&F->look[1], (m->pos[1] - 307.0f) * 0.5f + 407.0f, 205); eases(&F->look[2], m->pos[2], 128);
        return;
    }
    if (t == 360) { put3(near_, 0, 0, 0); put3(aim, 0, 0, 0); aim[1] = F->look[1] - m->pos[1]; F->along = 0.0f; F->fast = 0.0f; }
    if (t <= 500) {
        eases(&near_[0], -600.0f, 13); eases(&near_[2], -400.0f, 13); eases(&near_[1], 0.0f, 13);
        goes(&aim[1], 0.0f, 2.0f); goes(&aim[2], -200.0f, 6.0f);
    } else {
        f32 v;
        goes(&F->along, 15.0f, 0.1f); v = F->along;
        goes(&near_[0], -2000.0f, v); goes(&near_[1], 1200.0f, v / 10.0f); goes(&near_[2], 1000.0f, v / 10.0f);
        goes(&aim[0], 0.0f, v); goes(&aim[1], 1200.0f, v * 0.5f); goes(&aim[2], 1000.0f, v * 0.6666667f);
    }
    goes(&F->fast, 90.0f, 2.5f);
    off_him(goal, near_);
    {
        s32 r; s16 up; u16 yaw;
        polar((s32 *) goal, (s32 *) F->eye, &r, &up, &yaw);
        r = r > RAW(F->fast) ? r - RAW(F->fast) : 0;
        at_polar((s32 *) F->eye, (const s32 *) goal, r, up, yaw);
    }
    for (i = 0; i < 3; i++) eases(&F->eye[i], goal[i], 3);
    off_him(goal, aim);
    eases(&F->look[0], goal[0], 128); eases(&F->look[1], goal[1], 205); eases(&F->look[2], goal[2], 128);
}
static NOINLINE void birds_go(u8 how) { /* bhv_intro_scene_loop, end_birds_1 and _2: from the camera */
    static const s16 kFrom[][5] = { /* across, up, on, how steep, how fast */ { 0, 205, 500, 0x1000, 25 }, { -100, 300, 500, 0x800, 25 }, { 100, -200, 800, 0, 45 }, { -80, 300, 350, 0x1800, 35 }, { -400, -200, 800, 0, 45 },
        { 50, 205, 500, 0x1000, 35 }, { 0, 285, 800, 0x1800, 35 },
        { -100, -100, -700, 0, 30 }, { -250, 255, -200, 0, 30 }, { -100, 155, -600, 0, 38 }, { 250, 200, -1200, 0, 30 }, { -250, 255, -700, 0, 30 } };
    static const u8 kWhich[4] = { 0, 5, 7, 12 };
    u8 i;
    sound_on(SND_BIRDS_FLY_AWAY, 230);
    for (i = kWhich[how]; i < kWhich[how + 1]; i++) {
        const s16 *q = kFrom[i];
        s16 x = WHOLE(F->eye[0]) + q[0], y = WHOLE(F->eye[1]) + q[1] - (F->t > 700 ? 150 : 0), z = WHOLE(F->eye[2]) + q[2], v = q[4];
        s32 r; s16 up; u16 yaw; s32 to[3], from[3];
        if (how < 2) { to[0] = -554L << 16; to[1] = 3044L << 16; to[2] = -1314L << 16; }       /* to a point above the castle */
        else { u16 a = gView.yaw + 0x8000 + 0x1000; to[0] = (s32) (x + q15(4000, sine(a))) << 16; to[1] = (s32) (y + 500) << 16; to[2] = (s32) (z + q15(4000, cosine(a))) << 16; }
        from[0] = (s32) x << 16; from[1] = (s32) y << 16; from[2] = (s32) z << 16;
        polar(from, to, &r, &up, &yaw);
        bit(0, B_BIRD, x, y, z, q15(q15(v, cosine(up)), sine(yaw)), q15(v, sine(up)), q15(q15(v, cosine(up)), cosine(yaw)), 180);
    }
}
static NOINLINE void end_shot(void) { /* sCutsceneEnding */
    static const u16 kSteps[] = END_SHOTS;
    struct MarioState *m = gMarioState;
    u16 t = F->t;
    f32 high = sCast[0].oPosY;
    if (F->fov != 45 * 256 && F->fov < 45 * 256) F->fov += (45 * 256 - F->fov) / 30 + 1;       /* fov_default */
    switch (F->shot) {
        case 0: {
            f32 d[3];
            if (!t) put3(F->eye, 165, 4725, 324);
            d[0] = 0.0f; d[1] = 80.0f; d[2] = (m->pos[1] - F->eye[1]) * 0.1f;
            if (d[2] > 0.0f) d[2] = -d[2];
            if (d[2] > -100.0f) d[2] = -100.0f;
            off_him(F->look, d);
            break;
        }
        case 1: put3(F->look, -33, 969, -7); put3(F->eye, -86, 876, 790); break;
        case 2: put3(F->look, 85, 826, 250); put3(F->eye, -51, 988, -202); break;
        case 3: if (!t) way_again(); film_way(kWindowFrom, kWindowTo); break;
        case 4:
            if (!t) { put3(F->eye, 179, 0, -1216); F->eye[1] = high + 35.0f; put3(F->look, 0, 0, -1300); F->look[1] = high + 125.0f; }
            eases(&F->eye[1], high + 35.0f, 5); eases(&F->look[1], high + 125.0f, 38);
            break;
        case 5:
            if (!t) { way_again(); F->fast = 150.0f; }
            if (t < 300) { film_way(kDescent, 0); F->eye[1] += high; }
            else { f32 was = F->eye[1], to; film_way(kDescent, 0); to = F->eye[1] + high; F->eye[1] = was; eases(&F->eye[1], to, 18); goes(&F->fast, 90.0f, 0.5f); }
            put3(F->look, 0, 0, -1300); F->look[1] = F->fast + high;
            break;
        case 6: if (!t) way_again(); film_way(kRunFrom, kRunTo); break;
        case 7: if (!t) way_again(); if (!t || t >= 250) film_way(0, kUp); put3(F->eye, -163, 978, -1082); if (t == 300) birds_go(0); if (t == 340) birds_go(1); break;
        case 8: put3(F->look, 11, 983, -1273); put3(F->eye, -473, 970, -1152); break;
        case 9:
            if (t < 155) { put3(F->look, 350, 1034, -1216); put3(F->eye, -149, 1021, -1216); F->fov = 29 * 256; }
            else { eases(&F->eye[0], -250.0f, 51); eases(&F->eye[1], 966.0f, 26); eases(&F->eye[2], -1111.0f, 51); eases(&F->look[0], 233.0f, 51); eases(&F->look[1], 1068.0f, 26); eases(&F->look[2], -1298.0f, 51); }
            break;
        default:
            if (!t) way_again();
            if (!t || t >= 500) film_way(0, kSky);
            put3(F->eye, 699, 1680, -703);
            if (t < 500) F->fov = 37 * 256 + 66;
            if (t == 600 || t == 608 || t == 624 || t == 710) birds_go(2);
    }
    if (t + 1 >= kSteps[F->shot] && F->shot < 10) { F->shot++; F->t = 0xFFFF; }
}

/* ---------- the opening: camera.c, sCutsceneIntroPeach; F->shot: 0 the letter, 1 she fades, 2 to the castle, 3 he comes out of the pipe, 4 what the sign says. F->entry: the letter, 1 is
   to be shown (game/menu.c does), 2 is read */
static void turned_about(f32 *p) { p[0] = -1328.0f - p[0]; p[1] += 260.0f; p[2] = 4664.0f - p[2]; } /* half a turn, then to the pipe */
static NOINLINE void intro_shot(void) {
    struct MarioState *m = gMarioState;
    u16 t = F->t;
    if (F->shot < 2) {
        if (!t && !F->shot) { F->fov = 8 * 256; F->entry = 0; way_again(); film_way(kFlyFrom, kFlyTo); turned_about(F->eye); turned_about(F->look); song(0); }
        if (F->shot) { F->fov += (45 * 256 - F->fov) / 30 + 1; if (t < 32) GUIDE->faded = 8 * t; else GUIDE->faded = 255; if (t >= 34) { F->shot = 2; F->t = 0xFFFF; } return; }
        F->fov += (30 * 256 - F->fov) / 60;
        if (t == 65) { song(SONG_LETTER); F->entry = 1; }
        if (t == 83) sound_on(SND_DEAR_MARIO, 255);
#if defined(ON_PC) || defined(SCRIPT) || defined(MARKS)
        if (t == 300) F->entry = 2;     /* nobody is there who reads it */
#endif
        if (t > 120 && F->entry == 2) { F->shot = 1; F->t = 0xFFFF; }
        return;
    }
    if (F->fov < 45 * 256) F->fov += (45 * 256 - F->fov) / 30 + 1;
    if (F->shot == 2) {
        u8 end;
        if (!t) { way_again(); song(SONG_INTRO); }
        if (t == 1) { GUIDE->on = 1; GUIDE->segment = 0; GUIDE->along = 0.0f; GUIDE->t = 0; }
        end = film_way(kFlyFrom, kFlyTo); turned_about(F->eye); turned_about(F->look);
        if (t >= 717) gPlayerCameraState->cameraEvent = 0;      /* Mario's own part begins: act_intro_cutscene */
        if (t == 818) sound_on(SND_CLICK_CHANGE_VIEW, 230);
        if (end || t >= 819) { F->shot = 3; F->t = 0xFFFF; }
        F->fast = 400.0f;
        return;
    }
    gPlayerCameraState->cameraEvent = 0;
    if (F->shot == 4) { if (!objects_text()) film_ends(); return; }
    if (!t) { F->segment = 0; F->along = 0.1f; }
    film_way(kPipeFrom, kPipeTo);
    eases(&F->fast, 80.0f + m->floorHeight + (m->pos[1] - m->floorHeight) * 1.1f, 102);
    if (F->look[1] < F->fast) F->look[1] = F->fast;
    if (t == 250) { song(SONG_LAKITU); objects_say(33); }
    if (t >= 269) { F->shot = 4; F->t = 0xFFFF; }
}
static s16 turns_to(s16 now, s16 to, s16 by) { s16 d = to - now; return d > by ? now + by : d < -by ? now - by : to; }
static NOINLINE u8 guide_way(u16 t) { /* along a way of his own, from the camera; 1: he is not there yet */
    struct Guide *g = GUIDE;
    u16 yaw, to_yaw;
    s16 up, to_up;
    s32 d, r;
    f32 eye[3], look[3], along = F->along;
    u8 i, end, segment = F->segment;
    for (i = 0; i < 3; i++) { eye[i] = F->eye[i]; look[i] = F->look[i]; }
    F->segment = g->segment; F->along = g->along;
    end = film_way(kGuideLooks, kGuideAt);
    g->segment = F->segment; g->along = F->along; F->segment = segment; F->along = along;
    g->face = atan2s(F->eye[2], F->eye[0]);
    for (i = 0; i < 3; i++) { F->look[i] += eye[i]; F->eye[i] = eye[i]; }
    polar((s32 *) eye, (s32 *) F->look, &d, &up, &yaw);
    polar((s32 *) eye, (s32 *) look, &r, &to_up, &to_yaw);
    at_polar((s32 *) g->pos, (s32 *) eye, d, up + to_up, yaw + to_yaw);
    for (i = 0; i < 3; i++) F->look[i] = look[i];
    if (end) g->on = 2;
    if (t == 534) sound_on(SND_FLYING_FAST, 230); if (t == 581) sound_on(SND_INTRO_UNK45E, 230);
    return t < 52;
}
static NOINLINE u8 guide_round(u16 t) { /* round the pipe; 1: gone */
    struct Guide *g = GUIDE;
    s32 at[3];
    g->yaw += 0x200;
    eases(&g->fast, 100.0f, 8);
    g->face += (s16) (g->yaw + 0x8000 - g->face) / 4;
    at[0] = -1128L << 16; at[1] = 560L << 16; at[2] = 4664L << 16;
    at_polar((s32 *) g->pos, at, RAW(g->fast), 0, g->yaw);
    RAW(g->pos[1]) += scaled(150L << 16, cosine(g->swing));
    g->swing += g->by; g->by += (s16) (512 - g->by) / 20;
    g->pos[0] += g->off; eases(&g->off, 0.0f, 13);
    if (t == 14) sound_on(SND_INTRO_UNK45F, 230);
    if (t == 31) puff(WHOLE(g->pos[0]), WHOLE(g->pos[1]) - 158, WHOLE(g->pos[2]));
    if (t < 98) return 0;
    g->on = 0; return 1;
}
static NOINLINE void guide_off(u16 t) { /* bhvBeginningLakitu's 100 to 102: he flies off while they wave */
    struct Guide *g = GUIDE;
    u16 yaw;
    s16 up;
    s32 d;
    s32 v;
    polar((s32 *) g->pos, (s32 *) F->eye, &d, &up, &yaw);
    if (g->on == 4) {
        if (t > 60) { eases(&g->fast, -10.0f, 13); g->yaw += 0x78; g->pitch += 0x40; g->face = turns_to(g->face, yaw, 0x200); }
        if (t > 105) { g->on = 5; g->t = 0; g->pitch = 0xE00; }
    } else {
        eases(&g->fast, 60.0f, 13); g->face = turns_to(g->face, yaw, 0x200);
        if (t < 62) g->yaw += (s16) (0x1800 - g->yaw) / 30;
        g->pitch = turns_to(g->pitch, -0x2000, 0x5A);
    }
    v = scaled(RAW(g->fast), cosine(g->pitch));
    RAW(g->pos[0]) += scaled(v, sine(g->yaw)); RAW(g->pos[1]) -= scaled(RAW(g->fast), sine(g->pitch)); RAW(g->pos[2]) += scaled(v, cosine(g->yaw));
    return;
}
static NOINLINE void guide_step(void) { /* intro_lakitu.inc.c */
    struct Guide *g = GUIDE;
    u16 t = g->t++;
    if (!g->on) return;
    if (g->on == 1) { if (guide_way(t)) return; }
    else if (g->on == 2) {
        if (F->shot > 2 || F->t > 720) { g->on = 3; g->t = 0; g->fast = 1400.0f; g->swing = -4096; g->by = 2048; g->off = -200.0f; g->yaw = 0x8000; g->face = 0xC000; }
    } else if (g->on == 3) { if (guide_round(t)) return; }
    else guide_off(t);
    sound_on(SND_LAKITU_FLY, 230);
}
static void guide_waves(void) { /* cutscene_end_waving: he comes at 120 */
    struct Guide *g = GUIDE;
    f32 d[3];
    u8 i;
    put3(d, -100, 100, 300); off_him(g->pos, d);
    for (i = 0; i < 3; i++) g->pos[i] += F->eye[i] - gMarioState->pos[i];
    g->on = 4; g->t = 0; g->fast = 0.0f; g->pitch = 0x1000; g->yaw = g->face = 0x9000;
}
/* ---------- each step, after Mario's own ---------- */
static NOINLINE void cast_step(void) {
    struct Object *was = gCurrentObject;
    u8 i;
    if (!F->cast) return;
    for (i = 0; i < 3; i++) { sCast[i].header.gfx.animInfo = gMarioObject->header.gfx.animInfo; gCurrentObject = &sCast[i]; if (i) bhv_end_toad_loop(); else bhv_end_peach_loop(); }
    gCurrentObject = was;
}
void film_step(void) {
    struct MarioState *m = gMarioState;
    if (!F->kind) return;
    if (F->said && !--F->said) film_words(0);
    switch (F->kind) {
        case FILM_STAR: star_shot(); break;
        case FILM_END: if (m->actionArg == 0 && !F->shot && !F->t && m->actionTimer < 2) { put3(F->eye, 165, 4725, 324); put3(F->look, 0, 4000, 0); return; } cast_step(); end_shot(); break;
        case FILM_WAVE: cast_step(); film_way(kWaveFrom, kWaveTo); if (F->t == 120) guide_waves(); guide_step(); break;
        case FILM_INTRO: intro_shot(); if (!F->kind) return; guide_step(); break;
        case FILM_CREDITS: {
            const struct Point *from = kCreditFrom + kCredits[F->entry].areaIndex, *to = kCreditTo + kCredits[F->entry].areaIndex;
            if (F->t == 0) way_again();
            film_way(from, to);
            film_window(m->actionState);
            if (F->t == 90) film_words(kPages[F->entry - 1]);
        }
    }
    F->t++;
}
u8 film_view(void) { /* the camera is the film's */
    if (!F->kind) { render_zoom = 256; return 0; }
    looks((const s32 *) F->eye, (const s32 *) F->look);
    if (F->kind == FILM_INTRO) { s16 p = gView.pitch; gView.pitch = p > 0x3800 ? 0x3800 : p < -0x3800 ? -0x3800 : p; }
    render_zoom = film_zoom();
    return 1;
}
s16 film_zoom(void) { /* how much nearer all looks, 256 is 1: tan(22.5) / tan(fov / 2) */
    u16 half;
    if (F->fov >= 45 * 256 - 40) return 256;
    half = (u32) F->fov * 91 >> 8;      /* 65536 / 720 */
    return (s32) cosine(half) * 106 / sine(half);
}

/* ---------- where it goes on: level_trigger_warp, initiate_delayed_warp ---------- */
u8 film_leaves(u8 op) { /* 1: it was the film's */
    const struct CreditsEntry *e;
    if (op == WARP_OP_CREDITS_START) F->entry = 0;
    else if (op == WARP_OP_CREDITS_NEXT) { if (F->entry < LAST_CREDIT) F->entry++; }
    else if (op == WARP_OP_CREDITS_END) { gOver = 2; return 1; }        /* the cake: game/main.c */
    else return 0;
    e = &kCredits[F->entry];
    sEntry = 1500;                  /* gPaintingMarioYEntry: half the water of Wet-Dry World */
    gWarp.area = e->levelNum; gWarp.keep = 0; gWarp.how = 13 + (F->entry != 0) + (F->entry == LAST_CREDIT);
    gWarp.x = e->marioPos[0]; gWarp.y = e->marioPos[1]; gWarp.z = e->marioPos[2]; gWarp.yaw = (u16) (u8) e->marioAngle << 8;
    gWarp.wipe = op == WARP_OP_CREDITS_START ? WIPE_BLACK : F->entry == 1 ? WIPE_BLACKER : WIPE_BLACK20;
    return 1;
}
void film_arrives(u8 how) {
    struct MarioState *m = gMarioState;
    u8 act = kCredits[F->entry].unk02 & 7;
    gCurrCreditsEntry = (struct CreditsEntry *) &kCredits[F->entry];
    film_starts(how == 13 ? FILM_END : how == 14 ? FILM_CREDITS : FILM_WAVE);
    film_window(0); film_words(0);
    if (how == 13) { m->pos[1] = 8000.0f; set_mario_action(m, ACT_END_PEACH_CUTSCENE, 0); }
    else set_mario_action(m, how == 14 ? ACT_CREDITS_CUTSCENE : ACT_END_WAVING_CUTSCENE, 0);
    m->numLives = 4; m->health = 0x880;
}
u8 film_act(void) { u8 a = kCredits[F->entry].unk02 & 7; return a ? 1 << (a - 1) : 1; }

/* ---------- the pictures ---------- */
static s16 between(const s16 *q, u8 frame, u8 per) { u8 i = 0; while (frame >= per) { frame -= per; i++; } return q[i] + (s16) (q[i + 1] - q[i]) * frame / per; }
static NOINLINE void peach_drawn(void) {
    static const s16 kTurn[] = { -8, -44, -121, -199, -285, -367, -367 };
    s16 x = WHOLE(sCast[0].oPosX), y = WHOLE(sCast[0].oPosY), z = WHOLE(sCast[0].oPosZ), up = 97, low = 0;
    u8 a = F->anim[0], f = F->frame[0];
    u16 k = (u16) (0x1000 - gView.yaw) >> 13;
    int legs = PEACH_FLOATS + k, top = PEACH_FLOATS + 8 + k;
    struct MarioState *m = gMarioState;
    if (F->kind == FILM_WAVE) { legs = PEACH_WAVES; top = PEACH_WAVES + 1 + (f / 13 & 3); }
    else if (F->shot == 4) { legs = PEACH_CLOSE; top = PEACH_CLOSE + 1; }
    else if (F->shot == 7) { legs = PEACH_WAKES; top = a < 6 ? PEACH_WAKES + 1 : a == 6 ? PEACH_WAKES + 2 + (f > 64) : PEACH_WAKES - 2 + a; if (m->actionArg == 6 && m->actionTimer > 228 && m->actionTimer < 276) top = PEACH_WAKES + 4; }
    else if (F->shot == 8) { legs = PEACH_TALKS; top = PEACH_TALKS + (a != 9 ? 1 : 1 + (f > 9) + (f > 31) + (f > 53) + (f > 75)); }
    else if (F->shot == 9) { u8 bows = a == 10 ? (f > 11) + (f > 45) + (f > 79) + (f > 117) : 0; legs = PEACH_KISSES + (bows == 2 || bows == 3); top = PEACH_KISSES + 2 + bows; }
    else if (F->shot == 10) {
        u8 back = a == 2 || a == 3 || (a == 1 && f > 77), turns = a == 1 && f > 34 && !back;
        legs = PEACH_CAKE + (back ? 5 : turns ? 3 : 0); top = back || turns ? legs + 1 : PEACH_CAKE + 1 + (a == 0 && f > 37);
        low = -37; up = 58;
        if (a == 1) z += between(kTurn, f, 20); else if (a == 2) z -= 369 + (s16) (f * 33) / 8; else if (a == 3) z -= 780 + (s16) (f * 34) / 8;
    }
    seen_through(sCast[0].oOpacity);
    render_actor_flat(x, y + low, z, legs, 256, 0);
    render_actor_flat(x, y + up, z, top, 256, 0);
    render_fade = 0;
}
static NOINLINE void toad_drawn(u8 i) {
    static const s16 kGoes[] = { -8, -130, -354, -637, -931, -1192, -1216, -1216 };
    s16 z = WHOLE(sCast[i].oPosZ);
    u8 a = F->anim[i], f = F->frame[i], back = 0;
    if (a == 0 && f > 80) { z -= (f - 80) * 8; back = 4; }
    else if (a == 1) { z -= 152 + (s16) (f * 38) / 4; back = 4; }
    else if (a == 3) { z += between(kGoes, f, 22); back = 4; }
    render_actor_flat(WHOLE(sCast[i].oPosX), WHOLE(sCast[i].oPosY), z, a == 6 || a == 7 ? TOAD_WAVES + 2 * (a - 6) + (f > 6 && f < 20) : SHAPE_TOADS + (((u16) (0x1000 - gView.yaw) >> 13) + back & 7), 256, 0);
}
static NOINLINE void letter_drawn(void) { /* nine pictures on a plane 4 times 186 before the camera */
    s16 sy = sine(gView.yaw), cy = cosine(gView.yaw), sp = sine(gView.pitch), cp = cosine(gView.pitch), i, j;
    seen_through(255 - GUIDE->faded);
    for (j = 0; j < 3; j++) for (i = 0; i < 3; i++) {
        s16 x = -74 + (281 * i >> 1), y = 133 * (j - 1) - 63, on = q15(744, cp) + q15(y, sp);
        render_actor_flat(gView.x - q15(on, sy) + q15(x, cy), gView.y - q15(744, sp) + q15(y, cp), gView.z - q15(on, cy) - q15(x, sy), SHAPE_LETTER + 3 * j + i, 256, 0);
    }
    render_fade = 0;
}
static NOINLINE void guide_drawn(void) {
    struct Guide *g = GUIDE;
    s16 x = WHOLE(g->pos[0]), y = WHOLE(g->pos[1]), z = WHOLE(g->pos[2]), t = q15(4, cosine(sTime * 0x800));
    if (!g->on || render_behind(x, y, z, 60)) return;
    render_actor_flat(x, y, z, SHAPE_GUIDE + ((u16) (g->face - gView.yaw + 0x1000) >> 13), 256, 0);
    render_actor_flat(x + t, y + t - 12, z, SHAPE_CLOUD, 512, 0);
}
/* The castle's mirror: geo_render_mirror_mario, and Lakitu with the camera where ours is (bhvCameraLakitu). The room behind it is really there; tools/mirror.py */
static NOINLINE void mirror_drawn(void) {
    const s8 *t = (const s8 *) ROM(ROM_MIRROR13);
    s16 x = 8663 - gPose.x, by = q15(4, cosine(sTime * 0x800));
    if (gPose.x > 1700 && gPose.on && !render_behind(x, gPose.y, gPose.z, 160)) {
        u16 at = ((const u16 *) ROM(ROM_MARIO_MODEL + 8 * MARIO_TRIS))[gPose.anim] + gPose.frame;
        u8 pose = (u8) t[16 + (at >> 1)];
        pose = at & 1 ? pose >> 4 : pose & 15;
        if (gPose.look & 2) render_fade = 0x8000;
        render_actor_flat(x, gPose.y + t[pose], gPose.z, SHAPE_MIRROR + 8 * pose + ((u16) (0x1000 - gPose.yaw - gView.yaw) >> 13), 256, 0);
        render_fade = 0;
    }
    x = 8663 - gView.x;
    if (gView.x < 1700 || x < 4332 || render_behind(x, gView.y, gView.z, 60)) return;
    render_actor_flat(x, gView.y, gView.z, SHAPE_MIRROR + 128 + ((u16) (0x9000 - 2 * gView.yaw) >> 13), 256, 0);
    render_actor_flat(x + by, gView.y + by - 12, gView.z, SHAPE_CLOUD, 512, 0);
}
static NOINLINE u8 pipe_drawn(void) {
    s16 (*t)[3] = sLeaf;
    struct Moving d;
    u8 i, j;
    const struct Placed *p = sRows;
    if (F->kind != FILM_INTRO || !GUIDE->pipe) return 0;
    for (i = 0; p->kind != PIPE; p++) if (++i >= sCount) return 0;
    d.pitch = d.roll = 0; d.yaw = p->yaw; d.r = 0; d.turns = 0; d.mesh = mesh_at(p->mesh);
    turned(&d);
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) t[i][j] = d.axes[i][j];
    render_rot = d.rot;
    render_actor_mesh(d.mesh, p->x, WHOLE(sCast[0].oPosY), p->z, t);
    return 1;
}
static NOINLINE void film_drawn(void) {
    if (F->kind == FILM_INTRO && F->shot < 2 && GUIDE->faded != 255) letter_drawn();
    if (F->kind == FILM_INTRO || F->kind == FILM_WAVE) guide_drawn();
    if (F->star) render_actor_flat(0, 2528, -1800, SHAPE_STAR, 768, 0);
    if (F->cast) { peach_drawn(); toad_drawn(1); toad_drawn(2); }
}
#undef F
