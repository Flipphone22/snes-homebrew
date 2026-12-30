/* The SA-1's main loop. Three pictures take turns: one on its way to the screen, one that the SNES
 * paints the sky into, one being drawn. The game does 30 steps a second however long pictures take. */
#include "game.h"
#include "sound.h"
#include "rom.h"
#include "objects.h"
#include "shared.h"
#include "items.h"
#include "menu.h"
#include "mul.h"
extern unsigned int gGlobalTimer;

/* The sky's picture has HEIGHT lines above the horizon; a turn is 5 times its width. A line that goes over its end goes on with the next line's */
#define SKY_LINES (WIDTH * (HEIGHT - sHorizon) + SKY_COLUMN(sTurn))
static u16 sPictures;       /* so many asked for */
static int sHorizon = HEIGHT / 2;
static u16 sTurn;
#define sHud menu_fps  /* the level name and the pictures a second: X + Select, or the settings */

#ifdef SCRIPT
static const u16 *sKeys = (const u16 *) 0xF20000; /* test/play.sh */
static u16 sLast;
static void word(u16 w) { DEBUG_PORT(1) = w; DEBUG_PORT(1) = w >> 8; }
static u16 pad(void) {
    if (*sKeys == 0xFFFE) { game_place(sKeys[1], sKeys[2], sKeys[3], sKeys[4]); sKeys += 5; }
    return *sKeys++;
}
#else
static u16 pad(void) { return PAD; }
#endif

static u16 at(u16 n) { static const u16 a[3] = { 0, 0x4000, 0x8000 }; return a[n % 3]; }

static void paint(u16 n) { /* picture n's sky. Where the camera looks is the last picture's: it hardly moves */
    CLEAR_AT = at(n);
    CLEAR_FROM = SKY_LINES;
    CLEAR_REQ = n;
}

static void level(int n) {
    static const u32 pals[] = ROM_PAL_ALL;
    static const u8 skies[] = ROM_SKY_ALL;
    u16 painted = CLEAR_REQ;
    while (SHOWN != SHOW_REQ) {}
    SKY_REQ = 0;
    sound_level(n);
    if (SKY_PIC != skies[n]) {
        u8 k = skies[n] & 31;
        if (k <= 10) unpack_sky(k - 1);
        SKY_PIC = skies[n];
        while (CLEARED != painted) {}
        CLEAR_REQ = painted ^ 0x4000;   /* once this is done the console has taken it */
        while (CLEARED != (painted ^ 0x4000)) {}
        CLEAR_REQ = painted;
        while (CLEARED != painted) {}
    }
    game_level(n);
    render_level(n);
    objects_level(n);
    menu_loaded();
    PAL_AT(0) = (u16) pals[n];
    PAL_AT(1) = pals[n] >> 16;
    PAL_REQ = PAL_REQ + 1;
    while (CLEARED != painted) {}
    CLEAR_REQ = painted ^ 0x4000;       /* the background that is there already has the last level's */
    while (CLEARED != (painted ^ 0x4000)) {}
    CLEAR_REQ = painted;
    while (CLEARED != painted) {}
    while (PALETTES != PAL_REQ) {}
}

