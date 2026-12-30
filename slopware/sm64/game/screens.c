/* The original's file select (src/menu/file_select.c) and star select (star_select.c): pictures of its own models from tools/screens.py, its letters and
   songs. The hand goes where the pad says; a page is the back of its button, which turns over on its way to the eye */
#include "game.h"
#include "sound.h"
#include "mul.h"
#include "rom.h"
#include "items.h"
#include "objects.h"
#include "shared.h"
#include "menu.h"
#include "text.h"
#include "screens.h"
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
#define PICTURE 0x410000
#define UNPACKED 0x421600       /* the level's place, which comes after these: SCREEN_STARS is at 430000 */
#define SOUND_AT 0x41C800       /* and that page before them */
#define AT(n) ((const u8 *) ((n) < SCREEN_SOUND ? UNPACKED + (u32) (n) : 0x430000 - SCREEN_STARS + (u32) (n)))
static void unpacked(void) { unpack_there(ROM_SCREENS0_); unpack_there(ROM_SCREENS1_); unpack_there(ROM_SCREENS2_); }     /* tools/pages.py: to these three places */
static u16 sWhen;
static s16 sHandX, sHandY;

u8 *screen_begin(void) { /* a picture that is free */
    static const u16 a[3] = { 0, 0x4000, 0x8000 };
    u16 n = SHOW_REQ + 1;
    while ((s16) (n - 3 - SHOWN) > 0) {}
    while (CLEARED != CLEAR_REQ) {}
    SHOW_AT(n) = a[n % 3];
    SNOW(n)[0] = 0;
    return (u8 *) PICTURE + a[n % 3];
}
void screen_end(void) { SHOW_REQ = SHOW_REQ + 1; while (SHOWN != SHOW_REQ) {} SKY_REQ = 1; }
u16 screen_steps(void) { /* waits for the next step; how many have gone by, of 30 a second */
    u16 n;
    while ((n = (u16) (VBLANKS - sWhen) >> 1) < 1) {}
    sWhen += n * 2;
    sound_step();
    return n > 8 ? 8 : n;
}
static u16 sSeen_;
u16 screen_pad(void) { /* what was down since the last time: however long a picture takes, no press is lost */
    u16 n = VBLANKS, p = 0;
    if ((u16) (n - sSeen_) > 15) sSeen_ = n - 15;
    if (sSeen_ == n) return PADS(n - 1);
    for (; sSeen_ != n; sSeen_++) p |= PADS(sSeen_);
    return p;
}
void screen_palette(u32 rom) { PAL_AT(0) = (u16) rom; PAL_AT(1) = rom >> 16; PAL_REQ = PAL_REQ + 1; while (PALETTES != PAL_REQ) {} sWhen = VBLANKS; }
void screen_copy(u8 *to, const u8 *from) { u16 i; for (i = 0; i < WIDTH * HEIGHT; i += 8) { u16 *t = (u16 *) (to + i); const u16 *f = (const u16 *) (from + i); t[0] = f[0]; t[1] = f[1]; t[2] = f[2]; t[3] = f[3]; } }
void screen_piece(u8 *picture, u32 piece, s16 x, s16 y) {
    const u8 *p = AT(piece);
    u8 w = p[2], h = p[3], i;
    x += (s8) p[0]; y += (s8) p[1];
    for (p += 4; h; h--, y++, p += w) {
        u8 *t = picture + WIDTH * y;
        if ((u16) y >= HEIGHT) continue;
        for (i = 0; i < w; i++) if (p[i] && (u16) (x + i) < WIDTH) t[x + i] = p[i];
    }
}
/* a button k of 16 steps on its way (bhv_menu_button_growing_from_main_menu): from c, 20000 away, to the middle, 2200 away, half round and up and down again. Its front is
   cut out of the picture; its back is a page */
