/* The title, the way to the castle (the decomp's cutscene_intro_peach) and what Start opens (its render_pause_screen), with settings and
   things to try as pages of their own */
#include "game.h"
#include "sound.h"
#include "rom.h"
#include "objects.h"
#include "shared.h"
#include "sm64.h"
#include "engine/graph_node.h"
#include "game/object_list_processor.h"
#include "level_update.h"
#include "mario.h"
#include "menu.h"
#include "text.h"
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
extern s16 gSaveOptSelectIndex;
f32 sqrtf(f32);
s16 atan2s(f32, f32);
enum { PAUSE = 1, SETTINGS, CHEATS, TRY, COMPLETE };
struct MenuState gMenu __attribute__((section(".mos.far.noinit.menu")));
#define sLine MENU.line
#define sLines MENU.lines
#define sTextures MENU.textures
#define sFar MENU.far_
#define sCap MENU.cap
#define sAct MENU.act
#define sLevel MENU.level
#define sPage MENU.page
#define sAt MENU.at
#define sTop MENU.top           /* the first choice's height */
#define sLetter MENU.letter
#define sScene MENU.scene
#define sSegment FILM->segment
#define sLetterPage MENU.pages
#define sClock MENU.clock
#define sEye FILM->eye
#define sLook FILM->look
#define sLetterText MENU.text
#define sAlong FILM->along
void menu_start(void) {
    u16 i;
    for (i = 0; i < sizeof(struct MenuState) / 2; i++) ((u16 *) &MENU)[i] = 0;
    sTextures = 2; sFar = 1; menu_icons = 1;
#ifdef FANCY    /* to measure it: test/fps.sh */
    sTextures = 4; MENU.detail = 2;
#endif
}

#define put text_put
#define number text_number
#define shown text_shown
#define hidden text_none
static void choice(u8 n, const char *s) {
    if (n == sLine) text_line(MENU.left - 12, sTop + 14 * n, WORDS, ">");
    text_line(MENU.left, sTop + 14 * n, WORDS, s);
}
static void value(const char *s) { put("   "); put(s); }
static u8 can_exit(void) { return objects_course(gLevel) && gMarioState->action & ACT_FLAG_PAUSE_EXIT; }
static u8 current(void) { u8 a; for (a = 0; a < 5 && !(gAct >> a & 1); a++) {} return a; }
static const char *place_name(int n) { /* as the original writes it */
    static const u8 kOther[ROM_LEVELS] = { [3] = 185, [25] = 186, [11] = 187, [26] = 185, [27] = 186, [28] = 187, [29] = 188, [31] = 189, [30] = 190, [32] = 191, [33] = 192, [34] = 193 };
    u8 c = objects_course(n);
    return c ? objects_name(169 + c, 0) : kOther[n] ? objects_name(kOther[n], 0) : level_name(n);
}

static u8 in_castle(void) { return gLevel == 4 || gLevel == 10 || (gLevel >= 12 && gLevel <= 14); }
static u8 ones(u8 b) { u8 k = 0; for (; b; b >>= 1) k += b & 1; return k; }
static void to_course(s8 by) { /* the next of which he has a star; 16: the castle's own */
    do { s8 n = MENU.course + by; MENU.course = n < 1 ? 16 : n > 16 ? 1 : n; } while (MENU.course < 16 && !objects_stars_of(MENU.course));
}
static void castle_list(void) { /* render_pause_castle_main_strings; left and right, for up and down choose below it */
    u8 c = MENU.course, i, bits;
    text_line(30, 44, WORDS, "<"); text_line(220, 44, WORDS, ">");
    text_centre(128, 44, WORDS, objects_name(c < 16 ? 169 + c : 194, 0));
    if (c == 16) { u8 n = gStarCount; for (i = 1; i < 16; i++) n -= ones(objects_stars_of(i)); text_line(112, 58, WORDS, "*+"); number(n); return; }
    bits = objects_stars_of(c);
    text_line(98, 57, WORDS, "");
    for (i = 0; i < 6; i++) { if (!(bits >> i & 63)) { put("= "); break; } put(bits >> i & 1 ? "* " : "= "); }
    if (bits & 64) text_line(170, 70, WORDS, "*");
    text_line(108, 70, WORDS, "#+"); number(objects_best(c));
}

