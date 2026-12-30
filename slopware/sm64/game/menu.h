/* The title, the way to the castle, and what Start opens: game/menu.c. Only the console's: the tests on the PC do without */
#pragma once
#include <PR/ultratypes.h>
/* All of it is behind the third picture, where nothing else is: bank 40 is full */
struct MenuState {
    u8 on;                      /* the game stands still */
    u8 icons, fps, left, from, done;              /* settings: the counters; the level's name and the pictures a second */
    u8 line, lines, textures, far_, cap, act, at, top;
    u8 scene, segment, letter, pages, was, star, detail;
    s16 level;
    u16 clock;
    const char *text;
    u8 font, file, screen, button, stage, said, yes, best, solid, course;
    char page[240];
};
extern struct MenuState gMenu __attribute__((section(".mos.far.noinit.menu")));
#define MENU gMenu
#define menu_on MENU.on
#define menu_icons MENU.icons
#define menu_fps MENU.fps
void menu_start(void);          /* first of all: that memory holds anything */
void menu_open(void);
void menu_complete(void);       /* he has come out with a star: the original's choice whether to save */
int menu_step(u16 pressed);     /* the area to load, or -1; -2: it is closed, -3: to the title */
void menu_loaded(void);         /* after each level: what was set stays */
void menu_box(u8 *picture);     /* what is behind the text: after render_world */
const char *level_name(int n);
u8 title(u8 over);              /* game/title.c: until Start; then the files. over: his last life is gone. 1: nobody was there for 800 steps: a demo */
void title_press(u8 on);
void title_new(void);           /* first of all */
void screen_fade(u32 rom, u8 k, u8 white);
extern u8 gOver;                /* it is so: game/game.c */
int screen_files(void);         /* game/screens.c: gFile is chosen; 1: it has been played before */
void wipe_new(void);            /* first of all: the picture is there */
void wipe_from(u8 kind, u8 n);  /* it comes, in n steps */
void wipe_into(u8 kind);        /* it goes */
void wipe_to(u8 kind, u8 n);    /* in n steps */
void screen_cake(void);         /* the end */
u8 wipe_on(void);
u8 wipe_step(u8 show);          /* each step; 1: that was the last one */
void screen_stars(u8 course);   /* gAct is chosen */
void intro_begin(void);         /* the castle grounds are there */
u8 intro_step(u16 pressed);     /* 2: it has just been left out */
