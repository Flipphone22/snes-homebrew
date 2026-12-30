#pragma once
#include "render.h"
// What tools/objects.py makes of the objects of an area. All offsets are from its start
struct Placed { u8 kind, param; s16 x, y, z; u16 yaw; u8 mesh, move; s16 a, b; };
struct Dest { s16 area, how, x, y, z; u16 yaw; };                       // how: 1 out of a pipe, 2 in the air, 3 in the water
struct Things {
    u16 rows, rooms, groups, meshes, polys, marks, clusters;            // how many
    u16 at_rows, at_dest, at_paint, at_instant, at_seen, at_doors, at_marks, at_mark_of, at_toggle, at_meshes, at_paths, at_acts;        // acts: a row and its acts' bits, 0xFFFF; the others are always there
};
enum { COIN = 1, RED, BLUE, STAR, TREE, POLE, DOOR, WARPDOOR, STARDOOR, WARP, FADE, PLATFORM, SOLID, GOOMBA, BOBOMB, REDSTAR, SECRET, SECRETSTAR, SWITCH, SIGNPOST, CHOMP, LEVER, KING, BOSSSTAR, BOX, XBOX, ONEUP, TRIGGER, HEART, PURPLE, CAPSWITCH, FLAME, DIAMOND, TOAD, MINE, CLAM, SEAWEED, CHEST, SHELL, MOLEHOLE, SPINDRIFT, AMP, FLYGUY, SCUTTLE, PIRANHA, SKEETER, BOO, SNUFIT, BULLY, SPITTER, KOOPA, CHUCKYA, HEAVEHO, BLIZZARD, MOLE, MRI, SWOOP, POKEY, LAKITU, SPINY, BALL, BOMBER, THROWER, FIREBALL, FIREPLANT, CRATE, BUBBA, BIGBOO, WIGGLER, EYEROK, BOWSER,
       PENGUIN, KRACER, MIPS, UKIKI, HOOT, YOSHI, KLEPTO, MANTA, JETRING, UNAGI, SUSHI, BUB, SCHOOL, BUTTERFLY, BIRDS, TWEESTER, WHIRL, WINDY, BOOKEND, CHAIR, PIANO, BOOKMAN, BULLET, MONEYBAG, BOULDER, SNOWBALL, SNOWHEAD, CAMLAKITU, SLIDER, LOOSE, LAST_FOE = LOOSE, /* PENGUIN and so on: game/people.inc */ CANNON, GOAL, NOISE, WATERS, PIPE /* of the opening: game/ending.inc */ };
enum { STILL, SPIN, SLIDE, SEESAW, TRACK, ELEVATOR, SQUARE, SINK, TILT, THERE, ARROW, FLOAT, FERRIS, ROLL, PITCH, STOPGO, UPDOWN, SWING, CHECKER, DROP, OUT, WAVE,
       HAND, PENDULUM, WING, DRAW, SQUISH, MOUND, BOMP, BAR, PILLAR, PUSHBOX, STAIRS, TOX, TUMBLE, DONUT, THWOMP, HGRINDEL, BOARD, LOG, TRAPFLOOR, BBHTILT, CONTROL, OCTA, VOLTRAP, SPINDEL, BOOKSHELF, LIFT, WHOMP, WOOD, COFFIN, PUZZLE, PYRAMID, SHIPBOX, DRAIN, ARENA, DORRIE, FALLS, CANNONS, CLOCKWORK, PRESS, GATE, LID, HULL, HANDBOX };    /* these: game/moves.inc */