static __attribute__((noinline)) void draw(void) {
    static const char kTextures[5][7] = { "OFF", "NEAR", "NORMAL", "FAR", "FANCY" }, kDetail[3][7] = { "NORMAL", "FAR", "FANCY" }, kFar[3][7] = { "NEAR", "NORMAL", "FAR" }, kCaps[4][7] = { "NONE", "WING", "METAL", "VANISH" };
    u8 c = objects_course(gLevel), n = 0;
    text_begin();
    MENU.left = 64; sTop = 44;
    if (menu_on == PAUSE || menu_on == COMPLETE) {
        u8 a = menu_on == COMPLETE ? MENU.done : current();
        if (menu_on == COMPLETE) { c = MENU.from; if (!c) { text_centre(128, 20, HUD, "CLEAR"); text_centre(128, 52, WORDS, gLastStar[1] == 7 ? "GOT A KEY!" : "ONE OF THE CASTLE'S SECRET STARS!"); } }
        else text_centre(128, 12, HUD, "PAUSE");
        if (c) {
            text_line(20, 36, WORDS, "COURSE "); number(c); if (menu_on == COMPLETE) text_line(206, 36, WORDS, "CLEAR"); text_at(88, 36); put(objects_name(169 + c, 0));
            if (a < 6) { text_line(74, 50, WORDS, objects_stars_of(c) >> a & 1 ? "*" : "="); text_at(88, 50); put(objects_name(169 + c, a + 1)); }
            if (objects_stars_of(c)) {
                u8 bits = objects_stars_of(c) & 127, k;
                text_line(20, 66, WORDS, "MY SCORE"); text_at(88, 65); text_font(HUD);
                for (k = 0; bits; bits >>= 1) k += bits & 1;
                put("@+"); number(k); put(" #+"); number(objects_best(c));
            }
        } else if (menu_on == PAUSE && in_castle()) castle_list();
        else if (menu_on == PAUSE) { text_centre(128, 50, WORDS, place_name(gLevel)); text_line(100, 66, HUD, "@+"); number(gStarCount); }
        sTop = 92; MENU.left = 84;
        if (menu_on == COMPLETE) { choice(n++, "SAVE & CONTINUE"); choice(n++, "SAVE & QUIT"); choice(n++, "CONTINUE, DON'T SAVE"); }
        else {
            choice(n++, "CONTINUE");
            if (can_exit()) choice(n++, "EXIT COURSE");
            choice(n++, "SETTINGS"); choice(n++, "CHEATS"); choice(n++, "DEBUG");
        }
    } else if (menu_on == SETTINGS) {
        text_centre(128, 20, HUD, "SETTINGS");
        choice(n++, "TEXTURES"); value(kTextures[sTextures]);
        choice(n++, "DETAIL"); value(kDetail[MENU.detail]);
        choice(n++, "WATER"); value(MENU.solid ? "SOLID" : "CLEAR");
        choice(n++, "CAMERA"); value(kFar[sFar]);
        choice(n++, "COUNTERS"); value(menu_icons ? "ON" : "OFF");
        choice(n++, "SHOW SPEED"); value(menu_fps ? "ON" : "OFF");
        choice(n++, "BACK");
    } else if (menu_on == CHEATS) {
        text_centre(128, 20, HUD, "CHEATS");
        choice(n++, "GOD MODE"); value(gGod ? "ON" : "OFF");
        choice(n++, "COLLECT STAR"); value(""); number(MENU.star + 1); value(objects_has_star(MENU.star) ? "*" : "=");
        choice(n++, "CAP"); value(kCaps[sCap]);
        choice(n++, "STARS"); value(""); number(gStarCount);
        choice(n++, "FULL POWER");
        choice(n++, "BACK");
    } else {
        text_centre(128, 20, HUD, "DEBUG");
        choice(n++, place_name(sLevel));
        choice(n++, "ACT"); if (sAct < 6) { value(""); number(sAct + 1); } else value("ASK");
        choice(n++, "BACK");
    }
    sLines = n;
    shown();
}

