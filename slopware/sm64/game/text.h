/* Words with the original's letters on the canvas of snes/main.s (compose:): MENU.page holds them */
#pragma once
#include "menu.h"
enum { WORDS, HUD, SMALL };             /* tools/fonts.py: the dialogues', the coloured ones (no J, Q, V, X, Z), the menus' */
void text_begin(void);
void text_put(const char *s);           /* goes on */
void text_number(u16 v);
void text_font(u8 font);
void text_dark(u8 on);                  /* black instead of white, with the palettes of tools/screens.py only */
void text_at(u8 x, u8 y);               /* of 256 x 184 */
void text_centre(u8 x, u8 y, u8 font, const char *s);
void text_line(u8 x, u8 y, u8 font, const char *s);
void text_shown(void);
void text_none(void);