static u16 sCounted[4];
static __attribute__((noinline)) int counted(void) { /* has any of it changed? */
    u16 now[4], i, new = 0;
    now[0] = (menu_on ? 32768 : 0) + gCoins;
    now[1] = gStarCount + (gReds << 8) + (objects_health() << 12);
    now[2] = gShown.timing ? gShown.time + 1 : 0;
    now[3] = objects_lives() << 8 | (gShown.how ? (u8) (gShown.y >> 1) : 0);
    for (i = 0; i < 4; i++) if (sCounted[i] != now[i]) { sCounted[i] = now[i]; new = 1; }
    return new;
}
enum { ICON_0 = 1, ICON_X = 11, ICON_COIN, ICON_STAR, ICON_RED, ICON_METER, ICON_HEAD = ICON_METER + 36, ICON_T, ICON_I, ICON_M, ICON_E, ICON_TICK }; /* tools/icons.py */
static void figure(int at, u16 v) { /* from the left on, as print_text_fmt_int */
    if (v > 99) { HUD_TEXT[at++] = ICON_0 + v / 100; v %= 100; HUD_TEXT[at++] = ICON_0 + v / 10; }
    else if (v > 9) HUD_TEXT[at++] = ICON_0 + v / 10;
    HUD_TEXT[at] = ICON_0 + v % 10;
}
static void counters(void) { /* the icons; their places are in snes/main.s */
    int i;
    for (i = 0; i < 15; i++) HUD_TEXT[i] = 0;
    for (i = 32; i < 48; i++) HUD_TEXT[i] = 0;
    counted();
    if (!gObjects || !menu_icons || menu_on) return;
    HUD_TEXT[0] = ICON_HEAD; HUD_TEXT[1] = ICON_X; figure(2, objects_lives());
    HUD_TEXT[32] = ICON_STAR; if (gStarCount < 100) HUD_TEXT[33] = ICON_X; figure(gStarCount < 100 ? 34 : 33, gStarCount);
    if (gLevel != 4 && gLevel != 10 && (gLevel < 12 || gLevel > 14)) { HUD_TEXT[36] = ICON_COIN; HUD_TEXT[37] = ICON_X; figure(38, gCoins); }   /* in the castle nobody counts */
    if (gShown.how && gShown.y < 260) { /* 240 lines are 184 here */
        METER_Y = (200 - gShown.y) * 49 >> 6;
        for (i = 0; i < 4; i++) HUD_TEXT[41 + i] = ICON_METER + 4 * objects_health() + i;
    }
    if (gReds) { HUD_TEXT[45] = ICON_RED; HUD_TEXT[46] = ICON_0 + gReds; }
    if (gShown.timing) { /* render_hud_timer: TIME 0'00"0 */
        u16 t = gShown.time, m = t / 1800, s;
        t -= m * 1800; s = t / 30; t -= s * 30;
        for (i = 0; i < 4; i++) HUD_TEXT[4 + i] = ICON_T + i;
        HUD_TEXT[8] = ICON_0 + m; HUD_TEXT[9] = ICON_TICK; HUD_TEXT[10] = ICON_0 + s / 10; HUD_TEXT[11] = ICON_0 + s % 10;
        HUD_TEXT[12] = HUD_TEXT[13] = ICON_TICK; HUD_TEXT[14] = ICON_0 + t / 3;
    }
}

const char *level_name(int n) {
    static const char names[ROM_LEVELS][20] = {
        "BOB-OMB BATTLEFIELD",
        "WHOMP'S FORTRESS   ",
        "COOL COOL MOUNTAIN ",
        "BOWSER'S DARK WORLD",
        "CASTLE GROUNDS     ",
        "SNOWMAN'S LAND     ",
        "JOLLY ROGER BAY    ",
        "LETHAL LAVA LAND   ",
        "TINY-HUGE ISLAND   ",
        "WET-DRY WORLD      ",
        "CASTLE COURTYARD   ",
        "BOWSER IN THE SKY  ",
        "CASTLE INSIDE      ",
        "CASTLE UPSTAIRS    ",
        "CASTLE BASEMENT    ",
        "BIG BOO'S HAUNT    ",
        "HAZY MAZE CAVE     ",
        "SHIFTING SAND LAND ",
        "PYRAMID            ",
        "PYRAMID'S TOP ROOM ",
        "TALL TALL MOUNTAIN ",
        "TICK TOCK CLOCK    ",
        "RAINBOW RIDE       ",
        "DIRE DIRE DOCKS    ",
        "DOCKS, SUBMARINE   ",
        "BOWSER'S FIRE SEA  ",
        "BOWSER ARENA 1     ",
        "BOWSER ARENA 2     ",
        "BOWSER ARENA 3     ",
        "PRINCESS'S SLIDE   ",
        "TOWER OF WING CAP  ",
        "METAL CAP CAVERN   ",
        "VANISH CAP MOAT    ",
        "WING MARIO RAINBOW ",
        "SECRET AQUARIUM    ",
        "COOL MOUNTAIN SLIDE",
        "JOLLY ROGER'S SHIP ",
        "VOLCANO            ",
        "IGLOO              ",
        "TINY ISLAND        ",
        "WIGGLER'S CAVE     ",
        "TALL MOUNTAIN SLIDE",
        "TALL M. SLIDE 2    ",
        "TALL M. SLIDE 3    ",
        "WET-DRY TOWN       ",
    };
    return names[n];
}
static __attribute__((noinline)) void hud(u16 fps10) {
    int i;
    for (i = 0; i < 32; i++) HUD_TEXT[i] = 0;
    if (sHud) { /* snes/main.s has only these: smalls */
        HUD_TEXT[22] = '0' + fps10 / 100;
        HUD_TEXT[23] = '0' + fps10 / 10 % 10;
        HUD_TEXT[24] = '.';
        HUD_TEXT[25] = '0' + fps10 % 10;
        HUD_TEXT[27] = '!'; HUD_TEXT[28] = '"'; HUD_TEXT[29] = '#';     /* FPS */
    }
    counters();
    HUD_REQ = HUD_REQ + 1;
}