static void settings(void) {
    static const u8 kTimes[5] = { 0, 2, 4, 8, 255 };
    render_textures = sTextures != 0;
    render_texture_reach(gLevel, kTimes[sTextures]);
    render_mesh_far = MENU.detail == 0 ? 1500 : MENU.detail == 1 ? 3000 : 32767; render_fancy = MENU.detail == 2; render_solid = MENU.solid;
    game_camera_reach(sFar == 0 ? 600 : sFar == 1 ? 700 : 1200);
}
void menu_loaded(void) { settings(); }

void menu_open(void) {
    if (menu_on || objects_text()) return;
    menu_on = PAUSE; sLine = 0; MENU.course = 0; to_course(1); song_softer(1, 1); sLevel = gLevel; sCap = 0;
    sAct = current();
    sound_on(SND_PAUSE, 250);
    draw();
}
void menu_complete(void) { /* render_course_complete_screen */
    if (menu_on) return;
    menu_on = COMPLETE; sLine = 0; MENU.from = gLastStar[0]; MENU.done = gLastStar[1];
    sound_on(SND_PAUSE, 200);
    draw();
}
static int closed(void) { menu_on = 0; song_softer(1, 0); hidden(); sound_on(SND_PAUSE, 240); return -2; }
static void turn(u8 page) { menu_on = page; sLine = 0; draw(); }
static s8 turned(s16 v, s8 by, s16 n) { v += by; return v < 0 ? n - 1 : v >= n ? 0 : v; }

static void cap(void) {
    static const u32 kFlags[4] = { 0, MARIO_WING_CAP, MARIO_METAL_CAP, MARIO_VANISH_CAP };
    struct MarioState *m = gMarioState;
    m->flags &= ~(MARIO_WING_CAP | MARIO_METAL_CAP | MARIO_VANISH_CAP);
    if (sCap) { m->flags |= kFlags[sCap] | MARIO_CAP_ON_HEAD; m->capTimer = 1800; song(sCap == 2 ? SONG_METAL : SONG_POWERUP); }
    else { m->flags |= MARIO_NORMAL_CAP | MARIO_CAP_ON_HEAD; m->capTimer = 0; song(0); }
}

