#pragma once
#include <PR/ultratypes.h>
#define WIDTH 128
#define HEIGHT 92
#ifdef ON_PC
extern u16 render_slots[64][4];   /* the level's textures' places: game/items.c */
#else
#define render_slots ((u16 (*)[4]) 0x41C600)
#endif
struct View { s16 x, y, z; u16 yaw, pitch; };
void render_water_clear(u8 clear);
extern u8 render_fancy, render_solid; extern s16 render_mesh_far;
void render_water(s16 was, s16 y, s16 rest, u8 most);
extern s16 render_wet_from;
void render_dry(s16 was);
void render_piece(u8 n, s16 x, s16 y, s16 z);
void render_level(int level);                       // a new one
void render_view(const struct View *v);             // the frame's matrix
void render_mario(void);                            // his pose: before render_world, which draws him
void render_world(u8 *picture);
#define SKY_COLUMN(yaw) (-((u16) (((u16) (yaw) >> 7) * 5) >> 2) & 127)  // the sky's column at the left
int render_horizon(void);                           // its line, 0 to HEIGHT
s16 sine(u16 a);                                    // Q15
#define cosine(a) sine((u16) ((a) + 0x4000))
struct MarioPose { s16 x, y, z; s16 shadow; u16 pitch, yaw, roll; u16 anim, frame; u8 on, look; u16 grow; s16 high; };   /* look: 1 metal, 2 seen through, 4 without his cap, 8 it has wings. grow: 0, or he is squashed or shrinks: so much as wide, of 256; high: how high of that, Q15 */
extern struct MarioPose gPose;
// What moves, and is drawn over what the level's lists say is behind it: at most ACTORS, Mario among them
#define ACTORS 12           /* and sa1/actors.h */
#define MESHES 5
#define SLOTS 60            /* a mesh's corners: tools/objects.py, too */
struct Mesh { u16 verts, faces, radius, solid, at_verts, at_faces, at_list[3], at_surf, at_heights, at_walls; s16 box[3][2], mid[3]; u16 extent, far_verts, far_faces; }; // tools/objects.py, pack_mesh
void render_actors_begin(void);
extern u8 render_clear;           // the water is seen through
extern u16 render_fade;
extern s16 render_thin, render_low, render_zoom;
void render_actor_flat(s16 x, s16 y, s16 z, int shape, int scale, s16 off); // scale: 256 is 1; off: so much of its lower end is under the ground
void render_actor_mesh(const struct Mesh *m, s16 x, s16 y, s16 z, s16 (*turn)[3]);
u8 render_mesh_room(void);
u8 render_flat_room(void);
u8 render_actor_grown(const struct Mesh *m, s16 x, s16 y, s16 z, s16 (*turn)[3], s16 most, s16 (*own)[3], s16 (*lies)[3], const s16 *grown);
/* a painting that waves: game/render.c, game/paint.inc */
struct Waves { struct Mesh m; s16 v[49][4]; struct { u16 w[10]; } p_[49]; u16 quad[6]; u8 quads, state, id, floor, film, back; u16 time, mag; s16 ru, rv; s32 eye[3], look[3]; };
#ifndef ON_PC
extern struct Waves *render_waves;      /* tools/squeeze.c says what is free; in the mountain it is behind the polygons' numbers */
#define WAVES render_waves
typedef char waves_fit[sizeof(struct Waves) <= 0x5C0 ? 1 : -1];
#else
extern struct Waves sWaves_;
#define WAVES (&sWaves_)
#endif
extern u8 render_black;
extern u16 root(u32 d);         // game/objects.c
void render_wave_new(const s16 *at, s16 size, u8 turn, s16 ru, s16 rv);
void render_wave(const s16 *at, s16 size, u8 turn, u16 time, u16 mag, u16 per, u16 reach);
void render_wave_over(void);
void render_ridden(void);
void render_looks(void);        /* after render_mario: his head's pictures, if he does not look as usual */
void render_rock(s16 pitch);     /* the ship in the bay */
void render_parts(void);
void render_actor_part(const struct Mesh *m, s16 x, s16 y, s16 z, s16 (*turn)[3], s16 mid, const s16 *verts);
void render_actor_moved(const u16 *list, s16 dx, s16 dy);
#ifndef ON_PC
extern struct { u16 pitch, yaw, roll, to; } render_turned_in;    // to: in bank 40
extern struct { u16 to; u32 table; u16 w, h; } render_shade;     // w: even
void render_shade_box(void);     // the original's black boxes, half clear: to in bank 41
void render_turned(void);        // the axes with these angles, 3 * 3 words
#endif
int render_behind(s16 x, s16 y, s16 z, s16 r); // is a ball behind the camera?
extern u8 render_rot;            /* for that: 0 it is not turned, 1 only its yaw, 2 */
 // turn: its axes in the world, Q15