struct Side { s16 x; u16 u, v; };
#define LEFTS ((struct Side *) render_space)
#define RIGHTS ((struct Side *) (render_space + 600))
#define FRONT (render_space + 1200)     /* 12 lines of 128 */
extern u8 render_space[];
struct Card { s16 x[4], y[4]; u16 u[4], v[4]; s16 top, end; };
#define CARD ((struct Card *) (render_space + 2736))
static __attribute__((noinline)) u8 card_corners(const u8 *c, u8 k) { /* 1: its back is seen */
    static const s8 kCorner[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
    struct Card *q = CARD;
    s16 far = 20000 - (2225 * k >> 1), p = (k < 8 ? k : 16 - k) << 11;
    u16 yaw = (u16) k << 11;
    s32 x0 = (s32) ((s16) c[0] - 64) * 172 * (16 - k) >> 4, y0 = (s32) (46 - (s16) c[1]) * 180 * (16 - k) >> 4;
    u8 i, over;
    for (i = 0; i < 4; i++) {
        s16 a = kCorner[i][0] * 1215, b = kCorner[i][1] * 911, z = mul_q15(b, sine(p)), d = far - (mul_q15(z, cosine(yaw)) - mul_q15(a, sine(yaw)));
        q->x[i] = 64 * 16 + (x0 + mul_q15(a, cosine(yaw)) + mul_q15(z, sine(yaw))) * 1856 / d;
        q->y[i] = 46 * 16 - (y0 + mul_q15(b, cosine(p))) * 1777 / d;
    }
    over = (s32) (q->x[1] - q->x[0]) * (q->y[2] - q->y[0]) < (s32) (q->x[2] - q->x[0]) * (q->y[1] - q->y[0]);
    for (i = 0; i < 4; i++) {
        if (over) { q->u[i] = kCorner[i][0] > 0 ? 0 : 0x7FFF; q->v[i] = kCorner[i][1] > 0 ? 0 : (HEIGHT << 8) - 1; }
        else { q->u[i] = kCorner[i][0] > 0 ? 0xF00 : 0x100; q->v[i] = kCorner[i][1] > 0 ? 0x100 : 0xB00; }
    }
    return over;
}
static __attribute__((noinline)) void card_edge(u8 a, u8 b) {
    struct Card *c = CARD;
    s16 r, h, n;
    if (c->y[a] > c->y[b]) { r = a; a = b; b = r; }
    r = (c->y[a] + 15) >> 4; n = (c->y[b] + 15) >> 4; h = c->y[b] - c->y[a];
    if (r < 0) r = 0; if (n > HEIGHT) n = HEIGHT;
    if (r < c->top) c->top = r; if (n > c->end) c->end = n;
    for (; r < n; r++) {
        s16 t = (s32) (r * 16 - c->y[a]) * 256 / h, x = (c->x[a] + ((s32) (c->x[b] - c->x[a]) * t >> 8) + 15) >> 4;
        u16 u = c->u[a] + (((s32) c->u[b] - c->u[a]) * t >> 8), v = c->v[a] + (((s32) c->v[b] - c->v[a]) * t >> 8);
        struct Side *l = &LEFTS[r];
        if (x < l->x) { l->x = x; l->u = u; l->v = v; }
        l = &RIGHTS[r];
        if (x > l->x) { l->x = x; l->u = u; l->v = v; }
    }
}
static __attribute__((noinline)) void card_row(u8 *t, const u8 *from, u8 r) {
    s16 a = LEFTS[r].x, b = RIGHTS[r].x, n = b - a, du, dv;
    u16 g = LEFTS[r].u, h = LEFTS[r].v;
    if (n <= 0) return;
    du = ((s32) RIGHTS[r].u - g) / n; dv = ((s32) RIGHTS[r].v - h) / n;
    if (a < 0) { g -= a * du; h -= a * dv; a = 0; }
    if (b > WIDTH) b = WIDTH;
    for (; a < b; a++, g += du, h += dv) t[a] = from[((h & 0xFF00) >> 1) + (g >> 8)];
}
static __attribute__((noinline)) void card_drawn(u8 *to, const u8 *back, const u8 *c, u8 k) {
    u8 i, j;
    for (i = 0; i < 12; i++) for (j = 0; j < 16; j++) { u8 *q = to + WIDTH * (c[1] - 6 + i) + c[0] - 8; FRONT[WIDTH * i + j] = q[j]; }
    for (i = 0; i < 12; i++) for (j = 0; j < 16; j++) { u8 *q = to + WIDTH * (c[1] - 6 + i) + c[0] - 8; q[j] = q[-1 - (j & 3)]; }      /* it is no longer there */
    if (!card_corners(c, k)) back = FRONT;
    for (i = 0; i < HEIGHT; i++) { LEFTS[i].x = 0x7FFF; RIGHTS[i].x = -0x7FFF; }
    CARD->top = HEIGHT; CARD->end = 0;
    for (i = 0; i < 4; i++) card_edge(i, (i + 1) & 3);
    for (i = CARD->top; i < CARD->end; i++) card_row(to + WIDTH * i, back, i);
}

/* ---------- the files ---------- */
enum { MAIN, SCORES, COPY, ERASE, LIST, SOUNDS };
#define PAGE_AT(n) ((n) == SOUNDS ? (const u8 *) SOUND_AT : AT(SCREEN_FILES + (u32) (WIDTH * HEIGHT) * (n)))
#define FILE_ MENU.file
#define PAGE_ MENU.screen
#define ON MENU.button
#define STAGE MENU.stage        /* copying: 1 + from; erasing: 1 + which; a list's pages */
#define SAID MENU.said
static const u8 kMainAt[8][2] = { { 27, 30 }, { 73, 30 }, { 27, 45 }, { 73, 45 }, { 27, 65 }, { 52, 65 }, { 76, 65 }, { 101, 65 } };
static const u8 kSubAt[7][2] = { { 25, 29 }, { 73, 29 }, { 25, 46 }, { 73, 46 }, { 25, 66 }, { 64, 66 }, { 103, 66 } };
static const u8 kSoundAt[3][2] = { { 35, 46 }, { 64, 46 }, { 93, 46 } };
static u8 on_which(void) { /* check_clicked_button: the button that the hand is on, or 255 */
    const u8 (*q)[2] = PAGE_ == MAIN ? kMainAt : PAGE_ == SOUNDS ? kSoundAt : kSubAt;
    u8 i, n = PAGE_ == MAIN ? 8 : PAGE_ == SOUNDS ? 3 : 7;
    for (i = 0; i < n; i++) { s16 x = (sHandX >> 2) - q[i][0], y = (sHandY >> 2) - q[i][1]; if (x < 10 && x > -10 && y < 8 && y > -8) return i; }
    return 255;
}

static __attribute__((noinline)) void files_drawn(u8 *to, u8 page) {
    static const u16 kOld[4] = { PIECE_OLD0 - PIECE_OLD0, PIECE_OLD1 - PIECE_OLD0, PIECE_OLD2 - PIECE_OLD0, PIECE_OLD3 - PIECE_OLD0 }, kOlder[4] = { PIECE_OLDER0 - PIECE_OLD0, PIECE_OLDER1 - PIECE_OLD0, PIECE_OLDER2 - PIECE_OLD0, PIECE_OLDER3 - PIECE_OLD0 };
    u8 i;
    screen_copy(to, PAGE_AT(page));
    if (page == SOUNDS) { screen_piece(to, sound_sides() == 0 ? PIECE_BIG0 : sound_sides() == 1 ? PIECE_BIG1 : PIECE_BIG2, 0, 0); return; }
    if (page != LIST) for (i = 0; i < 4; i++) if (save_stars(i) >= 0) screen_piece(to, (u32) PIECE_OLD0 + (page == MAIN ? kOld[i] : kOlder[i]), 0, 0);
}
static void score(u8 x, u8 y, u16 stars) { text_at(x, y); text_font(HUD); text_put(stars < 100 ? "@+" : "@"); text_number(stars); }
static __attribute__((noinline)) void files_words(void) {
    static const char kNames[4][8] = { "MARIO A", "MARIO B", "MARIO C", "MARIO D" }, kTitles[4][12] = { "SELECT FILE", "CHECK FILE", "COPY FILE", "ERASE FILE" },
        kLow[4][4][7] = { { "SCORE", "COPY", "ERASE", "" }, { "RETURN", "COPY", "ERASE", "" }, { "RETURN", "SCORE", "ERASE", "" }, { "RETURN", "SCORE", "COPY", "" } };
    static const char kSides[3][8] = { "STEREO", "MONO", "HEADSET" };
    u8 i;
    text_begin();
    if (PAGE_ == SOUNDS) {
        text_centre(128, 27, HUD, "SOUND SELECT");
        for (i = 0; i < 3; i++) text_centre(kSoundAt[i][0] * 2, 110, WORDS, kSides[i]);
        text_shown();
        return;
    }
    if (PAGE_ == LIST) {
        text_centre(128, 20, HUD, kNames[FILE_]);
        for (i = 0; i < 4; i++) {
            u8 c = STAGE * 4 + i + 1, coins, bits = save_course(FILE_, c & 15, &coins), n = 0, y = 42 + 26 * i;
            text_line(28, y, WORDS, objects_name(c == 16 ? 194 : 169 + c, 0));
            for (; bits; bits >>= 1) n += bits & 1;
            text_at(176, y); text_font(SMALL); text_put("*+"); text_number(n);
            if (c < 16) { text_put(" #+"); text_number(coins); }
        }
        text_centre(128, 150, SMALL, "MORE");
        text_shown();
        return;
    }
    if (SAID == 1) text_centre(128, 25, WORDS, "NO SAVED DATA EXISTS");
    else if (PAGE_ == COPY && STAGE) text_centre(128, 25, WORDS, SAID == 2 ? "NO EMPTY FILE" : "COPY IT TO WHERE?");
    else if (SAID == 3) text_centre(128, 25, WORDS, "COPYING COMPLETED");
    else if (SAID == 4) { text_centre(108, 25, WORDS, kNames[FILE_]); text_put(" JUST ERASED"); }
    else if (PAGE_ == ERASE && STAGE) { text_line(72, 25, WORDS, "SURE?"); text_line(MENU.yes == 1 ? 109 : 117, 25, WORDS, MENU.yes == 1 ? ">YES" : "YES"); text_line(MENU.yes == 2 ? 142 : 150, 25, WORDS, MENU.yes == 2 ? ">NO" : "NO"); }
    else text_centre(128, 23, HUD, kTitles[PAGE_]);
    for (i = 0; i < 4; i++) {
        u8 x = i & 1 ? 166 : 74, y = i & 2 ? 80 : 48;
        s16 n = save_stars(i);
        text_line(x, y, SMALL, kNames[i]);
        if (n >= 0) score(x, y + 11, n); else text_line(x, y + 11, HUD, "NEW");
    }
    if (PAGE_ == MAIN) text_centre(kMainAt[7][0] * 2, 144, WORDS, kSides[sound_sides()]);
    for (i = 0; i < 4; i++) if (kLow[PAGE_][i][0]) text_centre((PAGE_ == MAIN ? kMainAt : kSubAt)[4 + i][0] * 2, 144, WORDS, kLow[PAGE_][i]);
    text_shown();
}
static void turns(u8 under, const u8 *back, const u8 *c, u8 away) { /* 16 steps: a button of that page comes, or goes back */
    u8 k;
    for (k = 1; k < 16;) { u8 *to = screen_begin(); files_drawn(to, under); card_drawn(to, back, c, away ? 16 - k : k); screen_end(); k += screen_steps(); }
}
static void to_page(u8 page) { /* out of its button, or back into it */
    u8 from = PAGE_, small = from == MAIN || page == LIST ? page : from;
    static const u8 kFrom[6] = { 0, 4, 5, 6, 0, 7 };
    text_none();
    sound_on(page == MAIN || from == LIST ? SND_CAMERA_ZOOM_OUT : SND_CAMERA_ZOOM_IN, 230);
    turns(small == page ? from : page, PAGE_AT(small), small == LIST ? kSubAt[FILE_] : kMainAt[kFrom[small]], small != page);
    PAGE_ = page; STAGE = 0; SAID = 0;
    files_words();
}
static u8 any(void) { u8 i; for (i = 0; i < 4; i++) if (save_stars(i) >= 0) return 1; return 0; }

int screen_files(void) { /* which file; then its game begins. gFile; 1: it has been played before */
    static const u8 kLow[4][3] = { { SCORES, COPY, ERASE }, { MAIN, COPY, ERASE }, { MAIN, SCORES, ERASE }, { MAIN, SCORES, COPY } };
    u16 last = screen_pad(), pad, pressed;
    u8 held = 0, fast = 0;
    text_none();
    { u16 i; for (i = 0; i < 48; i++) HUD_TEXT[i] = 0; HUD_REQ = HUD_REQ + 1; }
    PAGE_ = MAIN; ON = gFile; STAGE = SAID = 0; sHandX = 64 * 4; sHandY = 46 * 4;
    unpacked();
    screen_palette(UNPACKED);
    song(SONG_FILES);
    sound_sides_are(sound_sides());
    files_words();
    for (;;) {
        u8 *to = screen_begin(), n;
        files_drawn(to, PAGE_);
        if (PAGE_ != LIST) screen_piece(to, held ? PIECE_GRAB : PIECE_HAND, sHandX >> 2, sHandY >> 2);
        screen_end();
        n = screen_steps();
        held = held > n ? held - n : 0;
        pad = screen_pad(); pressed = pad & ~last; last = pad;
        if (PAGE_ != LIST) { /* handle_controller_cursor_input */
            if (!(pad & (PAD_LEFT | PAD_RIGHT | PAD_UP | PAD_DOWN))) fast = 0;
            for (; n; n--) {
                u8 v = 4 + fast;
                if (fast < 10) fast += 2;
                if (pad & PAD_LEFT) sHandX -= v; if (pad & PAD_RIGHT) sHandX += v; if (pad & PAD_UP) sHandY -= v; if (pad & PAD_DOWN) sHandY += v;
            }
            if (sHandX < 11 * 4) sHandX = 11 * 4; if (sHandX > 117 * 4) sHandX = 117 * 4; if (sHandY < 12 * 4) sHandY = 12 * 4; if (sHandY > 80 * 4) sHandY = 80 * 4;
        }
        if (PAGE_ == ERASE && STAGE) { /* print_erase_menu_prompt */
            s16 x = sHandX >> 2;
            u8 yes = sHandY > 20 * 4 ? 0 : x >= 55 && x < 69 ? 1 : x >= 73 && x < 86 ? 2 : 0;
            if (yes != MENU.yes) { MENU.yes = yes; files_words(); }
        }
        if (!pressed) continue;
        if (PAGE_ == LIST) {
            if (pressed & PAD_Y || STAGE == 3) { to_page(SCORES); continue; }
            STAGE++; sound_on(SND_FILE_CLICK, 220); files_words(); continue;
        }
        if (pressed & PAD_Y) { if (STAGE) { STAGE = 0; files_words(); } else if (PAGE_ != MAIN) to_page(MAIN); continue; }
        if (!(pressed & (PAD_A | PAD_B | PAD_START))) continue;
        held = 4;
        if (PAGE_ == ERASE && STAGE) {
            if (MENU.yes == 1) { save_erase(FILE_); SAID = 4; sound_on(SND_WAAAOOOW, 230); } else if (MENU.yes == 2) sound_on(SND_FILE_CLICK, 220); else continue;
            STAGE = 0; files_words(); continue;
        }
        ON = on_which();
        if (ON == 255) continue;
        if (PAGE_ == SOUNDS) { sound_sides_are(ON); sound_on(SND_FILE_CLICK, 220); to_page(MAIN); continue; }
        if (ON > 3) {
            u8 p = PAGE_ == MAIN && ON == 7 ? SOUNDS : kLow[PAGE_][ON - 4];
            if (PAGE_ != MAIN) { sound_on(SND_FILE_CLICK, 220); to_page(MAIN); }
            if (p != MAIN) { to_page(p); if (p != SOUNDS && !any()) { SAID = 1; files_words(); } }
            continue;
        }
        {
            u8 old = save_stars(ON) >= 0;
            FILE_ = ON;
            if (PAGE_ == MAIN) break;
            SAID = 0;
            if (PAGE_ == SCORES) { if (old) { to_page(LIST); continue; } sound_on(SND_CAMERA_BUZZ, 220); }
            else if (PAGE_ == ERASE) { if (old) { STAGE = 1 + ON; MENU.yes = 0; sound_on(SND_FILE_CLICK, 220); } else sound_on(SND_CAMERA_BUZZ, 220); }
            else if (!STAGE) {
                if (old) { u8 i; STAGE = 1 + ON; SAID = 2; for (i = 0; i < 4; i++) if (save_stars(i) < 0) SAID = 0; }
                sound_on(old && !SAID ? SND_FILE_CLICK : SND_CAMERA_BUZZ, 220);
            } else if (!old) { save_copy(STAGE - 1, ON); STAGE = 0; SAID = 3; sound_on(SND_STAR_SOUND, 220); }
            else sound_on(SND_CAMERA_BUZZ, 220);
            files_words();
        }
    }
    sound_on(SND_STAR_SOUND_OKEY_DOKEY, 255);
    text_none();
    turns(MAIN, PAGE_AT(LIST), kMainAt[ON], 0);
    gFile = ON; gSaves = 1;
    return save_load();
}

/* ---------- a course's stars ---------- */
void screen_stars(u8 course) { /* gAct is what he chooses */
    u8 bits = objects_stars_of(course), got = 0, seen = 0, first = 0xFF, i, on, count = 0, was = 0xFF;
    u16 last = screen_pad(), pad, pressed, turn = 0, time = 0, held = 0;
    for (i = 0; i < 6; i++) got += bits >> i & 1;
    for (i = 0; i < got; seen++) if (bits >> seen & 1) i++; else if (first == 0xFF) first = seen;
    if (seen == got && seen < 6) first = seen++;
    if (got == 6) first = 5;
    on = first;
    text_none();
    for (count = 0; count < 48; count++) if (count < 15 || count > 31) HUD_TEXT[count] = 0;
    HUD_REQ = HUD_REQ + 1;
    { u8 *to = screen_begin(); u16 k; for (k = 0; k < WIDTH * HEIGHT; k += 2) *(u16 *) (to + k) = 0; screen_end(); }
    unpacked();
    screen_palette(UNPACKED + 512);
    song(SONG_STARS);
    for (;;) {
        u8 *to = screen_begin();
        screen_copy(to, AT(SCREEN_STARS));
        for (i = 0; i < seen; i++) {
            s16 x = 64 + (s16) (((s32) (seen - 1) * -75 + i * 152) * 365 >> 12);
            u8 is = bits >> i & 1;
            static const u16 kTaken[16] = { TURNS_TAKEN }, kClear[16] = { TURNS_CLEAR };
            screen_piece(to, (u32) PIECE_TAKEN0 + (i == on ? (is ? kTaken : kClear)[turn >> 2 & 15] : is ? PIECE_TAKEN - PIECE_TAKEN0 : PIECE_CLEAR - PIECE_TAKEN0), x, 25);
        }
        if (bits & 64) { static const u16 kSmall[16] = { TURNS_TAKENSMALL }; screen_piece(to, (u32) PIECE_TAKEN0 + kSmall[turn >> 2 & 15], 97, 44); }
        screen_end();
        if (on != was) {
            u8 best = objects_best(course);
            was = on;
            text_begin(); text_dark(1);
            for (i = 0; i < seen; i++) { text_at((u16) (156 - (seen - 1) * 17 + i * 34) * 4 / 5, 29); text_font(SMALL); text_number(i + 1); }
            text_centre(128, 62, SMALL, objects_name(169 + course, on + 1));
            if (best) { text_line(80, 82, WORDS, "MY SCORE"); text_dark(0); text_at(140, 81); text_font(HUD); text_put("#+"); text_number(best); text_dark(1); }
            text_centre(128, 150, WORDS, objects_name(169 + course, 0));
            text_dark(0);
            text_at(course < 10 ? 121 : 114, 121); text_font(HUD); text_number(course);
            text_shown();
        }
        i = screen_steps(); turn += i; time += i;
        pad = screen_pad(); pressed = pad & ~last; last = pad;
        if (!(pad & (PAD_LEFT | PAD_RIGHT))) held = 0; else if ((held += i) > 10) { held = 8; pressed |= pad & (PAD_LEFT | PAD_RIGHT); }     /* handle_menu_scrolling */
        if (time > 10 && pressed & (PAD_A | PAD_B | PAD_START)) break;
        if (pressed & (PAD_LEFT | PAD_RIGHT)) { /* those that he has, and the first that he has not */
            s8 by = pressed & PAD_RIGHT ? 1 : -1, n = on;
            do n += by; while (n >= 0 && n < seen && !(bits >> n & 1) && n != (s8) first);
            if (n >= 0 && n < seen) { on = n; sound_on(SND_SELECT, 220); }
        }
    }
    sound_on(SND_LETS_A_GO, 255);
    gAct = 1 << on;
    for (i = 0; i < 24;) i += screen_steps();
    text_none();
}

/* ---------- the picture goes and comes: play_transition, level_trigger_warp of the original. The holes are the console's windows: snes/main.s, wipe */
static struct { u8 kind, t, n, wait, into; } sWipe __attribute__((section(".mos.far.noinit")));
static __attribute__((noinline)) void hole(u8 kind, s16 r) { /* r: of 200, its half diagonal; the picture's points are not square here */
    const s8 *shape = (const s8 *) ROM(ROM_WIPES) + (kind == WIPE_PALE ? 0 : (u16) kind << 8);
    s16 rx = r * 13 >> 4, ry = r * 49 >> 6, at = 0, by = 0;
    u8 *w = WIPES, j;
    if (ry > 0) { by = 16384 / ry; }
    for (j = 0; j < 92; j++, w += 5) {
        s16 dy = 2 * j - 91, v[4];
        const s8 *a, *b;
        u8 i, f, l = 255, r = 0, m = 255, n = 0;        /* the screen may be reading a line: only what it shall be is written, two at once */
        w[0] = 2;
        if (dy <= -ry || dy >= ry) { at = -1; goto set; }
        if (at < 0 || j == 0) at = 8192 + mul_32(dy, 8192) / ry - 128;
        a = shape + ((at < 0 ? 0 : at >> 8) << 2); b = a < shape + 252 ? a + 4 : a; f = (at & 255) >> 1;
        for (i = 0; i < 4; i++) {
            s16 d = b[i] - a[i];
            v[i] = a[i];
            if (d < 48 && d > -48) v[i] += d * f >> 7;
        }
        at += by; if (at < 0) at = 0;
        if (v[0] >= v[1]) goto set;
        for (i = 0; i < 4; i++) { s16 x = 128 + (mul_32(v[i], rx) >> 7); v[i] = x < 0 ? 0 : x > 255 ? 255 : x; }
        l = v[0]; r = v[1];
        if (v[3] > v[2] + 1) {
            m = v[2]; n = v[3];
            if ((j & 1) && (m > 150 || n < 106)) { u8 k = m; m = 255 - n; n = 255 - k; }    /* two eyes, one window: in turn */
        }
set:
        *(u16 *) (w + 1) = l | (u16) r << 8; *(u16 *) (w + 3) = m | (u16) n << 8;
    }
    w[0] = 0;
}
void wipe_new(void) { WIPE = 0; sWipe.n = 0; }
void wipe_from(u8 kind, u8 n) { sWipe.kind = kind; sWipe.t = 0; sWipe.n = n; sWipe.wait = 0; sWipe.into = 0; wipe_step(1); }
void wipe_into(u8 kind) {
    static const u8 k[][2] = { { 0, 20 }, { 0, 20 }, { 0, 32 }, { 0, 48 }, { 20, 20 }, { 0, 30 }, { 45, 30 }, { 0, 20 }, { 0, 30 }, { 0, 20 }, { 0, 60 } };
    sWipe.kind = kind; sWipe.t = 0; sWipe.wait = k[kind][0]; sWipe.n = k[kind][1]; sWipe.into = 1;
}
void wipe_to(u8 kind, u8 n) { wipe_into(kind); sWipe.wait = 0; sWipe.n = n; }
/* what the ending says and shows: game/ending.inc */
void film_words(const char *page) { SHARED(118) = (u16) (u32) page; SHARED(120) = (u32) page >> 16; TEXT_REQ = TEXT_REQ + 1; HUD_REQ = HUD_REQ + 1; }
void film_fades(u8 into, u8 time) {
#if !defined(SCRIPT) && !defined(MARKS)
    if (into) wipe_to(WIPE_WHITE, time); else wipe_from(WIPE_WHITE, time);
#endif
}
void screen_cake(void) { /* levels/ending/script.c */
    u16 t = 0, k = 0xFF, n, i;
    const u8 *from = AT(512);
    unpack_there(ROM_CAKE);
    menu_icons = 0; HUD_REQ = HUD_REQ + 1; text_none();
    for (i = 0; i < 2; i++) { screen_fade(UNPACKED, 0, 0); if (!i) { screen_copy(screen_begin(), from); screen_end(); film_new(); wipe_new(); } }
    song_softer(8, 0);
    for (;;) {
        n = t < 75 ? t * 16 / 75 : 16;
        if (n != k) { k = n; screen_fade(UNPACKED, n, 0); }
        if (t < 200) { u16 was = t; t += screen_steps(); if (was < 195 && t >= 195) sound_on(SND_THANK_YOU, 255); } else screen_steps();
        if (screen_pad() & PAD_START && t >= 195) break;
    }
    for (n = 16; n--;) { screen_fade(UNPACKED, n, 0); screen_steps(); }
}
u8 wipe_on(void) { return sWipe.n; }
u8 wipe_step(u8 show) { /* 1: that was the last one. show: a picture follows */
    u8 t = sWipe.t, n = sWipe.n - 1, k = sWipe.kind;
    if (!sWipe.n) return 0;
    if (sWipe.wait) { sWipe.wait--; return 0; }
    if (!show && t < n) {}
    else if (k >= WIPE_TELE && k != WIPE_PALE) { u8 c = (u16) t * 31 / n; WIPE = (k >= WIPE_BLACK ? 0x300 : 0x200) | (sWipe.into ? c : 31 - c); }
    else {
        s16 small = k == WIPE_MARIO || k == WIPE_BOWSER ? 16 : 0, r = mul_32(200 - small, t) / n;
        hole(k, sWipe.into ? 200 - r : small + r);
        WIPE = k == WIPE_PALE ? 0x180 : 0x100;
    }
    if (++sWipe.t <= n) return 0;
    if (!sWipe.into) WIPE = 0;
    sWipe.n = 0;
    return 1;
}

#ifndef ON_PC
#pragma clang attribute pop
#endif
