/* The original's beginning: its logo comes near and goes (levels/intro/script.c, src/menu/intro_geo.c), then his head, drawn live (tools/head.py from src/goddard; sa1/head.S)
   over the tiles, in the order of frames of animate_mario_head_normal and _gameover (shape_helper.c). Data: tools/titles.py, tools/head2.py */
#include "game.h"
#include "sound.h"
#include "rom.h"
#include "items.h"
#include "shared.h"
#include "menu.h"
#include "text.h"
#include "titles.h"
#include "head.h"
#include "rommap.h"
u8 *screen_begin(void); void screen_end(void); u16 screen_steps(void); u16 screen_pad(void); void screen_palette(u32);
extern u8 render_space[];              /* the renderer's, which does nothing now */
extern struct { u32 from; u16 to, lines; } head_tile_in;
void head_tile(void); void head_tiles(void); void head_sums(void); void head_draw(u16 to);
#define NUMBER(n) (*(volatile s16 *) (0x000300 + 2 * (n)))
#define NUMBERS (3 * HEAD_PATTERNS + HEAD_LIGHTS + HEAD_REDS + 1)    /* the last: how far the camera is */
#define NOINLINE __attribute__((noinline))
#define FADED ((u16 *) (render_space + 9100))
#define T(n) (0x430000ul + (n))         /* where title() unpacks it: a level's things are there otherwise */
extern struct { u32 from, to; } lz_in;
void lz(void);                          /* sa1/head.S */
#define FAR __attribute__((section(".mos.far.noinit.menu")))       /* title_new, title begin them */
FAR u8 sSeen;                           /* the logo comes once */
FAR u16 sFrame;
FAR u8 sHow, sNods;                     /* animate_mario_head_*'s state, nods */