extern u8 gObjects;                 // 0: none of all this
extern u8 gAct;                    // which act: a bit
extern u16 gCoins, gStarCount, gReds;
int objects_view(void);
int objects_talking(u16 pressed, s16 side); // 1: a text is there, the game waits
void objects_choose(int area);      // he goes there: which act, for now
extern u8 gChosen;                  // the course whose star is still to be chosen: game/screens.c
void objects_box(u8 *picture);      // what is behind the text: after render_world
s16 objects_deep(void);             // how far Mario is below the water's surface
const char *objects_text(void);     // the page, or 0
void objects_level(int n);          // a new area, Mario is in it
void objects_before(void);          // each step, before Mario's own code: what carries him
void objects_after(void);           // and after it: what he touches, enemies, doors, rooms
int objects_health(void);           // 0 to 8
extern u8 gGoing;                   // he leaves, and the picture with him: game/main.c
u8 objects_lives(void);
void objects_films(u8 how);         // the scripts: bit 0: stars fly to their places, 1 and 2: the clock's speed
extern struct Shown { u16 time; s16 y; u8 timing /* 0 no clock, 1 it stands, 2 it runs */, how, was, wait, wedges; } gShown
#ifndef ON_PC
    __attribute__((section(".mos.far.noinit")))
#endif
    ;                               // the clock of a race, in steps; the power meter: how: 0 hidden, 1 big, 2 goes up, 3 is there, 4 goes away