#if !defined(SCRIPT) && !defined(MARKS)
static u8 sDemos;               /* which is next */
static __attribute__((noinline)) void begin(void) { /* the title, the files, the game */
    int old;
    menu_icons = 0; wipe_new(); gGoing = 0;
    if (gOver == 3) { gOver = 0; if (!sDemos) title_new(); }        /* after the last demo the logo comes again */
#ifdef OVER     /* to look at the game's end */
    gOver = 1;
#endif
    if (gOver == 2) { screen_cake(); gOver = 0; }
    film_ends();
    if (title(gOver)) { /* the next demo */
        static const u8 levels[] = { 26, 1, 2, 15, 6, 16, 29 };
        static const u32 at[] = ROM_DEMOS;
        gOver = 0; gAct = 1; gGod = 0; gSaves = 0; gFile = 0; save_load();
        gDemo = (const u8 *) 1;         /* the title's song goes on */
        level(levels[sDemos]); demo_new(ROM(at[sDemos]));
        if (++sDemos == 7) sDemos = 0;
        wipe_from(WIPE_STAR, 16);
        return;
    }
    gOver = 0;
    old = screen_files();
    gAct = 1; gGod = 0;
    level(4);
    menu_icons = 1;
    if (old) intro_arrive(-1328, 260, 4664, 0x8000); else intro_begin();
    wipe_from(old ? WIPE_PALE : WIPE_WHITE, old ? 16 : 90);
}
#endif

#ifdef EYES     /* the camera of each picture, to the emulator's log */
static __attribute__((noinline)) void tell(u16 w) { s8 i; for (i = 12; i >= 0; i -= 4) { u8 d = w >> i & 15; DEBUG_PORT(0) = d < 10 ? '0' + d : 'a' + d - 10; } DEBUG_PORT(0) = ' '; }
#endif
#include "snow.inc"

