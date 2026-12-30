#include "text.h"
#include "fonts.h"
#include "shared.h"
#define AT MENU.at
#define PAGE MENU.page
static void one(u8 c) { if (AT < sizeof(PAGE) - 1) PAGE[AT++] = c; }
void text_begin(void) { AT = 0; MENU.font = WORDS; }
void text_put(const char *s) { while (*s) one(*s++); }
void text_font(u8 font) { MENU.font = font; one(2 + font); }
void text_dark(u8 on) { one(on ? 5 : 6); }
void text_at(u8 x, u8 y) { one(1); one(x); one(y); }
void text_number(u16 v) { if (v >= 100) one('0' + v / 100); if (v >= 10) one('0' + v / 10 % 10); one('0' + v % 10); }
void text_line(u8 x, u8 y, u8 font, const char *s) { text_at(x, y); text_font(font); text_put(s); }
void text_centre(u8 x, u8 y, u8 font, const char *s) {
    const char *t;
    u16 w = 0;
    for (t = s; *t; t++) if (*t >= 32) w += kWide[font][*t - 32];
    w >>= 1;
    text_line(x > w ? x - w : 0, y, font, s);
}
void text_shown(void) { PAGE[AT] = 0; SHARED(118) = (u16) (u32) PAGE; SHARED(120) = (u32) PAGE >> 16; TEXT_REQ = TEXT_REQ + 1; HUD_REQ = HUD_REQ + 1; }
void text_none(void) { SHARED(120) = 0; TEXT_REQ = TEXT_REQ + 1; HUD_REQ = HUD_REQ + 1; }