void objects_draw(void);            // each picture: after render_view, render_mario
s16 objects_door_view(u16 *yaw);
void objects_arrive(void);
int objects_room_hidden(const void *floor); // is a place on this floor in a room that is not shown?
enum { WIPE_STAR, WIPE_CIRCLE, WIPE_MARIO, WIPE_BOWSER, WIPE_TELE, WIPE_WHITE, WIPE_PAINT, WIPE_PALE /* a star, white round it */, WIPE_BLACK, WIPE_BLACK20, WIPE_BLACKER };
extern struct Warp { s16 area; u8 how, keep; s16 x, y, z; u16 yaw; u8 wipe; } gWarp;     // area -1: none; keep: he goes on as he was
void objects_log(void (*word)(u16));       // for the tests
// What can be stood on or run against besides the level: game/collision.c
#define SOLIDS 4
#define SOLID_FIELDS const struct Mesh *mesh; s16 x, y, z, r; const s16 (*turn)[3]; void *who; u8 rot, ridden; u16 turns; s16 box[3][2];     // rot: 0 not turned, 1 only its yaw, 2; turns: another number whenever it has turned; box: round it, turned
#define SURFACE_OWNED 0x20      /* in a surface's flags: it is a platform's, object says whose (game/collision.c, ring); a level's record has other things there */
#define OWNER(s) ((s)->flags & SURFACE_OWNED ? (s)->object : 0)
struct Solid { SOLID_FIELDS };       // struct Moving in game/objects.c begins with it
/* Mario's queries ask first whether a point is in a shape's box: made once a step for each kind of them, 0 floors, 1 ceilings, 2 walls */
struct Near { u16 x0, xn, y0, yn, z0, zn; const struct Solid *o; };
extern struct Near gNear[3][SOLIDS], gNearAll[3];     // All: round all of a kind
extern u16 gNears[3], gSolids;      // how many; gSolids: of all kinds together
void solid_add(const struct Solid *o);
void solids_none(void);
#ifndef ON_PC
#define NEAR_BANK 0x400000ul
struct Seek { s16 x, y, z; u16 left, at; };          // sa1/scan.S
#define SEEK ((volatile struct Seek *) 0x0000C0)
extern u16 near_next(void);          // the next struct Near from at on that the point is in, or 0
struct Rows { u16 count, rows, bank; };
#define ROWS ((volatile struct Rows *) 0x0000CA)
extern u16 row_next(void);           // the next row after at, of left ones, that is within 3000 of x, z (3000 - Mario) or a WARP, or 0xFFFF
extern void rooms_show(void);        // render_rooms: the list's address in ROWS; marks (from at on) & x | y, polygons z
extern u16 reach_next(void);         // the smallest sReach but those whose bit is in at, which it joins, or 0xFFFF
extern u16 thing_next(void);         // the next number from at on, below left, of gThings that x, z is in, or 0xFFFF
extern void lean_local(void);        // the point turned by the axes at at, into struct Scan's x, y, z
#endif
#define THINGS 20
extern struct Things_ { u16 x0[THINGS], r2[THINGS], z0[THINGS]; } gThings;    // what Mario can touch: its box
void solids_all(void);               // after the last solid_add
extern u8 gShake;                    // an explosion shakes the camera for so many steps
extern void objects_paint(u8 id);
extern u16 objects_aim(void);        // game/talk.inc: how much higher the camera looks than the cannon aims
extern u8 gLevelOnly;               // queries without them
#define IS_NEAR(n, x, y, z) ((u16) ((x) - (n)->x0) < (n)->xn && (u16) ((z) - (n)->z0) < (n)->zn && (u16) ((y) - (n)->y0) < (n)->yn)
#include "mul.h"
#ifdef OBJCOST /* marks round what the objects cost: tools/objcost.py; one OUT too many ends a picture */
#include "sa1.h"
#define OBJ_IN DEBUG_PORT(3) = 1
#define OBJ_OUT DEBUG_PORT(2) = 2
#else
#define OBJ_IN
#define OBJ_OUT
#endif
/* game/ending.inc: the last star, the ending, the credits. The first four are read by the console in each blank: snes/main.s, viewport */
#if defined(ON_PC) && !defined(_ULTRA64_TYPES_H_)
typedef int film_f32;
#else
typedef f32 film_f32;
#endif
enum { FILM_NONE, FILM_STAR, FILM_END, FILM_CREDITS, FILM_WAVE, FILM_INTRO };
struct Film {
    u16 seen[4];                    /* how the picture is spread, across and down; where it begins */
    film_f32 eye[3], look[3], along;
    union { film_f32 fast; u16 yaw; };
    union { struct { film_f32 a[3], b[3]; }; struct { u8 anim[3], frame[3], last; }; };
    u16 t; s16 fov;                 /* 256 is a degree */
    u8 kind, shot, segment, entry, said, star, cast, shrunk;
};
#ifdef ON_PC
struct Film *film_now(void);
#define FILM film_now()
#else
#define FILM ((struct Film *) 0x41C7B2)
#endif
struct Point { s16 index, speed, x, y, z; };
void film_new(void);                // first of all
void film_starts(u8 kind);
void film_ends(void);
void film_step(void);
u8 film_way(const struct Point *from, const struct Point *to); // the next point of the camera's way: FILM->eye, look
u8 film_view(void);                 // 1: gView is set
s16 film_zoom(void);
u8 film_leaves(u8 op);
void film_arrives(u8 how);
u8 film_act(void);
void film_window(u8 smaller);       // by so many hundredths
void film_words(const char *page);  // game/screens.c; 0: none
void film_fades(u8 into, u8 time);  // white
int objects_course(int area);       // its number, 0: none
int objects_collect(u8 n);          // star n of this course is his (the cheats)
int objects_has_star(u8 n);
void objects_camera_sound(void);
int objects_exit(u8 star);          // out of the area, with a star or dead: gWarp is set; 0: it leads nowhere
int objects_near_talk(void);        // he stands before someone who talks
void objects_say(u8 n);             // a text of tools/dialogs.py, at once
void objects_even(void);         // chance begins anew
void objects_letter(u8 *picture);
const char *objects_name(u8 text, u8 n); // its n-th string: the courses' names and their stars'
void objects_shade(u8 *picture, u8 x, u8 y, u8 w, u8 h); // the original's black boxes
void objects_after_star(void);      // each step: asks whether to save
// game/save.inc
extern u8 gLastStar[2];
extern u8 gFile, gSaves;            // gSaves 0: nothing is saved nor asked
void save_new(void);                // first of all
void save_store(void);
int save_load(void);                // 0: it is new
int save_stars(u8 file);            // -1: it is new
void save_copy(u8 from, u8 to);
void save_erase(u8 file);
u8 save_course(u8 file, u8 course, u8 *coins); // its stars' bits
u8 objects_best(u8 course);
u8 objects_stars_of(u8 course);