void render_actors_end(void);
int render_hidden(u16 mark);
void render_rooms(const u16 *list, int on, int reason); // a list of tools/objects.py: polygons and pictures that are shown or not; reason: 1 gone, 2 another room
void render_marks(const u16 *marks, int first, int n);  // the level's flat pictures, that are in the lists
extern u16 render_spin;     // coins: how wide they look, Q15
enum { SHAPE_COIN, SHAPE_RED, SHAPE_BLUE, SHAPE_STAR, SHAPE_TREE, SHAPE_GOOMBA = 8, SHAPE_BOBOMB = 16 /* 8 each: from the front on, by 45 degrees */, SHAPE_CHOMP = 25, SHAPE_BALL = 33, SHAPE_KING = 35 /* walks, 8, and lies, 8 */, SHAPE_BOX = 51, SHAPE_1UP = 55, SHAPE_HEART, SHAPE_BLAST /* 4 */, SHAPE_PUFF = 59, SHAPE_CAP = 61 /* wing, metal, vanish */, SHAPE_FLAME = 64, SHAPE_BLUEFLAME, SHAPE_DIAMOND, SHAPE_TOAD, SHAPE_MINE, SHAPE_CLAM, SHAPE_SEAWEED, SHAPE_CHEST, SHAPE_SHELL,
    SHAPE_SPINDRIFT, SHAPE_AMP, SHAPE_MRI, SHAPE_SWOOP, SHAPE_POKEY /* head, part */, SHAPE_LAKITU = 79,
    SHAPE_FOES = 80 /* 8 each: Fly Guy, Scuttlebug, Piranha Plant, Skeeter, Boo, Snufit, Bully, */, SHAPE_KOOPA = 136, SHAPE_CHUCKYA = 144, SHAPE_HEAVEHO = 152, SHAPE_BLIZZARD = 160, SHAPE_MOLE = 168, SHAPE_WHOMP = 176, SHAPE_PENGUIN = 184, SHAPE_SPINY = 192, SHAPE_BOMB, SHAPE_CRATE, SHAPE_BUTTERFLY, SHAPE_FISH, SHAPE_BIRD, SHAPE_KEY, SHAPE_TORNADO,
    SHAPE_BOOK, SHAPE_CHAIR, SHAPE_PIANO, SHAPE_HAND /* it dies, half open */, SHAPE_WIGGLER = 205, SHAPE_FLAG, SHAPE_MONEYBAG, SHAPE_BOWL /* a bowling ball */, SHAPE_MANTA, SHAPE_BUB, SHAPE_BULLET, SHAPE_PEBBLE, SHAPE_CAGE, SHAPE_CYANFISH, SHAPE_RING,
    SHAPE_BUBBA = 216, SHAPE_SUSHI = 224, SHAPE_KLEPTO = 232, SHAPE_HOOT = 240, SHAPE_YOSHI = 248, SHAPE_MIPS = 256, SHAPE_UKIKI = 264, SHAPE_UNAGI = 272, SHAPE_WIGGLERHEAD = 280, SHAPE_BOWSER = 288 /* walks, 8, and lies, 8 */, SHAPE_WHOMPLIES = 304, SHAPE_SNOWBALL = 312, SHAPE_SNOWHEAD, SHAPE_DORRIE = 314, SHAPE_BLUESTAR = 322,
    SHAPE_BLINK /* a Bob-omb's, 3 */, SHAPE_HANGS = 326, SHAPE_CLOUD, SHAPE_SNOWLIES, SHAPE_RIPPLE, SHAPE_BUDDY = 330, SHAPE_TOADS = 338, SHAPE_BITES = 346, SHAPE_BUDDYBLINK = 354, SHAPE_FLAMES /* red 3, blue 3 */, SHAPE_CHUNK = 361 /* 2 */, SHAPE_SPLINTER = 363 /* 2 */, SHAPE_STARS = 365 /* red, green, blue, yellow, bright */,
    SHAPE_SPARK = 370 /* 5 */, SHAPE_COINSPARK = 375 /* 4 */, SHAPE_MIST = 741, SHAPE_SMOKE /* 2 */, SHAPE_OVER = 743, SHAPE_WAVES = 744 /* 4 */, SHAPE_MARBLE = 748, SHAPE_OUTLINE /* 3 */, SHAPE_MARK = 752, SHAPE_DROPS = 753 /* 6 */, SHAPE_SAND = 759, SHAPE_BLACK = 760 /* the last one */, SHAPE_WHITE = 379, SHAPE_LEAF, SHAPE_BUBBLE, SHAPE_SPLASH = 382 /* 4 */, SHAPE_TRIANGLE = 386, SHAPE_NUMBER = 387 /* 1 to 7 */, SHAPE_CLAMOPEN = 394, SHAPE_PEACH = 395 /* game/ending.inc */,
    SHAPE_BOWSERRUNS = 449 /* 2 */, SHAPE_BOWSERBREATHES = 465, SHAPE_BOWSERUP = 473, SHAPE_BOWSERJUMPS = 481, SHAPE_BOWSERDANCES = 489, SHAPE_BOWSERCROUCHES = 497, SHAPE_CHILLBULLY = 505, SHAPE_GUIDE = 513 /* Lakitu with his camera */, SHAPE_LETTER = 521 /* 3 rows of 3, from below: Peach, in the first shot */, SHAPE_EEL = 530 /* bent the other way, open, in its hole, looking up */, SHAPE_FIST = 562 /* bosses.inc: hand_looks */, SHAPE_MIRROR = 590 /* Mario, 16 poses, and Lakitu: ending.inc, mirror_drawn */, SHAPE_WHIRLPOOL = 726 /* 4 turns */, SHAPE_LAVABUBBLE = 730 /* 8 */, SHAPE_KEYSTANDS = 738, SHAPE_BOOKBITES /* shut, open */, SHAPES = 741 };
/* small pictures that fly about: up to SPECKS, in up to CLOUDS heaps; a heap is one actor */
#define SPECKS 24
/* In areas with schools of fish: more of them, and more fliers (game/people.inc), at the end of bank 41: tools/squeeze.c leaves it free there */
#define CROWDED(level) ((level) == 4 || (level) == 12 || (level) == 23 || (level) == 34)
#define SPECKS_MANY 44
#define SPECKS_THERE 0x41FE48
void render_speck(s16 x, s16 y, s16 z, int shape, int scale);
void render_cloud(s16 x, s16 y, s16 z);         /* the ones since the last are a heap, as far away as this */
extern u16 render_flames[2];        // the picture of a flame, red, blue, now
extern u8 render_textures;
void render_texture_reach(int level, u8 quarters);         // 4: as usual