int main(void) {
    static u16 last, pictures; /* in memory: as registers the compiler gets main wrong (tools/overlap.py) */
    u16 n = 1, clock, since;
    { /* what the sections far.noinit hold (link.ld: tail, and behind it), and game/bits.inc's: no memory is empty when the power comes on */
        u16 *p;
        for (p = (u16 *) 0x41B000; p < (u16 *) 0x41BC00; p++) *p = 0;
        for (p = (u16 *) 0x41C000; p < (u16 *) 0x41C600; p++) *p = 0;
        for (p = (u16 *) 0x417E00; p < (u16 *) 0x418000; p++) *p = 0;
        for (p = (u16 *) 0x413C00; p < (u16 *) 0x414000; p++) *p = 0;         /* what else lies behind the pictures */
        for (p = (u16 *) 0x41C600; p < (u16 *) 0x41C800; p++) *p = 0;         /* struct Film: Peach stood in every level */
    }
    film_new(); menu_start(); title_new(); wipe_new();
    save_new();
    game_start();
#ifdef SCRIPT
    level(*sKeys++);
#elif defined MARKS
    level(*(const u8 *) 0xF20000); /* test/fps.sh */
    if (*(const u8 *) 0xF20001) song(*(const u8 *) 0xF20001); /* test/songs.sh */
#else
    begin(); n = SHOW_REQ + 1;
#endif
    paint(n);
    hud(0);
    since = clock = VBLANKS;
    for (;;) {
        u16 p, pressed, due; u8 steps;
#ifdef SCRIPT
        if (*sKeys == 0xFFFF) { const char *s = "FATAL done\n"; while (*s) DEBUG_PORT(0) = *s++; for (due = 1; due;) due = VBLANKS | 1; }
        DEBUG_PORT(3) = 0;
        due = 1;
#else
        due = (u16) (VBLANKS - clock) >> 1;
        if (due < 1) due = 1;
        if (due > 4) { due = 4; clock = VBLANKS - 8; }
        clock += due * 2;
#endif
        steps = due;
        do {
#if defined(SCRIPT) || defined(MARKS)
            p = pad();
#else
            { /* however long a picture takes, no press is lost */
                u16 t = clock - 2 * (due - 1), now = VBLANKS;
                if ((s16) (t - now) > 0) t = now;
                p = PADS(t - 1) | PADS(t - 2);
            }
#endif
            pressed = p & ~last;
            last = p;
            if (menu_on) {
                int to = menu_step(pressed);
                if (to != -1) hud(0);
#if !defined(SCRIPT) && !defined(MARKS)
                if (to == -3) { begin(); n = SHOW_REQ + 1; hud(0); since = clock = VBLANKS; pictures = 0; due = 1; paint(n); }
#endif
#if !defined(SCRIPT) && !defined(MARKS)
                if (to >= 0 && gChosen) { screen_stars(gChosen); gChosen = 0; n = SHOW_REQ + 1; paint(n); }
#endif
                if (to >= 0) { level(to); hud(0); wipe_from(WIPE_STAR, 16); since = clock = VBLANKS; pictures = 0; due = 1; }
                sound_step();
                continue;
            }
#if !defined(SCRIPT) && !defined(MARKS)
            {
                u8 now = intro_step(pressed);
                if (FILM->kind && menu_icons != (FILM->kind == FILM_INTRO && FILM->shot > 2)) { menu_icons ^= 1; counters(); HUD_REQ = HUD_REQ + 1; }
                if (now != MENU.was) { MENU.was = now; counters(); HUD_REQ = HUD_REQ + 1; }
                if (gDemo) { /* print_intro_text */
                    static u8 was;
                    u8 on = (gGlobalTimer & 31) < 20;
                    if (on != was) { was = on; title_press(on); }
                    if (pressed & PAD_START && !gGoing) { gDemo = 0; gOver = 3; }
                    p = pressed = 0;
                } else if (gGoing && gOver == 3) p = pressed = 0;
                else if (now) p = 0;         /* he comes by himself */
                else if ((pressed & PAD_START) && !wipe_on() && !FILM->kind) { menu_open(); if (menu_on) continue; }
            }
#endif
            if (pressed & PAD_SELECT) { if (p & PAD_X) { sHud ^= 1; hud(0); } else render_textures ^= 1; }
            game_step(p);
            sound_step();
            {
                int to;
#if !defined(SCRIPT) && !defined(MARKS)
                static struct Warp sTo __attribute__((section(".mos.far.noinit")));
                u8 done = wipe_step(due == 1), from = WIPE_STAR;
                if (gGoing) {           /* the game goes on behind it */
                    gWarp.area = -1;
                    if (!done) goto stays;
                    gGoing = 0; gWarp = sTo;
                    if (gOver) { begin(); n = SHOW_REQ + 1; hud(0); since = clock = VBLANKS; pictures = 0; due = 1; paint(n); goto stays; }
                    if (sTo.wipe == WIPE_TELE || sTo.wipe == WIPE_WHITE) from = sTo.wipe; else if (sTo.wipe == WIPE_CIRCLE && !sTo.how) from = WIPE_CIRCLE; else if (sTo.wipe >= WIPE_BLACK) from = WIPE_BLACK20;
                } else if (gObjects && (gOver || (gWarp.area >= 0 && !gWarp.keep))) { sTo = gWarp; gWarp.area = -1; gGoing = 1; song_fades(gOver ? 4 : sTo.area); wipe_into(gOver == 3 ? WIPE_BLACK20 : gOver == 2 ? WIPE_BLACKER : gOver ? WIPE_BOWSER : sTo.wipe); goto stays; }
#endif
                to = game_leaves();
                if (to >= 0) { if (to != gLevel) {
#if !defined(SCRIPT) && !defined(MARKS)
                    if (gChosen) { wipe_new(); screen_stars(gChosen); n = SHOW_REQ + 1; from = WIPE_PALE; }
#endif
                    level(to);
#if !defined(SCRIPT) && !defined(MARKS)
                    if (gChosen) { gChosen = 0; counters(); paint(n); since = VBLANKS; pictures = 0; }
#endif
                     clock = VBLANKS; due = 1; } game_arrive();
#if !defined(SCRIPT) && !defined(MARKS)
                    if (!gWarp.keep) wipe_from(from, from == WIPE_WHITE ? 26 : from == WIPE_TELE || from == WIPE_BLACK20 ? 20 : 16);
#endif
                }
#if !defined(SCRIPT) && !defined(MARKS)
            stays:;
#endif
            }
            game_camera(p);
        } while (--due);
        game_camera_place();
        game_pose();
#ifdef SCRIPT
        DEBUG_PORT(2) = 0;
#endif
        render_view(&gView);
        render_mario();
        render_looks();
        OBJ_IN; OBJ_OUT; /* from here on it is drawing: tools/objcost.py */
        OBJ_IN;
        objects_draw();
        OBJ_OUT;
        sHorizon = render_horizon();
        sTurn = gView.yaw;
        while (CLEARED != n) {} /* it was painted during the game's step */
        render_world((u8 *) 0x410000 + at(n));
        objects_box((u8 *) 0x410000 + at(n));
        menu_box((u8 *) 0x410000 + at(n));
#ifdef SCRIPT
        DEBUG_PORT(2) = 0;
        {
            const u16 *w = (const u16 *) (0x410000 + (u32) at(n));
            u16 a = 0, b = 0; int i;
            for (i = 0; i < WIDTH * HEIGHT / 2; i++) { a += w[i]; b += a; }
            word(a); word(b); word(gView.x); word(gView.y); word(gView.z); word(gView.yaw); word(gView.pitch); word(0);
#ifndef MORE_TRACE
            objects_log(word);
#endif
#ifdef MORE_TRACE
            { void game_trace(void (*)(u16)); game_trace(word); }
#endif

            DEBUG_PORT(2) = 0;
        }
#endif
#ifdef EYES
        tell(gView.x); tell(gView.y); tell(gView.z); tell(gView.yaw); tell(gView.pitch); tell(MENU.clock); tell(sHorizon); DEBUG_PORT(0) = 10;
#endif
        SHOW_AT(n) = at(n);
        snow_tell(n, steps);
        SHOW_REQ = n;
#ifdef OBJCOST
        OBJ_OUT;
#elif defined MARKS
        DEBUG_PORT(3) = 0; /* test/fps.sh */
#endif
        n++;
        while ((s16) (n - 3 - SHOWN) > 0) {} /* until its buffer is free */
        paint(n);
        SKY_REQ = 1;
        pictures++;
        if (counted()) { counters(); HUD_REQ = HUD_REQ + 1; }
        if ((u16) (VBLANKS - since) >= 60) { /* pictures a second, times 10 */
            u16 t = VBLANKS - since;
            hud((u16) (pictures * 600u) / t);
            since += t;
            pictures = 0;
        }
    }
}