__attribute__((noinline)) int menu_step(u16 pressed) {
    s8 by = pressed & PAD_RIGHT ? 1 : pressed & PAD_LEFT ? -1 : 0;
    u8 yes = pressed & (PAD_A | PAD_B) ? 1 : 0, back = pressed & PAD_Y ? 1 : 0, last = sLines - 1;
    if (pressed & PAD_START && menu_on != COMPLETE) return closed();
    if (!pressed) return -1;
    if (pressed & (PAD_UP | PAD_DOWN)) { sLine = turned(sLine, pressed & PAD_DOWN ? 1 : -1, sLines); sound_on(SND_SELECT, 220); draw(); return -1; }
    if (menu_on == COMPLETE) {
        if (!(pressed & (PAD_A | PAD_B | PAD_START))) return -1;
        if (sLine < 2) save_store();
        gSaveOptSelectIndex = sLine + 1;
        menu_on = 0; hidden(); sound_on(SND_STAR_SOUND, 230);
        return sLine == 1 ? -3 : -2;
    }
    if (menu_on == PAUSE) {
        u8 n = sLine;
        if (back) return closed();
        if (by && in_castle()) { to_course(by); sound_on(SND_SELECT, 220); draw(); return -1; }
        if (!yes) return -1;
        if (!n) return closed();
        if (can_exit()) {
            if (n == 1) { /* the decomp's initiate_warp(LEVEL_CASTLE, 1, 0x1F, 0): the hall */
                gWarp.area = 12; gWarp.how = 0; gWarp.keep = 0; gWarp.x = -1024; gWarp.y = 0; gWarp.z = 717; gWarp.yaw = 0x8000; gWarp.wipe = WIPE_STAR;
                return closed();
            }
            n--;
        }
        turn(n == 1 ? SETTINGS : n == 2 ? CHEATS : TRY);
        return -1;
    }
    if (back || (yes && sLine == last)) { turn(PAUSE); return -1; }
    if (yes && !by) by = 1;
    if (!by) return -1;
    if (menu_on == SETTINGS) {
        switch (sLine) {
            case 0: sTextures = turned(sTextures, by, 5); break;
            case 1: MENU.detail = turned(MENU.detail, by, 3); break;
            case 2: MENU.solid ^= 1; break;
            case 3: sFar = turned(sFar, by, 3); break;
            case 4: menu_icons ^= 1; break;
            case 5: menu_fps ^= 1; break;
        }
        settings();
    } else if (menu_on == CHEATS) switch (sLine) {
        case 0: gGod ^= 1; break;
        case 1:
            if (yes) { if (objects_collect(MENU.star)) return closed(); break; }
            MENU.star = turned(MENU.star, by, 7); break;
        case 2: sCap = turned(sCap, by, 4); cap(); break;
        case 3: if (yes) by = 10; gStarCount = gStarCount + by < 0 ? 120 : gStarCount + by > 120 ? 0 : gStarCount + by; gMarioState->numStars = gStarCount; break;
        case 4: gMarioState->health = 0x880; sound_on(SND_BUTTON, 230); break;
    } else switch (sLine) {
        case 0:
            if (yes) { gAct = 1 << sAct; closed(); if (sAct == 6) { gAct = 1; gChosen = objects_course(sLevel); } return sLevel; }
            sLevel = turned(sLevel, by, ROM_LEVELS); break;
        case 1: sAct = turned(sAct, by, 7); break;
    }
    draw();
    return -1;
}
void menu_box(u8 *picture) {
    if (menu_on) objects_shade(picture, 4, menu_on == PAUSE || menu_on == COMPLETE ? 4 : 8, 120, menu_on == PAUSE || menu_on == COMPLETE ? 84 : menu_on == SETTINGS ? 68 : 60);
    else if (sLetter) objects_letter(picture);
}


/* ---------- to the castle ---------- */
static void letter_page(void) { /* text 20: it has only one */
    const char *t = objects_name(20, 0);
    SHARED(118) = (u16) (u32) t; SHARED(120) = (u32) t >> 16; TEXT_REQ = TEXT_REQ + 1; HUD_REQ = HUD_REQ + 1;
}
void intro_begin(void) {
    struct MarioState *m = gMarioState;
    gWarp.area = -1; menu_icons = 0; sLetter = 0;
    m->pos[0] = -1328.0f; m->pos[1] = 260.0f; m->pos[2] = 4664.0f; m->faceAngle[1] = 0x8000;
    set_mario_action(m, ACT_INTRO_CUTSCENE, 0);
    film_starts(FILM_INTRO);
}
/* Start leaves it out: 2, so that this Start does not open the menu; B or A turns the letter's page */
__attribute__((noinline)) u8 intro_step(u16 pressed) {
    if (FILM->kind != FILM_INTRO) return 0;
    if (pressed & PAD_START && FILM->shot < 4 && !objects_text()) {
        if (sLetter) { sLetter = 0; hidden(); }
        gMarioObject->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE;
        film_ends(); song(0); intro_arrive(-1328, 60, 4664, 0x8000);
        return 2;
    }
    if (FILM->entry == 1) {
        if (!sLetter) {
            sLetter = 1;
            letter_page(); return 0;
        }
        if (pressed & (PAD_A | PAD_B)) { sLetter = 0; hidden(); FILM->entry = 2; }
    }
    return 0;
}

#ifndef ON_PC
#pragma clang attribute pop
#endif