void title_new(void) { sSeen = 0; }
void screen_fade(u32 rom, u8 k, u8 white) { /* k of 16 of a palette, the rest black (0) or white (1); 2: only the sprites' part, from black */
    const u16 *f = (const u16 *) ROM(rom);
    u16 i, up = white == 1 ? (16 - k) * 31 : 0;
    u8 *part = render_space + 9620;
    if (white == 2) for (i = 0; i < 240; i++) FADED[i] = f[i];
    for (i = 0; i < 32; i++) part[i] = (i * k + up) >> 4;
    for (i = white == 2 ? 240 : 0; i < 256; i++) { u16 c = f[i]; FADED[i] = part[c & 31] | (u16) part[c >> 5 & 31] << 5 | (u16) part[c >> 10 & 31] << 10; }
    PAL_AT(0) = (u16) (u32) FADED; PAL_AT(1) = (u32) FADED >> 16;
    PAL_REQ = PAL_REQ + 1;
    while (PALETTES != PAL_REQ) {}
}
static void black(u8 *to) { u16 i; u16 *t = (u16 *) to; for (i = 0; i < WIDTH * HEIGHT / 2; i += 4) t[i] = t[i + 1] = t[i + 2] = t[i + 3] = 0; }
static __attribute__((noinline)) void logo(u8 *to, u16 sx, u16 sy) { /* about the middle; 256ths */
    s16 x0 = 64 + (s16) (((s32) (LOGO_X - 64) * sx) >> 8), x1 = 64 + (s16) (((s32) (LOGO_X + LOGO_W - 64) * sx) >> 8);
    s16 y0 = 46 + (s16) (((s32) (LOGO_Y - 46) * sy) >> 8), y1 = 46 + (s16) (((s32) (LOGO_Y + LOGO_H - 46) * sy) >> 8), y;
    u16 du, dv, u = 0, v = 0, w;
    if (x1 - x0 < 2 || y1 - y0 < 2) return;
    du = (u16) (LOGO_W * 256u) / (u16) (x1 - x0); dv = (u16) (LOGO_H * 256u) / (u16) (y1 - y0);
    if (x0 < 0) { u = du * (u16) -x0; x0 = 0; }
    if (y0 < 0) { v = dv * (u16) -y0; y0 = 0; }
    if (x1 > WIDTH) x1 = WIDTH; if (y1 > HEIGHT) y1 = HEIGHT;
    w = x1 - x0; to += WIDTH * y0 + x0;
    for (y = y0; y < y1; y++, v += dv, to += WIDTH) {
        const u8 *f = (const u8 *) ROM(T(TITLE_LOGO)) + LOGO_W * (v >> 8);
        u16 a = u, i;
        for (i = 0; i < w; i++, a += du) to[i] = f[a >> 8];
    }
}
static __attribute__((noinline)) void splash(void) {
    static const u16 kIn[20][2] = { /* intro_seg7_table_0700C790: across, high */
        { 4, 13 }, { 38, 48 }, { 121, 134 }, { 224, 242 }, { 320, 343 }, { 380, 408 }, { 315, 400 }, { 234, 346 }, { 262, 311 }, { 287, 281 },
        { 263, 245 }, { 239, 269 }, { 255, 257 }, { 274, 246 }, { 255, 255 }, { 254, 257 }, { 260, 252 }, { 252, 258 }, { 256, 256 }, { 259, 256 } },
        kOut[16] = { 256, 253, 244, 229, 211, 190, 166, 141, 115, 90, 66, 45, 27, 12, 3, 0 };
    u16 t = 0, said = 0, shown = 0;
    screen_palette(T(0));
    sound_on(SND_ITS_A_ME, 255);
    while (t < 91) {
        u8 *to = screen_begin();
        black(to);
        if (t < 20) logo(to, kIn[t][0], kIn[t][1]); else { u16 k = t < 75 ? 256 : kOut[t - 75]; logo(to, k, k); }
        if (t >= 75) screen_fade(T(0), t > 90 ? 0 : 16 - (t - 75), 0);
        screen_end();
        said = t < 20 ? 0 : t > 29 ? 11 : t - 18;       /* (c) and TM: geo_intro_tm_copyright, a tenth more each step; they go with the logo */
        if (said != shown) {
            screen_fade(T(0), said < 2 ? 0 : (said - 1) * 13 >> 3, 2);
            if (!shown) { text_begin(); text_at(77, 140); text_font(HUD); text_put("[\\]`{|}"); text_at(214, 34); text_put(";"); text_shown(); }
            shown = said;
        }
        t += screen_steps();
        if (screen_pad() & PAD_START && t > 20 && t < 75) t = 75;
    }
    text_none();
}
static __attribute__((noinline)) void numbers(u16 frame) { /* of the head, in this frame */
    const u16 *when = (const u16 *) ROM(ROM_HEAD + HEAD_AT_WHEN);
    const u8 *a, *shift = (const u8 *) ROM(ROM_HEAD + HEAD_AT_KEYS);
    u16 lo = 0, hi = HEAD_KEYS - 1, i, t;
    while (hi - lo > 1) { u16 m = (lo + hi) >> 1; if (when[m] <= frame) lo = m; else hi = m; }
    a = shift + NUMBERS + lo * (NUMBERS / 2 * 3);
    t = (u16) ((frame - when[lo]) << 8) / (u16) (when[hi] - when[lo]);
    for (i = 0; i < NUMBERS; i++) { /* 12 bits each */
        const u8 *n = a + NUMBERS / 2 * 3;
        s16 x, y;
        if (i & 1) { x = (s16) (a[1] | (u16) a[2] << 8) >> 4; y = (s16) (n[1] | (u16) n[2] << 8) >> 4; a += 3; }
        else { x = (s16) ((a[0] | (u16) a[1] << 8) << 4) >> 4; y = (s16) ((n[0] | (u16) n[1] << 8) << 4) >> 4; }
        NUMBER(i) = (s16) (x << shift[i]) + (s16) (((s32) (s16) (y - x) * (s16) t) >> 8 << shift[i]);
    }
}
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
#include "face.inc"
#ifndef ON_PC
#pragma clang attribute pop
#endif
FAR u16 sStill;
static void next_frame(void) { /* animate_mario_head_*: the head goes on until frame 660 when the hand holds something, and stays there a while */
    u8 holds = FACE->holds;
    if (sHow != 5 && sHow != 7) sFrame++;
    if (sHow == 1) { if (sFrame == 166) { sFrame = 69; sHow = 4; } }
    else if (sHow == 2) { if (sFrame == 810) { sFrame = 750; if (!--sNods) { sHow = 3; return; } } if (holds) sHow = 5; }
    else if (sHow == 3) { if (sFrame == 820) { sFrame = 69; sHow = 4; } }
    else if (sHow == 4) { if (sFrame == 660) { sFrame = 661; sHow = 2; sNods = 5; } }
    else if (sHow == 5) { if (sFrame == 660) sHow = 7; else if (sFrame > 660) sFrame--; else sFrame++; sStill = 150; }
    else if (holds) sStill = 300;
    else if (!--sStill) { sHow = 2; sNods = 5; }
}
static __attribute__((noinline)) void tiles(u16 to, u16 over) { /* over: a bit for each that says GAME OVER */
    static const u8 kRow[4] = { 0, 31, 61, 92 };
    u8 r, c;
    if (!over || over == 0xFFF) { head_tile_in.from = T(TITLE_TILES) + (over ? 2944 : 0); head_tile_in.to = to; head_tiles(); return; }
    for (r = 0; r < 3; r++) for (c = 0; c < 4; c++) {
        head_tile_in.from = T(TITLE_TILES) + 32 * kRow[r] + (over >> (r * 4 + c) & 1 ? 2944 : 0);
        head_tile_in.to = to + 128 * kRow[r] + 32 * c; head_tile_in.lines = kRow[r + 1] - kRow[r];
        head_tile();
    }
}
#define HALF ((u16 *) (render_space + 9660))    /* the star's column for each point from the middle on */
#define LINE_ ((struct { u16 half, step, row, bits[2]; } *) (render_space + 9788))     /* sa1/head.S has what is behind it */
#define sHalf LINE_->half
#define sStep LINE_->step
#define sRow LINE_->row
#define sBits LINE_->bits
static __attribute__((noinline)) void star_line(u8 *to) { /* both halves */
    static const u16 kBit[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768 };
    u16 i;
    for (i = 0; i < 64; i++) {
        u16 h = HALF[i];
        if (h < 32 && !(sBits[h >> 4] & kBit[h & 15])) continue;
        to[64 + i] = 0; to[63 - i] = 0;
    }
}
static __attribute__((noinline)) void star_bits(u16 q) {
    const u16 *b = (const u16 *) ROM(T(TITLE_STAR));
    if (q >= 2 * sHalf) { sBits[0] = sBits[1] = 0xFFFF; return; }
    q = ((u16) (q * sStep) >> 8) * 2;
    sBits[0] = b[q]; sBits[1] = b[q + 1];
}
static __attribute__((noinline)) void star_wipe(u16 r) { /* what is outside of the original's star is black; r: half its width */
    u16 i;
    sHalf = r; sStep = r ? (u16) (32 * 256) / r : 0;
    for (i = 0; i < 64; i++) HALF[i] = i < sHalf ? (u16) (i * sStep) >> 8 : 32;
    for (sRow = 0; sRow < HEIGHT; sRow++) { star_bits(sRow + sHalf - 46); star_line((u8 *) 0x410000 + (u16) (head_tile_in.to + WIDTH * sRow)); }
}
void title_press(u8 on) { if (on) { text_begin(); text_centre(48, 143, HUD, "PRESS"); text_centre(48, 157, HUD, "START"); text_shown(); } else text_none(); }
u8 title(u8 over) { /* until Start; over: the game is, for him */
    static const u8 kFlip[12] = { 0, 1, 2, 3, 7, 11, 10, 9, 8, 4, 5, 6 };
    u16 i, last, red = over ? 0xFFF : 0, was = 2, time = 0, dark = 0, idle = 0;
    unpack_there(ROM_TITLE); there(ROM_HEAD_THERE);
    for (i = 0; i < 48; i++) HUD_TEXT[i] = 0;
    text_none();
    { u8 *to = screen_begin(); black(to); screen_end(); }
    sound_level(4);
    if (!sSeen && !over) splash();
    { u8 *to = screen_begin(); black(to); screen_end(); }
    screen_palette(T(512));
    { u16 *r = (u16 *) (render_space + 4000); for (i = 0; i < 1536; i++) r[i] = i < 485 ? 0x7FFF : (u16) (((u32) 1920 << 13) / i); }
    song(SONG_TITLE);
    sFrame = 1; sHow = over ? 1 : 2; sNods = 5;
    face_new();
    last = screen_pad();
    for (;;) {
        u8 *to = screen_begin();
        u16 n;
        tiles((u16) (u32) to, red);
        numbers((sHow == 1 ? 820 : 0) + sFrame - 1);
        *(volatile u16 *) 0x0003FC = dark; dark ^= 1;
        face_numbers();
        head_sums();
        face_pulls();
        sparks_seen();
        sparks_drawn(to, 1);
        head_draw((u16) (u32) to);
        sparks_drawn(to, 0);
        hand_drawn(to);
        if (time < 20) { head_tile_in.to = (u16) (u32) to; star_wipe(time * 4); }
        SHOW_REQ = SHOW_REQ + 1; SKY_REQ = 1;   /* the next is begun before this one is seen */
        n = screen_steps();
        i = screen_pad();       /* once: a second time it would only have what came since */
        { u16 down = i; while (n--) {
            face_step(down); next_frame(); time++;
            if (time == 20) sound_on(over ? SND_GAME_OVER : sSeen ? SND_PRESS_START : SND_HELLO, 255);
            if (over && time > 180 && time & 1 && (i = (time - 181) >> 1) < 12) red &= ~(1 << kFlip[i]);
        } i = down; }
        if (i) idle = time;
        if ((u16) (time - idle) >= 800) { /* run_level_id_or_demo */
            sSeen = 1; text_none();
            for (i = 0; i < 16; i += screen_steps()) screen_fade(T(512), 16 - i, 0);
            return 1;
        }
        if (time > 20 && i & ~last & PAD_START) break;
        last = i;
        i = time > 20 && (time & 31) < 20;
        if (i != was) { was = i; title_press(i); }
    }
    sSeen = 1;
    text_none(); sound_on(SND_STAR_SOUND, 255);
    for (i = 0; i < 16; i += screen_steps()) screen_fade(T(512), 16 - i, 1);
    return 0;
}
