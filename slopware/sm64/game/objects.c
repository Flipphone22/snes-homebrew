/* Doors, warps, coins, stars, poles, platforms, Goombas and Bob-ombs: what tools/objects.py found in the decomp's scripts, with
 * the decomp's numbers, in integers. Only what is near Mario runs: ROWS_A_STEP of the area's objects are looked at in each step,
 * and those near him are put into sNear (what he can touch), sMoving (what has a shape) or sEnemies, which have few places. */
#include <PR/ultratypes.h>
#include "sm64.h"
#include "types.h"
#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "game/area.h"
#include "game/interaction.h"
#include "game/level_update.h"
#include "game/mario.h"
#include "game/mario_actions_cutscene.h"
#include "game/object_list_processor.h"
#include "game/save_file.h"
#include "behavior_data.h"
#include "levels.h"
#include "game.h"
#include "rom.h"
#include "items.h"
#include "objects.h"
#include "mariomodel.h"
#include "exits.h"
#include "sound.h"
#ifndef ON_PC
#include "shared.h"
#include "menu.h"
#endif
#define RAW(f) (*(s32 *) &(f))
#define NOINLINE __attribute__((noinline))
#define WHOLE(f) ((s16) (RAW(f) >> 16))
#define ROWS_A_STEP 13
#define NEAR_MAX THINGS
#define MOVING 6
/* sounds that stand in for others */
#define SND_BOO SND_BOO_LAUGH
#define NOWHERE 20000   /* sReach of those that are not drawn */
#define ENEMIES 6
#define LOOT 10
#define IRON_DOORS 16   /* hmc's */

#ifndef OBJECTS_ON
#define OBJECTS_ON 1
#endif
u8 gObjects = OBJECTS_ON, gShake;
u16 gCoins, gStarCount, gReds;
struct Warp gWarp;
extern s32 gHarnessWarpRequest, gDialogResponse;

static const u8 *sBase;
static const struct Things *sThings;
static const struct Placed *sRows;
static u8 sDoorSaid;                /* it has told him what it wants: not again until he goes away */
static u8 sMissing;                 /* so many stars more, the text's %: game/talk.inc */
static u16 sCount, sSome, sLook, sTime, sRandom, sSecrets, sBlues, sMarksFirst;
u8 gLastStar[2];                    /* the last star's course and number */
static u8 sHundred;                 /* 1: the star for a hundred coins is due */
#ifndef ON_PC
#define FAR __attribute__((section(".mos.far.noinit.menu")))       /* bank 40 is full: save_new clears these */
#define FAR2 __attribute__((section(".mos.far.noinit")))
#else
#define FAR
#define FAR2
#endif
static void paint_none(void);
static u8 paint_view(void);
static u8 sGone[32] FAR;            /* bits: taken, or defeated, or not there yet */
static u8 sBack[32] FAR, sGave[32] FAR; /* bits: a Bob-omb that went off and comes back once he is far away; its coin is given */
static u8 sTaken[ROM_LEVELS] FAR;       /* the stars of each area that he has: game/save.inc */
#define FOLK 3
static struct { u8 row[FOLK]; u16 yaw[FOLK]; } sFolk FAR;      /* 1 + the row of a Buddy, a Toad */
static u8 sFire[LOOT] FAR;              /* a fire's size */
static u8 sBest[16] FAR;                /* the most coins he had when he took a star of the course */
static u8 sLast100;                 /* the last star was the one for a hundred coins */
#ifndef ON_PC
extern u8 sNear[NEAR_MAX];
#else
static u8 sNear[NEAR_MAX];
#endif
static u8 sNears, sNearLook, sRebuild;
struct Things_ gThings;            /* round each: 137, or as far as a warp goes */
static u8 sRoom, sJustWarped, sPounds, sPounding;     /* on the chain chomp's post */
#ifndef ON_PC
__attribute__((section(".mos.far.noinit.menu")))
#endif
static s16 sChain[5][3];            /* from the pivot: itself, then its four links */
#define SUNK (sPounds == 3 ? 190 : 65 * sPounds)       /* so deep is the post */
static s16 sPivot[3];               /* its chain's other end: it takes it along when it is free */
static u32 sShown;                  /* the parts of the area that are */
static s16 mx, my, mz;              /* Mario */
static struct Object sUsed;         /* what the decomp's code needs to know of a door, a pole, an enemy */
static s16 sUsedRow;
static struct { u8 on, arg; s16 row, other, time; s16 to; } sDoor;
static u8 sUnseen[2] FAR2;      /* 1 + the row of a door that is not shown: doors_seen */

struct Moving {
    SOLID_FIELDS                    /* struct Solid: turn is axes, who itself */
    u8 on, row, state, drawn, move, param, timed, stale, in, moved;    /* stale: it has turned, its axes have not; in: gNear has it; moved: since then */
    s16 timer, vel, off, a, b, reach;
    u16 yaw, pitch, roll, phase;
    s16 axes[3][3];
    s32 f[3], v[3];                 /* 16.16: on a track */
};
static struct Moving sMoving[MOVING];
#ifndef ON_PC
extern s16 sReach[MOVING];         /* sa1/scan.S: there is room there */
#else
static s16 sReach[MOVING];
#endif
                                 
static u8 sMovings, sLively;        /* bits: the ones that are on; whether one of them moves */
static u8 sFoes, sLoots;            /* 0: none is on */
struct Enemy { u8 on, row, kind, state, size, wall; s16 timer, speed, vy; u16 yaw, target; s32 x, y, z; s16 floor, scale, walk, run, jump, falls, r, h, r2, h2; }; /* speed, vy: 256 is 1; then what its size makes: r, h he may hit it, r2, h2 it hurts */
static struct Enemy sEnemies[ENEMIES];
static struct { u8 on; s16 x, y, z, vx, vz, vy, floor, timer; } sLoot[LOOT];      /* on: L_... */
#define AWAY 90                     /* a state of a moving thing: it is nowhere until he has gone away: game/moves.inc */
enum { L_COIN = 1, L_1UP, L_WING, L_METAL, L_VANISH, L_BLUE, L_FIRE, L_BULLET, L_SNOW, L_ROCK, L_SHELL };
static void rings_none(void), flocks_none(void);
static u8 sFilming FAR;      /* a cannon's lid opens, the game waits: game/talk.inc */
static s16 sIn;                    /* the cannon he is in: 1 + its row */
static u8 sPlaces, sPuzzled;        /* how many of the pyramid's four places he has been at; the puzzle has given its coins */
static u8 sPlants;                  /* how many of the five large ones are dead: the star */
static u8 sDown[4];                 /* 1 + the rows of switches that are pressed down: game/moves.inc */
static u8 sMarker;                  /* 1 + the row of the star for red coins: a pale one lies there */
static u8 sGate;                    /* the gate of two leaves: 1 it opens, 2 it is open */
static s16 sTicks;                  /* 1 + the row of the switch that he stands on, and that moves stairs */
static u8 sCarousel;                /* the merry-go-round stands */
static u8 sCaps;                    /* bits: whose switch has been pressed, since the start */
static u8 sCapBox;                  /* a cap's box that comes back: 1 + its row */
static s16 sCapTime, sShowing;      /* in so many steps; and the hidden boxes go again */
static s16 sHeartSpeed, sHeartTurn; static u8 sHeart;
static s16 sShower;                 /* the switch that shows them: 1 + its row */
static void seen_through(s16 opacity) { render_fade = opacity > 170 ? 0 : opacity > 85 ? 0x8000 : 0x4000; }

static u8 sBeaten, sBoss;           /* the boss is beaten; 1: its music plays, more: steps until it stops */
static struct Enemy *sHolds;        /* what Mario may take hold of now, or has */
static u8 sCarried;                 /* 0 he may, 1 he bends down for it, 2 he holds it */
/* the bosses': game/bosses.inc */
static u8 sBossHere;                /* so many steps the music goes on */
static u8 sGhosts, sMinions;        /* how many of a boss's helpers are dead */
static u8 sKeys;                    /* bits: Bowser's */
static struct { s16 x, y, z; } sWorm[3] FAR;    /* Wiggler's body */
static struct { u8 state, hands, round; s8 active, open, pound; u16 at; s16 part, z, timer; s8 dir; } sEye;      /* state: 0 sleeps, 1 wakes, 2 fights, 3 dead; part: 256 is 1 */
static s16 sTiltX, sTiltZ;          /* Bowser's platform in the Fire Sea: game/moves.inc */
static struct { s16 x, y, z, time; } sWave; /* round where he landed */

#include "mul.h"
static void hat_begins(void);
#define q15 mul_q15
static s16 mag(s16 a) { return a < 0 ? -a : a; }
static void where(void) { struct MarioState *m = gMarioState; mx = WHOLE(m->pos[0]); my = WHOLE(m->pos[1]); mz = WHOLE(m->pos[2]); }
static u16 chance(void) { sRandom = (sRandom >> 1) ^ (sRandom & 1 ? 0xB400 : 0); return sRandom; }
u8 gAct = 2;
static const struct Mesh *mesh_at(u16 n) { u16 at = ((const u16 *) (sBase + sThings->at_meshes))[n]; return (const struct Mesh *) (at & 1 ? (const u8 *) ROM(ROM_MESHES) + (at - 1) : sBase + at); }    /* those that several levels have are not with the level */
static u8 gone(u8 row) { return sGone[row >> 3] >> (row & 7) & 1; }

/* the stars here that he has already: blue ones, drawn by objects_draw, for the lists have the others' pictures */
#define PALES 8
static struct { u8 n, row[PALES], on[PALES]; } sPale FAR;
static void pictured(u8 row, int on) { /* its picture in the lists */
    const u16 *of = (const u16 *) (sBase + sThings->at_mark_of);
    if (of[row] != 0xFFFF) { u16 l[2]; l[0] = 1; l[1] = of[row]; render_rooms(l, on, 1); }
}
static void show(u8 row, int on) { /* and its picture in the lists */
    u8 i;
    if (on) for (i = 0; i < sPale.n; i++) if (sPale.row[i] == row && sPale.on[i] < 2) { sPale.on[i] = 1; return; }
    if (on) sGone[row >> 3] &= ~(1 << (row & 7)); else sGone[row >> 3] |= 1 << (row & 7);
    pictured(row, on);
}

static const u16 *toggles(u16 k) { const u8 *t = sBase + sThings->at_toggle; return (const u16 *) (t + ((const u16 *) t)[k]); }
static void door_shown(u8 group, int on) { render_rooms(toggles(sThings->clusters + group - 1), on, 2); }

static void see_rooms(u32 bits) {
    u32 x = bits ^ sShown;
    u16 k;
    sShown = bits;
    for (k = 0; x; k++, x >>= 1, bits >>= 1) if ((x & 1) && k < sThings->clusters) render_rooms(toggles(k), bits & 1, 2);
}
static u32 seen_from(u8 room) { return room < sThings->rooms ? ((const u32 *) (sBase + sThings->at_seen))[room] : 0; }

int objects_room_hidden(const void *floor) {
    u8 r;
    if (!sThings->rooms || !sRoom) return 0;
    if (!floor) return 1;                       /* outside */
    r = ((const struct Surface *) floor)->room;
    return r && r != sRoom && !(seen_from(r) & sShown);
}

static int is_star(u8 k) { return k == STAR || k == REDSTAR || k == SECRETSTAR || k == BOSSSTAR; }

static NOINLINE void level_state(void);
static void shades(int n);
static void kept_from(u8 n);
static void kept_to(void);
static void clock_set(void);
void objects_level(int n) {
    u16 i, stars = 0;
    shades(n);
    if (!gObjects) return;
    kept_from(n);
    sBase = gItems[ITEM_OBJS];
    sThings = (const struct Things *) sBase;
    sRows = (const struct Placed *) (sBase + sThings->at_rows);
    sCount = sThings->rows;
    sSome = sCount / 20 + 1;        /* all of them in 20 steps */
    if (sSome > ROWS_A_STEP) sSome = ROWS_A_STEP;
    sLook = sTime = sSecrets = sBlues = sNears = sNearLook = 0;
    sRandom = 0x1D35;
    gCoins = gReds = 0; sHundred = 0; gShown.timing = 0;
    sUsedRow = -1; sPounds = sPounding = 0;
    sShowing = sCapBox = sHeart = 0; sHeartSpeed = 0;
    sPale.n = 0; sBeaten = sBoss = 0; sHolds = 0; sCarried = 0; gMarioState->heldObj = 0;
    sDoor.on = 0; sDoor.to = -1; sDoorSaid = 0; sUnseen[0] = sUnseen[1] = 0;
    sJustWarped = 1;
    gWarp.area = -1;
    gDialogResponse = 1;            /* for the star dance, which asks whether to save */
    for (i = 0; i < 32; i++) sGone[i] = sBack[i] = sGave[i] = 0;
    gMarioState->riddenObj = 0; sPlants = sPlaces = sPuzzled = 0; sGate = sCarousel = 0; sTicks = 0; { u8 i; for (i = 0; i < 4; i++) sDown[i] = 0; } sGhosts = sMinions = sBossHere = 0; sWave.time = 0; sEye.state = 0; sTiltX = sTiltZ = sIn = 0; sFilming = 0; paint_none();
    sMovings = sFoes = sLoots = 0;
    for (i = 0; i < MOVING; i++) { sMoving[i].on = 0; sReach[i] = NOWHERE; }
    for (i = 0; i < ENEMIES; i++) sEnemies[i].on = 0;
    rings_none(); flocks_none(); sMarker = 0;
    for (i = 0; i < FOLK; i++) sFolk.row[i] = 0;
    for (i = 0; i < LOOT; i++) sLoot[i].on = 0;
    solids_none();
    sRoom = 0; sShown = 0xFFFFFFFF;
    render_marks((const u16 *) (sBase + sThings->at_marks), sThings->polys, sThings->marks);
    for (i = 0; i < sCount; i++) {
        u8 k = sRows[i].kind;
        if (k == REDSTAR && sRows[i].yaw) sMarker = i + 1;
        if (k == BLUE || k == REDSTAR || k == SECRETSTAR || k == BOSSSTAR) show(i, 0);
        if ((k == BOX && sRows[i].b) || (k == ONEUP && (sRows[i].a || (sRows[i].b && !(sKeys & sRows[i].b)))) || (k == XBOX && sRows[i].a < 3 && !(sCaps >> sRows[i].a & 1))) { show(i, 0); if (k == BOX) door_shown(sRows[i].param, 0); else if (k == XBOX && sPale.n < PALES) { sPale.row[sPale.n] = i; sPale.on[sPale.n++] = 2; } }
        if ((k == PLATFORM && sRows[i].move == TUMBLE && sRows[i].b) || (k == BOO && sRows[i].param == 3 && sRows[i].a)) { show(i, 0); if (k == PLATFORM) door_shown(sRows[i].param, 0); }
        if (is_star(k)) { if (sTaken[n] >> stars & 1) { show(i, 0); if (sPale.n < PALES) { sPale.row[sPale.n] = i; sPale.on[sPale.n++] = k == STAR; } } stars++; }
    }
    { /* what is only there in other acts */
        const u8 *q = sBase + sThings->at_acts;
        for (; q[0] != 255; q += 2) if (!(q[1] & gAct) && !is_star(sRows[q[0]].kind)) { show(q[0], 0); if ((sRows[q[0]].kind == SOLID || sRows[q[0]].kind == BOX || sRows[q[0]].kind == CANNON) && sRows[q[0]].param) door_shown(sRows[q[0]].param, 0); }
    }
    kept_to();
    level_state();
    hat_begins();
}

/* ---------- shapes that move ---------- */
static void turned(struct Moving *o) { /* its axes, as render_mario has Mario's */
    s16 (*t)[3] = o->axes;
    s16 sy = sine(o->yaw), cy = cosine(o->yaw);
    if (o->pitch | o->roll) {
#ifndef ON_PC
        render_turned_in.pitch = o->pitch; render_turned_in.yaw = o->yaw; render_turned_in.roll = o->roll; render_turned_in.to = (u16) (u32) t;
        render_turned();
#else
        s16 sx = sine(o->pitch), cx = cosine(o->pitch), sz = sine(o->roll), cz = cosine(o->roll);
        s16 sxsy = q15(sx, sy), sxcy = q15(sx, cy);
        t[0][0] = q15(cy, cz) + q15(sxsy, sz); t[0][1] = q15(cx, sz); t[0][2] = q15(sxcy, sz) - q15(sy, cz);
        t[1][0] = q15(sxsy, cz) - q15(cy, sz); t[1][1] = q15(cx, cz); t[1][2] = q15(sxcy, cz) + q15(sy, sz);
        t[2][0] = q15(cx, sy); t[2][1] = -sx; t[2][2] = q15(cx, cy);
#endif
        o->rot = 2; o->turns++;
        for (sy = 0; sy < 3; sy++) { o->box[sy][0] = -o->r; o->box[sy][1] = o->r; }
        return;
    }
    t[0][0] = cy; t[0][1] = 0; t[0][2] = -sy;
    t[1][0] = 0; t[1][1] = 32767; t[1][2] = 0;
    t[2][0] = sy; t[2][1] = 0; t[2][2] = cy;
    o->rot = o->yaw != 0; o->turns++;
    {   /* the box's middle and half its sides, turned */
        const struct Mesh *m = o->mesh;
        s16 mx0 = (m->box[0][0] + m->box[0][1]) >> 1, mz0 = (m->box[2][0] + m->box[2][1]) >> 1;
        s16 hx = (m->box[0][1] - m->box[0][0] + 3) >> 1, hz = (m->box[2][1] - m->box[2][0] + 3) >> 1, x, z, a, b;
        o->box[1][0] = m->box[1][0]; o->box[1][1] = m->box[1][1];
        if (!o->rot) { x = mx0; z = mz0; a = hx; b = hz; }
        else {
            x = q15(mx0, cy) + q15(mz0, sy); z = q15(mz0, cy) - q15(mx0, sy);
            cy = mag(cy); sy = mag(sy);
            a = q15(hx, cy) + q15(hz, sy) + 3; b = q15(hx, sy) + q15(hz, cy) + 3;
        }
        o->box[0][0] = x - a; o->box[0][1] = x + a; o->box[2][0] = z - b; o->box[2][1] = z + b;
    }
}

static void fresh(struct Moving *o) { if (o->stale) { o->stale = 0; turned(o); } }

static u16 swing(u16 u, u16 n, u16 wait) { /* 0 to n and back, waiting at both ends */
    u %= 2 * (n + wait);
    if (u < n) return u;
    if (u < n + wait) return n;
    u -= n + wait;
    return u < n ? n - u : 0;
}

__attribute__((noinline)) u16 root(u32 d) { f32 v; if (d >= 4095ul * 4095) return 4095; *(u32 *) &v = d; v = sqrtf(v); return *(u32 *) &v >> 8; }     /* 4095 at most */
/* The decomp's atan2s for whole numbers: the same angles, but 16.16's division takes five times as long. A quotient from the table of reciprocals; where that may round the other way, exactly */
extern s16 gArctanTable[];
static u16 slope_of(u16 y, u16 x) { /* y <= x: y / x of 1024, to the nearest */
#ifdef ON_PC
    return x ? (2048ul * y + x) / (2ul * x) : 0;
#else
    u16 a = x, b = y, n;
    if (!x) return 0;
    while (!(a & 0x4000)) { a <<= 1; b <<= 1; }
    n = (0x8000 | *(const u16 *) (0xFF0000ul + (u16) (a << 2)) >> 1) >> 1;
    n = mul_hi(b, n);
    if ((n & 7) == 3 && (mul_32(y, 1024) - mul_32(x, (n >> 3) + 1)) * 2 + x >= 0) n++;
    return (n + 4) >> 3;
#endif
}
NOINLINE u16 turn_to(s16 y, s16 x) {
    u16 a = y < 0 ? -y : y, b = x < 0 ? -x : x, r = a >= b ? gArctanTable[slope_of(b, a)] : 0x4000 - gArctanTable[slope_of(a, b)];
    if (y < 0) r = 0x8000 - r;
    return x < 0 ? -r : r;
}
static void slow_to(s16 *v, s16 to, s16 by) { if (*v < to) { *v += by; if (*v > to) *v = to; } else { *v -= by; if (*v < to) *v = to; } }

static const s16 *path_of(const struct Moving *o) { return (const s16 *) (sBase + ((const u16 *) (sBase + sThings->at_paths))[o->a]); }

static void next_point(struct Moving *o) { /* 10 units a step to the next one */
    const s16 *p = path_of(o) + 1 + 3 * o->off;
    s16 dx = p[3] - p[0], dy = p[4] - p[1], dz = p[5] - p[2];
    u32 d = ((s32) dx * dx + (s32) dy * dy + (s32) dz * dz) / 100;
    s16 n = 0, bit;
    for (bit = 1024; bit; bit >>= 1) if ((u32) (s32) (n + bit) * (n + bit) <= d) n += bit;
    if (n < 1) n = 1;
    o->timer = n;
    o->f[0] = (s32) p[0] << 16; o->f[1] = (s32) p[1] << 16; o->f[2] = (s32) p[2] << 16;
    o->v[0] = ((s32) dx << 16) / n; o->v[1] = ((s32) dy << 16) / n; o->v[2] = ((s32) dz << 16) / n;
    o->phase = turn_to(dz, dx) + 0x4000;
}

static void move_more(struct Moving *o);
static u8 lid_rests(const struct Moving *o);
static void hexring(struct Moving *o);
static void spin_hits(struct Moving *o);
static void spin_burns(struct Moving *o);
static void jet_drawn(s16 x, s16 y, s16 z, u16 yaw, s16 run, u8 kind);
static void jet_burns(s16 dx, s16 dy, s16 dz, u16 yaw, s16 run, u8 kind);
static u16 hull_pitch(void) { return q15(0x400, sine(sTime << 8)); }        /* bhv_ship_part_3_loop */
static int in_level(u8 move) { return move == TUMBLE || move == DONUT || move == PILLAR || move == COFFIN || move == PUZZLE || move == PYRAMID || move == ARENA || move == FALLS; }  /* the level shows it until it moves */
static void move(struct Moving *o) {
    const struct Placed *p = &sRows[o->row];
    u16 t = sTime, yaw = o->yaw, pitch = o->pitch, roll = o->roll;
    s16 d, x = o->x, y = o->y, z = o->z;
    switch (o->move) {
        case STILL: return;
        case SPIN:
            if (o->b == 1) { hexring(o); break; }
            if (gLevel == 15) { if (sCarousel) return; if (sRoom == 10 || o->ridden) sound_at(SND_MERRY_GO_ROUND_CREAKING, p->x - mx, p->z - mz); } o->yaw = p->yaw + o->a * t; break;
        case ROLL: o->roll = o->a * t; break;
        case PITCH: o->pitch = o->a * t; break;
        case STOPGO: { u16 n = t / 188, u = t % 188; o->yaw = p->yaw + n * 0x8000 + (u < 128 ? u : 128) * 0x100; break; }
        case SLIDE:
            if (!o->a) return;
            d = -(s16) swing(t, o->a / o->b, 11) * o->b;
            if (o->param) o->y = p->y + (o->param == 1 ? d : -d);
            else { o->x = p->x + q15(d, cosine(p->yaw)); o->z = p->z + q15(d, sine(p->yaw)); }
            break;
        case UPDOWN:
            d = swing(t + (o->param == 1 ? 50 : 0), o->a / o->b, 0) * o->b;
            o->y = o->param == 4 ? p->y + d : o->param == 2 ? p->y - o->a + d : p->y - d;
            break;
        case OUT: {
            u16 u = t % 150;
            s16 n = o->a / o->b;
            d = u < 60 ? (u < n ? u : n) * o->b : u - 60 < n ? o->a - (u - 60) * o->b : 0;
            if (d > o->a) d = o->a;
            o->x = p->x + d;
            break;
        }
        case SWING: o->roll = q15(o->a, cosine(t << 8)); break;
        case WAVE:
            if (o->param & 16) o->pitch = q15(0x200, sine(t << 8));
            else o->y = p->y - o->a + q15(o->a, cosine((t << 8) + (o->param ? 0x8000 : 0)));
            break;
        case SQUARE: {
            u16 u = t % 248, k = u / 62, i;
            u %= 62;
            o->x = p->x; o->z = p->z;
            for (i = 0; i <= k; i++) {
                s16 n = i == k ? u * 10 : 620;
                switch ((o->param + i) & 3) { case 0: o->z += n; break; case 1: o->x += n; break; case 2: o->z -= n; break; default: o->x -= n; }
            }
            break;
        }
        case CHECKER: { /* two that go up, over, down and under each other. a: steps up; b: how far from the middle */
            u16 n = o->a, u = (t + (o->param ? n + 64 : 0)) % (2 * (n + 64));
            s16 h, y;
            o->pitch = 0;
            if (u < n) { h = -o->b; y = 10 * u; }
            else if (u < n + 64) { u16 w = (u - n) << 9; h = -q15(o->b, cosine(w)); y = 10 * n + q15(o->b, sine(w)); o->pitch = w; }
            else if (u < 2 * n + 64) { h = o->b; y = 10 * (2 * n + 64 - u); }
            else { u16 w = (u - 2 * n - 64) << 9; h = q15(o->b, cosine(w)); y = -q15(o->b, sine(w)); o->pitch = w; }
            o->x = p->x + q15(h, sine(p->yaw)); o->z = p->z + q15(h, cosine(p->yaw)); o->y = p->y + y;
            break;
        }
        case FERRIS: {
            u16 w = o->a + 400 * t;
            d = q15(o->b, cosine(w));
            o->x = p->x + q15(d, sine(p->yaw + 0x4000)); o->z = p->z + q15(d, cosine(p->yaw + 0x4000)); o->y = p->y + q15(o->b, sine(w));
            break;
        }
        case SEESAW: /* vel: 64 is 1 */
            if (mag(o->vel) > 640) sound_at(SND_BOAT_ROCKING1, o->x - mx, o->z - mz);
            if (o->ridden) {
                s16 w = q15(mx - o->x, sine(o->yaw)) + q15(mz - o->z, cosine(o->yaw));
                w = (w ^ o->vel) < 0 ? w * 5 / 2 : w * 5 / 4;
                o->vel += w;
                if (o->vel > 3200) o->vel = 3200;
                if (o->vel < -3200) o->vel = -3200;
            } else if (o->vel || o->pitch) { /* back to level */
                o->vel = 0;
                slow_to((s16 *) &o->pitch, 0, 40);
            }
            o->pitch += o->vel >> 6;
            break;
        case TILT: {
            s16 a = 0, b = 0;
            if (o->ridden) { a = (mz - o->z) * 16; b = (o->x - mx) * 16; }
            slow_to((s16 *) &o->pitch, a, 104); slow_to((s16 *) &o->roll, b, 104);
            break;
        }
        case FLOAT: {
            s16 a = 0, b = 0;
            if (o->ridden) { a = (q15(mz - o->z, cosine(o->yaw)) + q15(mx - o->x, sine(o->yaw))) * 2; b = -(q15(mx - o->x, cosine(o->yaw)) - q15(mz - o->z, sine(o->yaw))) * 2; }
            slow_to((s16 *) &o->pitch, a, 60); slow_to((s16 *) &o->roll, b, 60);
            slow_to(&o->off, o->ridden ? 90 : 0, 5);
            o->y = o->b - o->off + (sine(t << 11) >> 12);
            break;
        }
        case SINK: {
            slow_to(&o->off, o->ridden ? 0x4000 : 0, 124);
            o->y = p->y - q15(110, sine(o->off));
            break;
        }
        case ARROW:
            o->timer++;
            if (o->state == 0) { if (o->timer > 60 && o->ridden) { o->state = 1; o->timer = 0; } }
            else if (o->state == 1) { o->off += 12; if (o->off >= 384) { o->state = 2; o->timer = 0; } }
            else if (o->timer > 60) { o->off -= 12; if (o->off <= 0) { o->state = 0; o->timer = 0; } }
            o->x = p->x + q15(o->off, sine(p->yaw - 0x4000)); o->z = p->z + q15(o->off, cosine(p->yaw - 0x4000));
            break;
        case THERE: /* there and back when it is stood on. param: 1 up, 2 it turns round */
            if (o->vel) {
                if (o->timer) o->timer--;
                else {
                    o->off += o->vel;
                    if (o->off <= 0 || o->off >= o->a) {
                        o->off = o->off <= 0 ? 0 : o->a;
                        o->timer = 20;
                        o->vel = o->ridden || o->vel > 0 ? -o->vel : 0;
                        if (o->param & 2) o->yaw += 0x8000;
                    }
                }
            } else { o->timer = 20; if (o->ridden) o->vel = 10; }
            if (o->param & 1) o->y = p->y + o->off;
            else {
                slow_to(&o->b, o->ridden ? -20 : 0, 6);
                o->y = p->y + o->b; o->x = p->x - q15(o->off, cosine(p->yaw)); o->z = p->z - q15(o->off, sine(p->yaw));
            }
            break;
        case ELEVATOR: { /* a: below, b: above; param 1: waits above, 2: where it is */
            s16 mid = (o->a >> 1) + (o->b >> 1);
            u8 off = !o->ridden && !(gMarioState->action & ACT_FLAG_AIR);
            u8 was = o->state;
            if (o->vel) sound_at(SND_ELEVATOR1, o->x - mx, o->z - mz);
            switch (was) {
                case 0:
                    o->vel = 0;
                    if (o->param == 2) { if (o->ridden) o->state = o->y > mid ? 2 : 1; }
                    else if (my > mid || o->param == 1) { o->y = o->b; if (o->ridden) o->state = 2; }
                    else { o->y = o->a; if (o->ridden) o->state = 1; }
                    break;
                case 1:
                    slow_to(&o->vel, 10, 2); o->y += o->vel;
                    if (o->y > o->b) { o->y = o->b; o->state = !o->param && my < mid ? 2 : 3; }
                    break;
                case 2:
                    slow_to(&o->vel, -10, 2); o->y += o->vel;
                    if (o->y < o->a) { o->y = o->a; o->state = o->param == 1 ? 4 : !o->param && my > mid ? 1 : 3; }
                    break;
                default: o->vel = 0; if (off) o->state = o->state == 4 ? 1 : 0;
            }
            if (o->state != was) { if (o->state > 2) sound_at(SND_METAL_POUND, o->x - mx, o->z - mz); else if (o->state && o->ridden) sound_on(SND_BLOCK, 230); }
            break;
        }
        case DROP: /* a: how far, b: how fast; param 1: and up again */
            o->timer++;
            if (o->state == 0) { if (o->ridden) o->state = 1; }
            else if (o->state == 1) { o->off += o->b; if (o->off >= o->a) { o->off = o->a; o->state = 2; o->timer = 0; } }
            else if (o->state == 2) { if (o->param && o->timer > 110) o->state = 3; }
            else { o->off -= 10; if (o->off <= 0) { o->off = 0; if (!o->ridden) o->state = 0; } }
            if (o->param && (o->state & 1)) sound_at(SND_ELEVATOR4, o->x - mx, o->z - mz);
            o->y = p->y - o->off;
            break;
        case TRACK: /* param: 1 it does not turn, 2 nor lean, 4 it stays */
            if (o->state == 0) {
                if (!o->ridden) o->timer = 0;
                else if (++o->timer > 20) { o->state = 1; o->off = 0; o->b = 0; next_point(o); }
                return;
            }
            if (o->state == 1) {
                if (o->param & 24) sound_at(o->param & 8 ? SND_ELEVATOR3 : SND_ELEVATOR1, o->x - mx, o->z - mz);
                o->f[0] += o->v[0]; o->f[1] += o->v[1]; o->f[2] += o->v[2];
                o->x = o->f[0] >> 16; o->y = o->f[1] >> 16; o->z = o->f[2] >> 16;
                if (!(o->param & 1)) {
                    s16 to = o->phase - o->yaw;
                    if (to > 500) to = 500;
                    if (to < -500) to = -500;
                    o->yaw += to;
                }
                if (--o->timer <= 0) { if (++o->off >= path_of(o)[0] - 1) o->state = 2; else next_point(o); }
            } else o->y -= 12;                  /* at the end it falls */
            if (o->ridden) o->b = 0;
            else if (++o->b > 190) {            /* back to the start */
                o->state = 0; o->timer = 0; o->x = p->x; o->y = p->y; o->z = p->z; o->yaw = p->yaw;
            }
            break;
        default: move_more(o);
    }
    if (o->yaw != yaw || o->pitch != pitch || o->roll != roll) o->stale = o->moved = 1;
    else if (o->x != x || o->y != y || o->z != z) o->moved = 1;
}

/* these are where the time says, whatever was before: far away they are looked at one step in 4, and for each picture */
#define TIMED (1UL << STILL | 1UL << SPIN | 1UL << SLIDE | 1UL << SQUARE | 1UL << FERRIS | 1UL << ROLL | 1UL << PITCH | 1UL << STOPGO | 1UL << UPDOWN | 1UL << SWING | 1UL << CHECKER | 1UL << OUT | 1UL << WAVE\
    | 1UL << HAND | 1UL << PENDULUM | 1UL << WING | 1UL << DRAW | 1UL << SQUISH | 1UL << MOUND | 1UL << BOMP)
static void start_moving(u8 row, s16 reach) {
    const struct Placed *p = &sRows[row];
    struct Moving *o = 0;
    u8 i, k = p->kind;
    s16 far = -1;
    for (i = 0; i < MOVING; i++) if (sMoving[i].on && sMoving[i].row == row) return;
    for (i = 0; i < MOVING; i++) if (!sMoving[i].on) { o = &sMoving[i]; break; }
    if (!o) { /* the one that is furthest away goes */
        for (i = 0; i < MOVING; i++) if (sMoving[i].reach > far && !sMoving[i].ridden) { far = sMoving[i].reach; o = &sMoving[i]; }
        if (!o || far <= reach + 100) return;
    }
    o->on = 1; o->row = row; o->state = 0; o->ridden = 0; o->reach = reach; o->param = p->param;
    o->move = k == PLATFORM || p->move == PRESS ? p->move : STILL; o->drawn = k == PLATFORM && p->move != GATE && p->move != HULL; o->timed = o->move < 32 && TIMED >> o->move & 1;
    if (in_level(o->move) && o->param) { o->drawn = 0; if (o->move != PILLAR && o->move != PYRAMID) door_shown(o->param, 1); }     /* the level shows it until it moves */
    o->x = p->x; o->y = p->y; o->z = p->z; o->yaw = p->yaw; o->pitch = o->roll = 0;
    if (k == PLATFORM && p->move == STILL && p->param) o->y -= SUNK;    /* the post */
    o->timer = o->vel = o->off = 0; o->a = p->a; o->b = p->b;
    o->mesh = mesh_at(p->mesh);
    if (o->move == FLOAT) {
        struct Surface *s;
        f32 w = find_water_level(o->x, o->z), h;
        gLevelOnly = 1; h = find_floor(o->x, o->y + 100, o->z, &s); gLevelOnly = 0;
        o->b = w > h ? WHOLE(w) : WHOLE(h) + o->a;
    }
    o->turn = (const s16 (*)[3]) o->axes; o->who = o; o->r = o->mesh->radius;
    o->stale = 1; o->in = o->moved = 0; sRebuild = 1;
    move(o);
    for (i = 0; &sMoving[i] != o; i++) {}
    sMovings |= 1 << i;
    if (o->move != STILL) sLively = 1;
    sReach[i] = NOWHERE;
}

static s32 scaled(s32 a, s16 b) { return mul_32(a >> 16, b) * 2 + mul_q14((u16) a >> 1, b); }

static NOINLINE void moving(void) {
    struct Moving *o;
    struct Surface *floor;
    void *under;
    u8 i, changed, want, on, bit, wants = 0, out = 0;
    if (!sMovings) { if (gSolids) solids_none(); return; }
    if (!sLively && !sRebuild && sTime & 3) return; /* they stay where they are: a look at one step in 4 will do */
    floor = gMarioState->floor;
    under = floor && OWNER(floor) && RAW(gMarioState->pos[1]) - RAW(gMarioState->floorHeight) < 0x40000 ? OWNER(floor) : 0;
    changed = sRebuild; on = sMovings;
    sRebuild = sLively = 0;
    for (i = 0, bit = 1, o = sMoving; on; i++, o++, on >>= 1, bit <<= 1) {
        s16 r, dx, dy, dz, d;
        if (!(on & 1)) continue;
        want = 0;
        if (!o->on) { sMovings &= ~bit; goto known; }
        if (o->move == STILL) { if (sTime & 3) continue; }
        else {
            sLively = 1;
            if (o->ridden != (under == (void *) o)) { o->ridden ^= 1; o->moved = 1; }
            if (o->move == SPIN && o->b > 1 && o->reach < 2000) spin_hits(o);
        }
        if (o->move == LID && (sTime ^ i) & 3 && lid_rests(o)) goto known;      /* shut or open, it rests: nobody stands on it */
        if (o->move != STILL && !o->ridden && o->reach > 700 && o->timed && ((sTime ^ i) & 3)) goto known;       /* those that stay had theirs above */
        if (o->ridden && o->move != STILL) { /* he goes with it */
            s16 x = o->x, y = o->y, z = o->z, old[3][3], j, k;
            u16 yaw = o->yaw, a = o->pitch, b = o->roll;
            fresh(o);
            for (j = 0; j < 3; j++) for (k = 0; k < 3; k++) old[j][k] = o->axes[j][k];
            move(o);
            fresh(o);
            if (yaw != o->yaw || a != o->pitch || b != o->roll) {
                s32 d[3], l[3];
                for (k = 0; k < 3; k++) d[k] = RAW(gMarioState->pos[k]) - ((s32) (k == 0 ? x : k == 1 ? y : z) << 16);
                for (j = 0; j < 3; j++) l[j] = scaled(d[0], old[j][0]) + scaled(d[1], old[j][1]) + scaled(d[2], old[j][2]);
                for (k = 0; k < 3; k++) RAW(gMarioState->pos[k]) = ((s32) (k == 0 ? o->x : k == 1 ? o->y : o->z) << 16) + scaled(l[0], o->turn[0][k]) + scaled(l[1], o->turn[1][k]) + scaled(l[2], o->turn[2][k]);
                gMarioState->faceAngle[1] += o->yaw - yaw;
            } else {
                RAW(gMarioState->pos[0]) += (s32) (o->x - x) << 16;
                RAW(gMarioState->pos[1]) += (s32) (o->y - y) << 16;
                RAW(gMarioState->pos[2]) += (s32) (o->z - z) << 16;
            }
        } else if (o->move != STILL) move(o);
        r = o->r;
        dx = mag(o->x - mx); dy = mag(o->y - my); dz = mag(o->z - mz);
        d = dx > dz ? dx : dz;
        if (dy > d) d = dy;
        o->reach = d - r;
        if (o->reach > (o->drawn ? 3200 : 500)) { if (o->state != (o->move == TRACK ? o->state : AWAY)) o->on = 0; else if (o->move == TRACK && o->state == 0) o->on = 0; goto known; }
        if (o->reach >= 250) goto known;
        fresh(o);
        if (o->mesh->solid & 255 && !(sDoor.on && (sDoor.row == o->row || sDoor.other == o->row))
            && (o->ridden || (mx >= o->x + o->box[0][0] - 400 && mx <= o->x + o->box[0][1] + 400 && mz >= o->z + o->box[2][0] - 400 && mz <= o->z + o->box[2][1] + 400
                && my >= o->y + o->box[1][0] - 600 && my <= o->y + o->box[1][1] + 500))) want = 1;     /* he may get there in this step */
known:
        sReach[i] = o->on && o->drawn ? o->reach : NOWHERE;
        if (want != o->in || (want && o->moved)) { changed = 1; o->in = want; }
        if (want) wants++;
    }
    if (wants > SOLIDS) { /* the nearest ones, whichever was there first */
        changed = 1;
        do {
            s16 most = -32768;
            u8 far = 0;
            for (i = 0; i < MOVING; i++) if (sMoving[i].on && sMoving[i].in && !(out >> i & 1) && !sMoving[i].ridden && sMoving[i].reach > most) { most = sMoving[i].reach; far = i; }
            out |= 1 << far;
        } while (--wants > SOLIDS);
    }
    if (!changed) return;
    solids_none();
    for (i = 0, on = sMovings, o = sMoving; on; i++, o++, on >>= 1) if ((on & 1) && o->on && o->in && !(out >> i & 1)) { solid_add((const struct Solid *) o); o->moved = 0; }
    solids_all();
}

/* ---------- what Mario does with them ---------- */
static int touches(s16 dx, s16 dy, s16 dz, s16 r, s16 h) { /* from him to it; r: and his 37 */
    s16 height = gMarioState->action & ACT_FLAG_SHORT_HITBOX ? 100 : 160;
    if (dx > r || dx < -r || dz > r || dz < -r || dy > height || dy < -h) return 0;
    return mul_32(dx, dx) + mul_32(dz, dz) < mul_32(r, r);
}

static void heart_turns(void) { u32 t = (u32) (u16) sHeartTurn + (u16) sHeartSpeed; sHeartTurn = t; if (t >> 16) gMarioState->healCounter += 4; }
#define paintings() (gLevel == 12 || gLevel == 13 || gLevel == 14 || gLevel == 16 || gLevel == 20)
#include "bits.inc"
void objects_even(void) { sRandom = 0x1234; sWild = 0; }
static void coins(s16 n) { if (gCoins < 100 && gCoins + n >= 100) sHundred = 1; gCoins += n; gMarioState->numCoins = gCoins; gMarioState->healCounter += 4 * n; }

static void use(u8 row, s16 x, s16 y, s16 z, u16 yaw) {
    sUsed.oPosX = x; sUsed.oPosY = y; sUsed.oPosZ = z; sUsed.oMoveAngleYaw = yaw;
    sUsed.oMoveAnglePitch = sUsed.oMoveAngleRoll = 0;
    sUsedRow = row;
}

static void star_of_course(u8 n);
static const struct Dest kExits[] = EXITS;       /* tools/exits.py */
static void star(u8 row) {
    struct MarioState *m = gMarioState;
    u16 i, k = 0;
    if ((m->action & ACT_GROUP_MASK) == ACT_GROUP_CUTSCENE) return;
    sound_on(SND_STAR_SOUND, 255);
    for (i = 0; i < row; i++) { u8 q = sRows[i].kind; if (is_star(q)) k++; }
    if (!(sTaken[gLevel] >> k & 1)) { sTaken[gLevel] |= 1 << k; star_of_course(sRows[row].param); m->numStars = gStarCount; }
    show(row, 0); puffs(sRows[row].x, sRows[row].y + 10, sRows[row].z, 30);
    i = kExits[2 * gLevel].area < 0 || sRows[row].param == 6;   /* he stays: the castle's stars, and the one for a hundred coins */
    m->hurtCounter = 0; m->healCounter = 31;
    use(row, sRows[row].x, sRows[row].y, sRows[row].z, 0);
    m->interactObj = m->usedObj = &sUsed;
    set_mario_action(m, m->action & ACT_FLAG_AIR ? ACT_FALL_AFTER_STAR_GRAB : m->action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER) ? ACT_STAR_DANCE_WATER : i ? ACT_STAR_DANCE_NO_EXIT : ACT_STAR_DANCE_EXIT, i);
}

static void mushroom(u8 size, s16 x, s16 y, s16 z, u16 yaw, s16 speed, s16 vy);
static u8 star_flies(s16 row, u8 red, s16 x, s16 y, s16 z);
static void appear(u8 kind) {
    u16 i;
    for (i = 0; i < sCount; i++) if (sRows[i].kind == kind) { if ((kind == REDSTAR || kind == SECRETSTAR) && star_flies(i, 1, sRows[i].x, sRows[i].y, sRows[i].z)) return; show(i, 1); }
    if (kind != BLUE) sound_on(SND_STAR_APPEARS, 255); }

static __attribute__((noinline)) void open_gate(u8 row) { /* a gate: what stops him, and its bars */
    u8 i;
    if (gone(row)) return;
    sound_at(SND_WALL_BREAKS, sRows[row].x - mx, sRows[row].z - mz);
    puffs(sRows[row].x, sRows[row].y + 127, sRows[row].z, 200); breaks(sRows[row].x, sRows[row].y + 100, sRows[row].z);
    show(row, 0); door_shown(sRows[row].param, 0);
    for (i = 0; i < MOVING; i++) if (sMoving[i].on && sMoving[i].row == row) sMoving[i].on = 0;
}

#if defined(SCRIPT) || defined(ON_PC) || defined(MARKS)  /* the tests want to be there at once */
#define TELEPORTS sound_on(SND_TELEPORT, 230);
#else
#define TELEPORTS set_mario_action(gMarioState, ACT_TELEPORT_FADE_OUT, 0);  /* it has the sound */
#endif
static void go(s16 to, u8 keep) {
    const struct Dest *d = (const struct Dest *) (sBase + sThings->at_dest) + to;
    gWarp.area = d->area; gWarp.how = d->how; gWarp.x = d->x; gWarp.y = d->y; gWarp.z = d->z; gWarp.yaw = d->yaw; gWarp.keep = keep; gWarp.wipe = WIPE_STAR;
}

static __attribute__((noinline)) u8 locked(const struct Placed *p) { /* the decomp's interact_door, interact_warp_door */
    static const u8 kWant[] = { 1, 3, 8, 30, 50, 70 };
    u8 i, text = 22;
    if (p->kind == WARPDOOR) {
        if (!p->b || sKeys & (p->b == 2 ? 1 : 2)) return 0;
        if (sKeys & 3) text = 23;
    } else {
        if ((s16) gStarCount >= p->b) return 0;
        for (i = 0; i < 6; i++) if (kWant[i] == p->b) text = 24 + i;
    }
    if (!sDoorSaid) { set_mario_action(gMarioState, ACT_IDLE, 0); if (text > 24) sMissing = p->b - gStarCount; objects_say(text); }
    sDoorSaid = 3;
    return 1;
}
static void key_begins(const struct Placed *p, u16 turn);
static void door(u8 row) {
    struct MarioState *m = gMarioState;
    const struct Placed *p = &sRows[row];
    s16 dyaw;
    u16 i, arg;
    if (sDoorSaid) sDoorSaid = 3;
    if (sDoor.on || (m->action != ACT_WALKING && m->action != ACT_DECELERATING)) return;
    if (locked(p)) return;
    if (p->kind == WARPDOOR && p->b && !(sKeys & (p->b == 2 ? 4 : 8)) && !sFilming) { /* for the first time he turns the key in it */
        dyaw = p->yaw - turn_to(p->z - mz, p->x - mx);
        use(row, p->x, p->y, p->z, p->yaw); m->interactObj = m->usedObj = &sUsed;
        sKeys |= p->b == 2 ? 4 : 8;
        set_mario_action(m, ACT_UNLOCKING_KEY_DOOR, dyaw >= -0x4000 && dyaw <= 0x4000 ? 1 : 2);
        key_begins(p, dyaw >= -0x4000 && dyaw <= 0x4000 ? 0 : 0x8000);
        return;
    }
    if (sFilming) return;
    dyaw = p->yaw - turn_to(p->z - mz, p->x - mx);
    arg = dyaw >= -0x4000 && dyaw <= 0x4000 ? 1 : 2;
    use(row, p->x, p->y, p->z, p->yaw);
    m->interactObj = m->usedObj = &sUsed;
    sound_on(p->kind == STARDOOR ? SND_STAR_DOOR_OPEN : gLevel == IRON_DOORS ? SND_IRON_OPEN : SND_DOOR_OPEN, 230);
    sDoor.on = 1; sDoor.arg = arg; sDoor.row = row; sDoor.other = -1; sDoor.time = 0; sDoor.to = p->kind == WARPDOOR ? p->a : -1;
    door_shown(p->param, 0);
    see_rooms(sShown | ((const u32 *) (sBase + sThings->at_doors))[p->param]);
    if (p->kind == STARDOOR) {
        for (i = 0; i < sCount; i++) if (i != row && sRows[i].kind == STARDOOR && mag(sRows[i].x - p->x) < 300 && mag(sRows[i].z - p->z) < 300 && mag(sRows[i].y - p->y) < 100) {
            sDoor.other = i;
            door_shown(sRows[i].param, 0);
        }
        set_mario_action(m, ACT_ENTERING_STAR_DOOR, arg);
    } else set_mario_action(m, arg & 1 ? ACT_PULLING_DOOR : ACT_PUSHING_DOOR, arg | (p->kind == WARPDOOR ? 4 : 0));
}

/* The camera at a door (sCutsceneDoorPull, ..Push, ..Warp): 0 as always, 1 it stands still, else so far behind him, there */
s16 objects_door_view(u16 *yaw) {
    s16 k = sDoor.time - (sDoor.arg & 1 ? 30 : 20);
    if (!sDoor.on || !gObjects) return 0;
    if (sDoor.to >= 0 || k < 0) return 1;
    *yaw = sRows[sDoor.row].yaw + (sDoor.arg & 2 ? 0 : 0x8000);
    return k > 2 ? 225 : 250 - 7 * k;      /* there to 150: but nearer than 200 he cannot be drawn */
}

static void close_door(void) {
    if (!sDoor.on) return;
    sDoor.time++;
    if (sDoor.time < (sRows[sDoor.row].kind == STARDOOR ? 66 : 80)) return;
    sDoor.on = 0;
    sound_on(sRows[sDoor.row].kind == STARDOOR ? SND_STAR_DOOR_CLOSE : gLevel == IRON_DOORS ? SND_IRON_CLOSE : SND_DOOR_CLOSE, 230);
    door_shown(sRows[sDoor.row].param, 1);
    if (sDoor.other >= 0) door_shown(sRows[sDoor.other].param, 1);
    sRoom = 0;                      /* what is shown is made up anew */
}

static void pole(u8 row, const struct Placed *p) {
    struct MarioState *m = gMarioState;
    u32 id = m->action & ACT_ID_MASK;
    if (id < 0x080 || id >= 0x0A0) return;
    if ((m->prevAction & ACT_FLAG_ON_POLE) && sUsedRow == row) return;
    use(row, p->x, p->y, p->z, 0);
    sUsed.hitboxHeight = p->kind == TREE ? 500 : p->param * 10;
    sUsed.hitboxRadius = 80;
    sUsed.hitboxDownOffset = 0;
    sUsed.behavior = p->kind == TREE ? bhvTree : bhvPoleGrabbing;
    m->interactObj = m->usedObj = &sUsed;
    id = m->forwardVel <= 10.0f;
    m->vel[1] = 0.0f; m->forwardVel = 0.0f;
    m->marioObj->oMarioPoleUnk108 = 0;
    m->marioObj->oMarioPoleYawVel = id ? 0 : 0x1000;
    m->marioObj->oMarioPolePos = m->pos[1] - sUsed.oPosY;
    set_mario_action(m, id ? ACT_GRAB_POLE_SLOW : ACT_GRAB_POLE_FAST, 0);
}

/* the decomp's determine_interaction: 0 he does not attack, 1 punch, kick or trip, 2 from above, 3 ground pound, 4 fast, 5 from below */
static u8 struck(s16 dx, s16 y, s16 dz) {
    struct MarioState *m = gMarioState;
    u32 action = m->action;
    if (action & ACT_FLAG_ATTACKING) {
        if (action == ACT_PUNCHING || action == ACT_MOVE_PUNCHING || action == ACT_JUMP_KICK) {
            s16 d = turn_to(dz, dx) - m->faceAngle[1];
            if ((m->flags & (MARIO_PUNCHING | MARIO_KICKING)) && d >= -0x2AAA && d <= 0x2AAA) return 1;
            if ((m->flags & MARIO_TRIPPING) && d >= -0x4000 && d <= 0x4000) return 1;
        } else if (action == ACT_GROUND_POUND || action == ACT_TWIRLING) { if (m->vel[1] < 0.0f) return 3; }
        else if (action == ACT_GROUND_POUND_LAND || action == ACT_TWIRL_LAND) { if (m->vel[1] < 0.0f && m->actionState == 0) return 3; }
        else if (action == ACT_SLIDE_KICK || action == ACT_SLIDE_KICK_SLIDE) return 4;
        else if (m->forwardVel <= -26.0f || m->forwardVel >= 26.0f) return 4;
    }
    if (action & ACT_FLAG_AIR) {
        if (m->vel[1] < 0.0f) { if (my > y) return 2; }
        else if (my < y) return 5;
    }
    return 0;
}

static void recoil(void) { /* bounce_back_from_attack */
    struct MarioState *m = gMarioState;
    if (m->action == ACT_PUNCHING) m->action = ACT_MOVE_PUNCHING;
    mario_set_forward_vel(m, m->action & ACT_FLAG_AIR ? -16.0f : -48.0f);
}
static u8 attack(s16 dx, s16 y, s16 dz) { u8 hit = struck(dx, y, dz); if (hit == 1) recoil(); return hit; }

/* push_mario_out_of_object: r is both radii and its padding */
static NOINLINE void shoved(s16 x, s16 z, s16 r) {
    struct MarioState *m = gMarioState;
    s16 dx = mx - x, dz = mz - z;
    u16 to = m->faceAngle[1];
    f32 fx, fz;
    struct Surface *s;
    if ((m->action & ACT_FLAG_INTANGIBLE) || mag(dx) > r || mag(dz) > r || mul_32(dx, dx) + mul_32(dz, dz) >= mul_32(r, r)) return;
    if (dx | dz) to = turn_to(dz, dx);
    r++;                            /* the sine is rounded down: or he would be pushed again */
    RAW(fx) = (s32) (x + q15(r, sine(to))) << 16; RAW(fz) = (s32) (z + q15(r, cosine(to))) << 16;
    f32_find_wall_collision(&fx, &m->pos[1], &fz, 60.0f, 50.0f);
    find_floor(fx, m->pos[1], fz, &s);
    if (!s) return;
    RAW(m->marioObj->header.gfx.pos[0]) += RAW(fx) - RAW(m->pos[0]); RAW(m->marioObj->header.gfx.pos[2]) += RAW(fz) - RAW(m->pos[2]);
    m->pos[0] = fx; m->pos[2] = fz; mx = WHOLE(fx); mz = WHOLE(fz);
}
static NOINLINE void away_from(s16 x, s16 z, s16 r) { /* cur_obj_push_mario_away */
    struct MarioState *m = gMarioState;
    s16 dx = mx - x, dz = mz - z, d;
    s32 ax, az;
    if (mag(dx) > r || mag(dz) > r) return;
    d = root(mul_32(dx, dx) + mul_32(dz, dz));
    if (d >= r) return;
    ax = mul_32(dx, r - d) / r; az = mul_32(dz, r - d) / r;
    mx += (s16) ax; mz += (s16) az;
    RAW(m->pos[0]) += ax << 16; RAW(m->pos[2]) += az << 16;
    RAW(m->marioObj->header.gfx.pos[0]) += ax << 16; RAW(m->marioObj->header.gfx.pos[2]) += az << 16;
}

static void hurt(s16 x, s16 y, s16 z, s16 damage) { /* take_damage_and_knock_back, determine_knockback_action */
    static const u32 back[3][3] = { { ACT_SOFT_BACKWARD_GROUND_KB, ACT_BACKWARD_GROUND_KB, ACT_HARD_BACKWARD_GROUND_KB }, { ACT_BACKWARD_AIR_KB, ACT_BACKWARD_AIR_KB, ACT_HARD_BACKWARD_AIR_KB }, { ACT_BACKWARD_WATER_KB, ACT_BACKWARD_WATER_KB, ACT_BACKWARD_WATER_KB } };
    static const u32 forward[3][3] = { { ACT_SOFT_FORWARD_GROUND_KB, ACT_FORWARD_GROUND_KB, ACT_HARD_FORWARD_GROUND_KB }, { ACT_FORWARD_AIR_KB, ACT_FORWARD_AIR_KB, ACT_HARD_FORWARD_AIR_KB }, { ACT_FORWARD_WATER_KB, ACT_FORWARD_WATER_KB, ACT_FORWARD_WATER_KB } };
    struct MarioState *m = gMarioState;
    s16 where = 0, how = 0, to, d;
    if (m->invincTimer || (m->action & (ACT_FLAG_INTANGIBLE | ACT_FLAG_INVULNERABLE))) return;
    mario_drop_held_object(m);
    m->hurtCounter += 4 * (m->flags & MARIO_CAP_ON_HEAD ? damage : damage + (damage + 1) / 2);
    sound_on(SND_ATTACKED, 230);
    use(255, x, y, z, 0);
    sUsed.oDamageOrCoinValue = damage;
    m->interactObj = &sUsed;
    if (m->action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER)) where = 2;
    else if (m->action & (ACT_FLAG_AIR | ACT_FLAG_ON_POLE | ACT_FLAG_HANGING)) where = 1;
    if ((s16) (m->health - 0x40 * m->hurtCounter) < 0x100 || damage >= 4) how = 2;
    else if (damage >= 2) how = 1;
    to = turn_to(z - mz, x - mx);
    d = to - m->faceAngle[1];
    m->faceAngle[1] = to;
    if (where == 2) {
        if (m->forwardVel < 28.0f) mario_set_forward_vel(m, 28.0f);
        if (my >= y) { if (m->vel[1] < 20.0f) m->vel[1] = 20.0f; } else if (m->vel[1] > 0.0f) m->vel[1] = 0.0f;
    } else if (m->forwardVel < 16.0f) mario_set_forward_vel(m, 16.0f);
    if (d >= -0x4000 && d <= 0x4000) { m->forwardVel = -m->forwardVel; set_mario_action(m, back[where][how], damage); }
    else { m->faceAngle[1] += 0x8000; set_mario_action(m, forward[where][how], damage); }
    m->invincTimer = 30;
}

/* ---------- what he carries: the decomp's calls ---------- */
static void let_go(s16 fore, s16 up);
#define LIGHT(k) ((k) == CRATE || (k) == BOBOMB || (k) == PENGUIN || (k) == MIPS || (k) == UKIKI)
static u8 grabs(void) { /* able_to_grab_object */
    struct MarioState *m = gMarioState;
    return m->action == ACT_DIVE || m->action == ACT_DIVE_SLIDE || ((m->action == ACT_PUNCHING || m->action == ACT_MOVE_PUNCHING) && m->actionArg < 2);
}
/* interact_grabbable: his hands are for it, or he is pushed out of it. r: its radius */
static NOINLINE void to_hold(struct Enemy *e, s16 r, s16 h) {
    s16 x = e->x >> 16, z = e->z >> 16;
    if (sCarried) return;
    if (sHolds == e) sHolds = 0;
    if ((gMarioState->action & ACT_FLAG_INTANGIBLE) || !touches(x - mx, (s16) (e->y >> 16) - my, z - mz, r + 37, h)) return;
    if (grabs()) sHolds = e; else shoved(x, z, r + 32);
}
u32 mario_check_object_grab(struct MarioState *m) { /* he punches: is there something to take hold of? */
    struct Enemy *e = sHolds;
    s16 d;
    if (!e || sCarried || m->heldObj || !grabs()) return 0;
    if ((m->action == ACT_DIVE || m->action == ACT_DIVE_SLIDE) && !LIGHT(e->kind)) return 0;
    where();
    d = turn_to((s16) (e->z >> 16) - mz, (s16) (e->x >> 16) - mx) - m->faceAngle[1];
    if (d < -0x2AAA || d > 0x2AAA) return 0;
    if (e->kind == BOWSER) {
        d = m->faceAngle[1] - e->yaw;
        if (d < -0x5555 || d > 0x5555) return 0;
        use(e->row, e->x >> 16, e->y >> 16, e->z >> 16, e->yaw);
        sUsed.behavior = bhvBowser; m->interactObj = m->usedObj = &sUsed; sCarried = 1;
        m->faceAngle[1] = e->yaw; m->angleVel[1] = d;
        set_mario_action(m, ACT_PICKING_UP_BOWSER, 0);
        return 1;
    }
    use(e->row, e->x >> 16, e->y >> 16, e->z >> 16, e->yaw);
    sUsed.behavior = e->kind == CRATE || e->kind == BOBOMB ? 0 : bhvKingBobomb;
    sUsed.oInteractionSubtype = e->kind == CRATE || e->kind == BOBOMB ? 0 : INT_SUBTYPE_GRABS_MARIO;        /* it is heavy */
    m->interactObj = m->usedObj = &sUsed;
    sCarried = 1;
    if (!(m->action & ACT_FLAG_AIR)) set_mario_action(m, m->action & ACT_FLAG_DIVING ? ACT_DIVE_PICKING_UP : ACT_PICKING_UP, 0);
    return 1;
}
void mario_grab_used_object(struct MarioState *m) { if (sHolds && sCarried && !m->heldObj) { m->heldObj = m->usedObj; sCarried = 2; } }
void mario_drop_held_object(struct MarioState *m) { if (m->heldObj) { m->heldObj = 0; let_go(20, 50); } }
void mario_throw_held_object(struct MarioState *m) { if (m->heldObj && sHolds && sHolds->kind == BOBOMB) { m->heldObj = 0; let_go(25, 20); return; } if (m->heldObj && sHolds && sHolds->kind == CRATE) { m->heldObj = 0; let_go(40 + WHOLE(m->forwardVel), 20); } else mario_drop_held_object(m); }
void mario_stop_riding_object(struct MarioState *m) {
    if (!m->riddenObj) return;
    m->riddenObj = 0;
    puff(mx, my, mz);
    sound_on(SND_DYING_ENEMY, 230); song(0);
}
void mario_stop_riding_and_holding(struct MarioState *m) { mario_drop_held_object(m); mario_stop_riding_object(m); }
static int ride(u8 i, s16 x, s16 y, s16 z) { /* interact_koopa_shell */
    struct MarioState *m = gMarioState;
    if ((m->action & ACT_FLAG_RIDING_SHELL) || m->heldObj || (m->action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER | ACT_FLAG_INTANGIBLE | ACT_FLAG_INVULNERABLE))) return 0;
    if (!((m->action & ACT_FLAG_AIR) && m->vel[1] < 0.0f && my > y) && m->action != ACT_WALKING) return 0;
    use(255, x, y, z, m->faceAngle[1]);
    m->interactObj = m->usedObj = m->riddenObj = &sUsed;
    song(SONG_POWERUP);
    set_mario_action(m, ACT_RIDING_SHELL_GROUND, 0);
    return 1;
}

/* ---------- enemies ---------- */
static const s16 kScale[3] = { 384, 896, 128 };     /* Goombas: 1.5, 3.5, 0.5 */

/* King Bob-omb, king_bobomb.inc.c. state: below; wall: the part of it; size: how often he must still be thrown; target: counts his steps,
   walk: how often Mario struggled, run: he stands still that long */
enum { K_WAITS, K_STANDS, K_WALKS, K_HAS_HIM, K_THROWN, K_HOME, K_LIES, K_DIES, K_GONE, K_HELD };
#define K_HIGH 50 /* Mario in his hands: above his feet */
static __attribute__((noinline)) void drop(u8 what, s16 x, s16 y, s16 z, s16 vx, s16 vz) {
    u8 i;
    struct Surface *s;
    for (i = 0; i < LOOT; i++) if (!sLoot[i].on) {
        f32 h;
        gLevelOnly = 1; h = find_floor(x, y + 60, z, &s); gLevelOnly = 0;
        if (!s) return;
        sLoots = 1; sLoot[i].on = what; sLoot[i].x = x; sLoot[i].y = y + 40; sLoot[i].z = z; sLoot[i].vx = vx; sLoot[i].vz = vz; sLoot[i].vy = 40; sLoot[i].timer = 300; sLoot[i].floor = WHOLE(h);
        return;
    }
}
static void loot(s16 x, s16 y, s16 z) { drop(L_COIN, x, y, z, 0, 0); }
static void coins_fly(u8 n, s16 x, s16 y, s16 z) { /* all round */
    u8 i;
    u16 a = chance();
    for (i = 0; i < n; i++, a += 0x3700) drop(L_COIN, x, y, z, q15(12, sine(a)), q15(12, cosine(a)));
}

static void one_up(void) { gMarioState->numLives++; sound_on(SND_ONE_UP, 240); }

static void cap(u8 what) { /* interact_cap */
    static const u32 flag[3] = { MARIO_WING_CAP, MARIO_METAL_CAP, MARIO_VANISH_CAP };
    struct MarioState *m = gMarioState;
    s16 time = what == L_WING ? 1800 : 600;
    m->flags &= ~MARIO_CAP_ON_HEAD & ~MARIO_CAP_IN_HAND;
    m->flags |= flag[what - L_WING];
    if (time > (s16) m->capTimer) m->capTimer = time;
    if ((m->action & ACT_FLAG_IDLE) || m->action == ACT_WALKING) { m->flags |= MARIO_CAP_IN_HAND; set_mario_action(m, ACT_PUTTING_ON_CAP, 0); }
    else m->flags |= MARIO_CAP_ON_HEAD;
    sound_on(SND_STAR_SOUND, 230); sound_on(SND_HERE_WE_GO, 230);
    song(what == L_METAL ? SONG_METAL : SONG_POWERUP);
}

static u8 into(const struct WallCollisionData *c, u16 yaw) { return mag((s16) ((u16) atan2s(c->walls[0]->normal.z, c->walls[0]->normal.x) - yaw)) > 0x4000; }  /* does it move into that wall, and not away from it? */
static void burn(void);
static NOINLINE void shown_step(void);
static void bowser_flies(struct Enemy *e);
static void wave_step(void);
static NOINLINE void loots(void) {
    u8 i;
    if (!sLoots) return;
    sLoots = 0;
    for (i = 0; i < LOOT; i++) if (sLoot[i].on) {
        u8 what = sLoot[i].on;
        sLoots = 1;
        if (what >= L_FIRE && what != L_SHELL) { /* a shot */
            s16 vx = sLoot[i].vx, vz = sLoot[i].vz, dx, dy, dz;
            if (what == L_FIRE) { /* floor: where to, vx: how fast, vz: how fast at last */
                u16 yaw = sLoot[i].floor;
                s16 v = vx, to = (s16) turn_to(mz - sLoot[i].z, mx - sLoot[i].x) - (s16) yaw;
                if (v > sLoot[i].vz) { if ((u8) ((u8) sTime * 154) < 154) sLoot[i].vx--; } else sLoot[i].floor = yaw += to > 0x200 ? 0x200 : to < -0x200 ? -0x200 : to;
                vx = q15(v, sine(yaw)); vz = q15(v, cosine(yaw));
            } else if (what == L_SNOW || what == L_ROCK || sLoot[i].floor) sLoot[i].vy -= what == L_SNOW ? 3 : 4;
            sLoot[i].x += vx; sLoot[i].y += sLoot[i].vy; sLoot[i].z += vz;
            if (!--sLoot[i].timer || sLoot[i].y < -11000) { sLoot[i].on = 0; continue; }
            if ((sTime + i & 1) == 0 && !(sLoot[i].floor && what != L_FIRE)) { /* walls and the ground */
                struct Surface *s;
                s16 h = WHOLE(*(f32 []) { find_floor(sLoot[i].x, sLoot[i].y + 78, sLoot[i].z, &s) });
                struct WallCollisionData c;
                c.x = sLoot[i].x; c.y = sLoot[i].y; c.z = sLoot[i].z; c.offsetY = 10.0f; c.radius = 30.0f;
                if (!s) { sLoot[i].on = 0; continue; }
                if (find_wall_collisions(&c)) { if (into(&c, turn_to(vz, vx))) { sLoot[i].on = 0; continue; } sLoot[i].x = WHOLE(c.x); sLoot[i].z = WHOLE(c.z); }
                if (sLoot[i].y <= h) {
                    if (what == L_FIRE) sLoot[i].y = h; else {
                        sLoot[i].on = 0;
                        if (what != L_BULLET) { if (what != L_SNOW) puff(sLoot[i].x, h, sLoot[i].z); else snows(6, sLoot[i].x, h, sLoot[i].z, 7, 15, 90); if (what == L_SNOW) sound_at(SND_MOVING_IN_SAND, sLoot[i].x - mx, sLoot[i].z - mz); }
                        continue;
                    }
                }
            }
            dx = sLoot[i].x - mx; dy = sLoot[i].y - my; dz = sLoot[i].z - mz;
            if (sLoot[i].floor && what == L_BULLET) continue;
            if (what == L_FIRE ? touches(dx, dy, dz, 37 + (sFire[i] * 35 >> 7), sFire[i] * 35 >> 6) : what == L_BULLET ? touches(dx, dy - 50, dz, sFire[i] ? 87 : 137, 50) : what == L_SNOW ? touches(dx, dy - 12, dz, 62, 25) : touches(dx, dy - 15, dz, 67, 15)) {
                if (what == L_FIRE) { sLoot[i].on = 0; burn(); continue; }
                if (gMarioState->flags & MARIO_VANISH_CAP) continue;
                if (what == L_BULLET && (gMarioState->flags & MARIO_METAL_CAP)) { sLoot[i].floor = 1; sLoot[i].vx = -vx / 16; sLoot[i].vz = -vz / 16; sLoot[i].vy = 30; sound_on(SND_METAL_BONK, 220); continue; }    /* off him, and down */
                sLoot[i].on = 0;
                if (what == L_BULLET && sFire[i]) purples(sLoot[i].x, sLoot[i].y, sLoot[i].z);
                if (!(gMarioState->flags & MARIO_METAL_CAP)) hurt(sLoot[i].x, sLoot[i].y, sLoot[i].z, 1);
            }
            continue;
        }
        if (sLoot[i].vx | sLoot[i].vz) {
            struct Surface *s;
            f32 h;
            s16 x = sLoot[i].x + sLoot[i].vx, z = sLoot[i].z + sLoot[i].vz;
            if ((sTime + i & 3) == 0) {
                gLevelOnly = 1; h = find_floor(x, sLoot[i].y + 60, z, &s); gLevelOnly = 0;
                if (!s || WHOLE(h) > sLoot[i].y + 50) { sLoot[i].vx = -sLoot[i].vx; sLoot[i].vz = -sLoot[i].vz; x = sLoot[i].x; z = sLoot[i].z; } else sLoot[i].floor = WHOLE(h);
            }
            sLoot[i].x = x; sLoot[i].z = z;
        }
        if ((what == L_1UP || what == L_SHELL) && (sTime & 1) == 0) sparkle(sLoot[i].x, sLoot[i].y + 20, sLoot[i].z);
        sLoot[i].vy -= 4; sLoot[i].y += sLoot[i].vy;
        if (sLoot[i].y < sLoot[i].floor) {
            sLoot[i].y = sLoot[i].floor; sLoot[i].vy = sLoot[i].vy < -12 ? -sLoot[i].vy >> 1 : 0;
            if (what == L_COIN) { if (sLoot[i].vy) sound_at(SND_COIN_DROP, sLoot[i].x - mx, sLoot[i].z - mz); sLoot[i].vx = sLoot[i].vx * 3 / 4; sLoot[i].vz = sLoot[i].vz * 3 / 4; }
        }
        if (!--sLoot[i].timer) sLoot[i].on = 0;
        else if (sLoot[i].timer < 285 && touches(sLoot[i].x - mx, sLoot[i].y - my, sLoot[i].z - mz, 137, 64) && (what != L_SHELL || ride(i, sLoot[i].x, sLoot[i].y, sLoot[i].z))) {
            sLoot[i].on = 0;
            if (what == L_COIN || what == L_BLUE) { coins(what == L_BLUE ? 5 : 1); coin_sparkles(sLoot[i].x, sLoot[i].y, sLoot[i].z); sound_on(SND_COIN, 220); } else if (what != L_SHELL) cap(what);
        }
    }
}

/* ---------- boxes ---------- */
static void not_solid(u8 row) { u8 i; for (i = 0; i < MOVING; i++) if (sMoving[i].on && sMoving[i].row == row) sMoving[i].on = 0; }

static __attribute__((noinline)) void broken(u8 row) {
    const struct Placed *p = &sRows[row];
    show(row, 0); not_solid(row);
    sound_on(SND_BREAK_BOX, 230);
    puff(p->x, p->y + 50, p->z);
    if (p->kind == BOX) { breaks(p->x, p->y, p->z); door_shown(p->param, 0); coins_fly(p->a, p->x, p->y, p->z); return; }
    bits(B_STARS + (p->a < 3 ? p->a : 3), 8, p->x, p->y + 100, p->z, 30, 0, 50, 77);
    switch (p->a) {
        case 0: case 1: case 2: drop(L_WING + p->a, p->x, p->y, p->z, 0, 0); sCapBox = row + 1; sCapTime = 300; break;
        case 3: drop(L_SHELL, p->x, p->y, p->z, 0, 0); sCapBox = row + 1; sCapTime = 300; break;
        case 4: drop(L_COIN, p->x, p->y, p->z, 0, 0); break;
        case 5: coins_fly(3, p->x, p->y, p->z); break;
        case 6: coins_fly(10, p->x, p->y, p->z); break;
        case 7: case 9: mushroom(p->a == 7 ? 2 : 3, p->x, p->y, p->z, gMarioState->faceAngle[1], 3 * 16, 20 * 256); break;
        default: show(p->b, 1); sound_on(SND_STAR_APPEARS, 255); jingle(SND_JINGLE_APPEARS);
    }
}

static NOINLINE void boxes_blink(int on) { u16 i; for (i = 0; i < sCount; i++) if (sRows[i].kind == BOX && sRows[i].b == sShower && !gone(i)) door_shown(sRows[i].param, on); }
static void hidden_boxes(int on) { u16 i; for (i = 0; i < sCount; i++) if (sRows[i].kind == BOX && sRows[i].b == sShower && gone(i) == (on != 0)) { show(i, on); door_shown(sRows[i].param, on); if (!on) not_solid(i); } }

extern s16 gSaveOptSelectIndex;
/* what an area keeps, and the clock's speed: clock.inc */
struct Kept { u16 magic; u8 level, speed, hundred, last; struct { s16 v, to, wait, t; u16 at; } belt; u8 area[4], gone[4][32]; s16 key[4]; s32 high; };
#ifdef ON_PC
static struct Kept sKept_;
#define KEPT (&sKept_)
#else
typedef char kept_fits[sizeof(struct Kept) <= 0xC0 ? 1 : -1];     /* then sa1/actors.h, mesh_axes */
#define KEPT ((struct Kept *) 0x413E00)     /* behind Mario's rows of the first picture: snes/main.s, m_spans */
#endif
typedef char kept_fits[sizeof(struct Kept) <= 0x100 ? 1 : -1];
#define KEPT_MAGIC 0x4D37
extern const u8 kCourse[];                  /* game.c */
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
#include "talk.inc"
#include "hat.inc"
#ifndef ON_PC
#pragma clang attribute pop
#endif
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
#include "places.inc"
#ifndef ON_PC
#pragma clang attribute pop
#endif
static void star_of_course(u8 n) { /* a star that he had already does not count again: the areas of a course share theirs */
    u8 c = kMain[gLevel];
    if (!c || !(sStars[c] >> n & 1)) gStarCount++;
    sStars[c] |= 1 << n;
    if (c && gCoins > sBest[c]) sBest[c] = gCoins > 255 ? 255 : gCoins;
    sLast100 = n == 6; gLastStar[0] = c; gLastStar[1] = n;
    gSaveOptSelectIndex = 0;
}
/* the cheats' page: star n of this course, as if he had touched it. 0: there is none */
int objects_collect(u8 n) {
    u16 i;
    struct MarioState *m = gMarioState;
    if (!gObjects || (m->action & ACT_GROUP_MASK) == ACT_GROUP_CUTSCENE) return 0;
    for (i = 0; i < sCount; i++) if (is_star(sRows[i].kind) && sRows[i].param == n) { star(i); return 1; }
    if (!kMain[gLevel] || n > 5) return 0;
    star_of_course(n); m->numStars = gStarCount;       /* it is in another area of the course */
    sound_on(SND_STAR_SOUND, 255);
    use(255, mx, my, mz, 0); m->interactObj = m->usedObj = &sUsed; m->hurtCounter = 0; m->healCounter = 31;
    set_mario_action(m, m->action & ACT_FLAG_AIR ? ACT_FALL_AFTER_STAR_GRAB : m->action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER) ? ACT_STAR_DANCE_WATER : ACT_STAR_DANCE_EXIT, 0);
    return 1;
}
int objects_has_star(u8 n) { u8 c = kMain[gLevel]; return c ? sStars[c] >> n & 1 : 0; }
/* he leaves the area: with a star, or dead. 0: it leads nowhere */
int objects_exit(u8 star) {
#ifdef TOUR             /* for measuring only: he stays, as in playtest 11, so the same scenes are compared */
    return 0;
#endif
    const struct Dest *d = &kExits[2 * gLevel + !star];
    if (!gObjects || d->area < 0) return 0;
    sDoor.to = -1;
    gWarp.area = d->area; gWarp.how = d->how; gWarp.x = d->x; gWarp.y = d->y; gWarp.z = d->z; gWarp.yaw = d->yaw; gWarp.keep = 0;
    gWarp.wipe = star ? WIPE_MARIO : (u8) gHarnessWarpRequest == WARP_OP_DEATH ? WIPE_BOWSER : WIPE_CIRCLE;
    return 1;
}
#define far_away(dx, dz) (mag(dx) > 1500 || mag(dz) > 1500)
#if defined(SCRIPT) || defined(ON_PC)
void objects_behind(s16 *x, s16 *y, s16 *z, u16 *yaw) {
    u8 i;
    for (i = 0; i < ENEMIES; i++) if (sEnemies[i].on && sEnemies[i].kind == BOWSER) {
        const struct Enemy *e = &sEnemies[i];
        *yaw = e->yaw; *x = (e->x >> 16) - q15(320, sine(e->yaw)); *y = e->y >> 16; *z = (e->z >> 16) - q15(320, cosine(e->yaw));
    }
}
void objects_coins(s16 n) { coins(n); }     /* the tests give him some */
#endif
static void star_100(void) { /* touched */
    struct MarioState *m = gMarioState;
    star_of_course(6); m->numStars = gStarCount; sound_on(SND_STAR_SOUND, 255);
    use(255, mx, my, mz, 0); m->interactObj = m->usedObj = &sUsed; m->hurtCounter = 0; m->healCounter = 31;
    set_mario_action(m, m->action & ACT_FLAG_AIR ? ACT_FALL_AFTER_STAR_GRAB : m->action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER) ? ACT_STAR_DANCE_WATER : ACT_STAR_DANCE_NO_EXIT, 1);
}
static void pales_step(void) {
    u8 i;
    for (i = 0; i < sPale.n; i++) if (sPale.on[i] == 1) {
        const struct Placed *p = &sRows[sPale.row[i]];
        if (touches(p->x - mx, p->y - my, p->z - mz, 117, 50) && (gMarioState->action & ACT_GROUP_MASK) != ACT_GROUP_CUTSCENE) { sPale.on[i] = 0; star(sPale.row[i]); }
    }
}
static NOINLINE void ticks(u16 left, u8 last) { /* purple_switch.inc.c, blue_coin.inc.c: two a second, at the end four */
    if (left > last ? left % 15 == 0 : (left & 15) == 0 || (left & 15) == 8) sound_on(left > last ? SND_TICK : SND_SWITCH_TICK_SLOW, 200);
}
static void boxes_step(void) { /* what is there only for a while; the heart */
    if (sPale.n) pales_step();
    if (sHundred && kMain[gLevel] && star_here(mx, my + 100, mz, -2)) sHundred = 0;
    if (sBossHere && !--sBossHere) { sBoss = 0; song(0); }
    wave_step();
    if (sShowing) { if (sShowing > 3) ticks(sShowing - 3, 40); if (!--sShowing) hidden_boxes(0); else if (sShowing <= 43) boxes_blink(!(sShowing & 1)); }
    if (sCapBox && !--sCapTime) { show(sCapBox - 1, 1); sCapBox = 0; }
    if (!sHeart && sHeartSpeed) { sHeartSpeed -= 50; if (sHeartSpeed < 400) { sHeartSpeed = sHeartTurn = 0; return; } heart_turns(); }
    sHeart = 0;
}

static void foe_start(struct Enemy *e, const struct Placed *p);
static u8 from_afar(const struct Enemy *e);
static s16 enemy_far(s16 x, s16 y, s16 z) { s16 a = mag(x - mx) >> 1, b = mag(z - mz) >> 1, c = mag(y - my); return a + b + c < 0 ? 32767 : a + b + c; }
/* a free one; all are used: it takes the place of the one that is furthest away, above and below too, if that is more than far */
static NOINLINE u8 room_for(s16 far) {
    u8 i, k;
    struct Enemy *e = sEnemies;
    for (i = 0; i < ENEMIES; i++) if (!sEnemies[i].on) return i;
    for (k = 0; k < ENEMIES; k++, e++) {
        s16 d;
        if (e->kind == KING || e->kind == CHOMP || (e->kind >= BIGBOO && e->kind <= BOWSER && e->state) || e == sHolds || e->kind == LOOSE || (e->kind >= PENGUIN && from_afar(e)) || (e->kind == CHUCKYA && e->state == 5)) continue;
        d = enemy_far(e->x >> 16, e->y >> 16, e->z >> 16);
        if (d > far) { far = d; i = k; }
    }
    if (i < ENEMIES) sEnemies[i].on = 0;
    return i;
}
static void start_enemy(u8 row) {
    const struct Placed *p = &sRows[row];
    struct Enemy *e;
    u8 i;
    if (gStarCount < 12 && ((p->kind == BIGBOO && p->param > 2) || (p->kind == BOO && gLevel == 10))) return;     /* SPAWN_CASTLE_BOO_STAR_REQUIREMENT */
    if (sFoes) for (i = 0; i < ENEMIES; i++) if (sEnemies[i].on && sEnemies[i].row == row) return;
    sFoes = 1;
    i = room_for(p->kind == CHOMP || p->kind == KING || (p->kind >= BIGBOO && p->kind <= BOWSER) ? -1 : enemy_far(p->x, p->y, p->z) + 400);
    if (i == ENEMIES) return;
    e = &sEnemies[i];
    {
        e->on = 1; e->row = row; e->kind = p->kind; e->state = 0; e->size = p->param; e->wall = 0;
        e->timer = 40 + row; e->speed = 0; e->vy = 0; e->yaw = e->target = p->yaw;
        e->x = (s32) p->x << 16; e->y = (s32) p->y << 16; e->z = (s32) p->z << 16;
        e->floor = p->y; e->scale = p->kind == GOOMBA ? kScale[p->param] : 256;
        e->walk = (s16) ((s32) e->scale * 4 / 3); e->run = e->scale * 20; e->jump = (s16) ((s32) e->scale * 50 / 3);
        e->falls = p->kind == GOOMBA ? (s16) ((s32) e->scale * 8 / 3) : 640;
        if (p->kind >= SPINDRIFT && p->kind <= LAST_FOE) { foe_start(e, p); return; }
        if (p->kind == KING) { e->timer = e->run = e->walk = e->target = 0; e->size = 3; e->scale = 256; return; }
        if (p->kind == CHOMP) { e->scale = 512; e->run = 750; e->timer = 0; sPivot[0] = p->x; sPivot[1] = p->y; sPivot[2] = p->z; { u8 i; for (i = 0; i < 5; i++) sChain[i][0] = sChain[i][1] = sChain[i][2] = 0; } return; }
        if (p->kind == BOBOMB) e->walk = e->run = 0;
        e->r = mul_8(72, e->scale) + 37; e->h = mul_8(50, e->scale); e->r2 = mul_8(42, e->scale) + 37; e->h2 = mul_8(40, e->scale);
        return;
    }
}

/* a step; 0: there is a wall, or no ground. turn: 1 it looks for walls, one step in 4; 2 for the ground, one in 2 */
static int enemy_walk(struct Enemy *e, u8 turn) {
    s32 x = e->x, z = e->z;
    s16 y, h;
    if (e->speed) { x += (s32) q15(e->speed, sine(e->yaw)) * 256; z += (s32) q15(e->speed, cosine(e->yaw)) * 256; }
    if (turn & 1) {
        f32 fx, fy, fz;
        RAW(fx) = x; RAW(fy) = e->y; RAW(fz) = z;
        if (f32_find_wall_collision(&fx, &fy, &fz, 40.0f, 50.0f)) { e->x = RAW(fx); e->z = RAW(fz); return 0; }
    }
    if (turn & 2) {
        struct Surface *s;
        f32 fx, fy, fz;
        RAW(fx) = x; RAW(fy) = e->y + (60L << 16); RAW(fz) = z;
        y = e->y >> 16;
        h = WHOLE(*(f32 []) { find_floor(fx, fy, fz, &s) });
        if (!s || s->type == SURFACE_DEATH_PLANE || s->type == SURFACE_BURNING || (y - h > 120 && e->state != 9 && !(e->kind == BOBOMB && e->state == 1) && !(e->kind == SCUTTLE && (e->state == 0 || e->state == 3))) || h - y > 60) return 0; /* one that was kicked away may be high up */
        e->floor = h;
    }
    e->x = x; e->z = z; h = e->floor;
    if (e->vy || (s16) (e->y >> 16) != h) {
        e->vy -= e->falls;
        e->y += (s32) e->vy << 8;
        if ((s16) (e->y >> 16) <= h) { e->y = (s32) h << 16; e->vy = 0; }
    }
    return 1;
}

/* obj_set_knockback_action, obj_set_squished_action, obj_act_knockback, obj_act_squished, obj_die_if_health_non_positive of obj_behaviors_2.c. State 8; wall: 99 it flies away from him, 98 it is trodden flat,
   97 gone without a coin, 0 gone at once. kick: up rather than away */
static NOINLINE void foe_struck(struct Enemy *e, u8 hit, u8 kick) {
    e->state = 8; e->timer = 0; e->speed = 0;
    if (hit == 2 || hit == 3) { e->wall = 98; if (e->vy > 0) e->vy = 0; sound_on(SND_STOMPED, 230); return; }
    e->wall = 99; e->target = turn_to((s16) (e->z >> 16) - mz, (s16) (e->x >> 16) - mx);
    e->speed = kick ? 20 * 256 : 50 * 256; e->vy = kick ? 50 * 256 : 30 * 256;
}
static u8 kicks(u8 hit) { return hit == 4 || (hit == 1 && !(gMarioState->flags & MARIO_PUNCHING)); }
static NOINLINE u8 foe_dying(struct Enemy *e) { /* 1: it is over */
    s16 y = e->y >> 16;
    e->timer++;
    if (e->wall == 98) { if (y > e->floor) { e->vy -= 4 * 256; e->y += (s32) e->vy << 8; if ((s16) (e->y >> 16) < e->floor) e->y = (s32) e->floor << 16; } if (e->timer <= 16) return 0; }
    else if (e->wall == 99) {
        struct Surface *s;
        struct WallCollisionData c;
        u8 end = 0;
        e->x += (s32) q15(e->speed, sine(e->target)) << 8; e->z += (s32) q15(e->speed, cosine(e->target)) << 8;
        e->vy -= 4 * 256; e->y += (s32) e->vy << 8; y = e->y >> 16;
        c.x = e->x >> 16; c.y = y; c.z = e->z >> 16; c.offsetY = 30.0f; c.radius = 40.0f;
        if (find_wall_collisions(&c)) { e->x = RAW(c.x); e->z = RAW(c.z); end = 1; }
        else { f32 h = find_floor(c.x, y + 80, c.z, &s); if (!s || y <= WHOLE(h)) { end = 1; if (s) e->y = RAW(h); } }
        if (!end && !(e->vy > 0 ? e->timer >= 9 && e->speed < 30 * 256 : e->timer > 60 || (e->speed < 30 * 256 && e->timer >= 9))) return 0;
    }
    puff(e->x >> 16, e->y >> 16, e->z >> 16);
    if (e->wall) sound_at(e->kind != GOOMBA ? SND_DYING_ENEMY : e->size == 1 ? SND_ENEMY_DEATH_LOW : SND_GOOMBA_DIES, (s16) (e->x >> 16) - mx, (s16) (e->z >> 16) - mz);
    return 1;
}
static void foe_flat(const struct Enemy *e) { /* scale .3 and 1.7, .14 a step */
    s16 low = 256;
    if (e->state == 8 && e->wall == 98) { low = 256 - 36 * e->timer; if (low < 77) low = 77; }
    render_low = low; render_thin = 512 - low;
}
static void goomba(struct Enemy *e, u8 turn) {
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, dx = x - mx, dy = y - my, dz = z - mz, ax = mag(dx), az = mag(dz);
    s16 to, d;
    u8 hit;
    if (e->state == 8) { if (foe_dying(e)) { e->on = 0; if (e->wall != 97) { if (e->run == -1) drop(L_BLUE, e->x >> 16, e->y >> 16, e->z >> 16, 0, 0); else loot(e->x >> 16, e->y >> 16, e->z >> 16); } } return; }
    if (ax < 500 && az < 500 && mag(dy) < 400) {
        if (e->state != 1) { e->state = 1; e->vy = e->jump; turn |= 1; sound_at(SND_GOOMBA_ALERT, dx, dz); }
        if (!e->wall && (turn & 1)) e->target = turn_to(-dz, -dx);
        to = e->run;
    } else {
        e->state = 0;
        to = e->walk;
        if (!--e->timer) { e->timer = 100 + (chance() & 63); e->target = e->yaw + (chance() & 0x7FFF) - 0x4000; }
    }
    if (e->wall) e->wall--;
    if (e->state && !(sTime & 7)) sound_at(SND_GOOMBA_WALK, dx, dz);
    if (e->vy > 0) to = 0;
    if (e->speed != to) slow_to(&e->speed, to, 102);
    d = e->target - e->yaw;
    if (d) {
        s16 by = e->state ? 0x400 : 0x200;
        e->yaw += d > by ? by : d < -by ? -by : d;
    }
    if (!enemy_walk(e, turn)) { e->target = e->yaw + 0x8000; e->wall = 30; e->speed = 0; }
    if (ax > e->r || az > e->r) return;
    x = e->x >> 16; y = e->y >> 16; z = e->z >> 16;
    if (!touches(x - mx, y - my, z - mz, e->r, e->h)) return;
    hit = attack(x - mx, y, z - mz);
    if (hit && !(e->size == 1 && hit != 2 && hit != 3)) {
        if (hit == 2) {         /* bounce_off_object */
            RAW(gMarioState->pos[1]) = (s32) (y + e->h) << 16;
            gMarioState->vel[1] = 30.0f;
            sound_on(SND_BOUNCE, 220);
            gMarioState->flags &= ~MARIO_UNKNOWN_08;
        }
        foe_struck(e, hit, kicks(hit));
        if (hit == 3 && e->size == 1) e->run = -1;       /* a huge one, pounded: a blue coin */
        sGone[e->row >> 3] |= 1 << (e->row & 7);
        return;
    }
    if (touches(x - mx, y - my, z - mz, e->r2, e->h2)) {
        if (e->size == 2) { e->state = 8; e->timer = 0; e->wall = 97; sGone[e->row >> 3] |= 1 << (e->row & 7); return; }
        hurt(x, y, z, e->size == 1 ? 2 : 1);
        e->vy = e->jump;
    }
}

static s16 foe_turn(struct Enemy *e, u16 to, s16 by);
/* Bob-ombs, bobomb.inc.c. state: 0 walks about, 1 after him, 9 kicked away or thrown, 10 swells for five steps and explodes, 11 he has it, 12 in the lava. walk: its fuse, 0: not lit; run: what
   deadly ground it is over; size: 1: it stands where it is until something happens to it */
static u8 bomb_meets(const struct Enemy *e, s16 x, s16 y, s16 z, s16 r, s16 h) { /* do their boxes touch? */
    s16 dx = x - (s16) (e->x >> 16), dy = y - (s16) (e->y >> 16), dz = z - (s16) (e->z >> 16);
    r += 65;
    return mag(dx) < r && mag(dz) < r && dy <= 113 && dy >= -h && mul_32(dx, dx) + mul_32(dz, dz) < mul_32(r, r);
}
static void bomb_to(struct Enemy *e, u8 state) { e->state = state; e->timer = 0; }
static void broken(u8 row);
static NOINLINE void bomb_hits(struct Enemy *e) { /* obj_attack_collided_from_other_object: whatever it touches sets it off, and is hit by it */
    u8 i;
    struct Enemy *f;
    for (i = 0, f = sEnemies; i < ENEMIES; i++, f++) {
        s16 r, h, down = 0;
        if (!f->on || f == e || f == sHolds) continue;
        if (f->kind == BOBOMB) { if (f->state == 10 && f->timer > 5) { r = h = down = 150; } else { r = 65; h = 113; } }
        else if (f->kind == GOOMBA) { if (f->state == 8) continue; r = mul_8(72, f->scale); h = mul_8(50, f->scale); }
        else if (f->kind == CHOMP) { r = 160; h = 320; }
        else if (f->kind == KING) { if (f->state == K_GONE) continue; r = h = 100; }
        else if (f->kind == KOOPA) { r = 90; h = 60; }
        else continue;
        if (!bomb_meets(e, f->x >> 16, (s16) (f->y >> 16) - down, f->z >> 16, r, h)) continue;
        bomb_to(e, 10);
        if (f->kind == BOBOMB && f->state != 10) bomb_to(f, 10);
        if (f->kind == GOOMBA && f->size != 1) { foe_struck(f, 1, 1); sGone[f->row >> 3] |= 1 << (f->row & 7); }
        return;
    }
    for (i = 0; i < sNears; i++) { /* signs, Buddies and boxes */
        const struct Placed *p = &sRows[sNear[i]];
        if (gone(sNear[i])) continue;
        if (p->kind == CANNON) { if (p->b >= 0 && (p->a < 0 || gone(p->a)) && bomb_meets(e, p->x, p->y - 340, p->z, 150, 150)) { bomb_to(e, 10); return; } continue; }
        if (p->kind == SIGNPOST ? !bomb_meets(e, p->x, p->y, p->z, p->param == 30 ? 100 : 150, p->param == 30 ? 60 : 80) : p->kind != BOX || p->a < 0 || !bomb_meets(e, p->x, p->y, p->z, 150, 200)) continue;
        bomb_to(e, 10);
        if (p->kind == BOX) broken(sNear[i]);
        return;
    }
}
static u16 off_wall(const struct Surface *s, u16 yaw) { return 2 * (u16) atan2s(s->normal.z, s->normal.x) + 0x8000 - yaw; } /* turn_obj_away_from_surface */
static NOINLINE void bomb_steps(struct Enemy *e, u8 turn) { /* object_step: walls and steep ground turn it, it goes over edges. turn: as in enemy_walk */
    s32 x = e->x + (s32) q15(e->speed, sine(e->yaw)) * 256, z = e->z + (s32) q15(e->speed, cosine(e->yaw)) * 256;
    if (turn & 1) {
        struct WallCollisionData c;
        RAW(c.x) = x; RAW(c.y) = e->y; RAW(c.z) = z; c.offsetY = 56.0f; c.radius = 65.0f;
        if (find_wall_collisions(&c)) { e->yaw = off_wall(c.walls[0], e->yaw); x = RAW(c.x); z = RAW(c.z); }
    }
    if (turn & 2) {
        struct Surface *s;
        f32 fx, fy, fz;
        s16 h;
        RAW(fx) = x; RAW(fy) = e->y + (60L << 16); RAW(fz) = z;
        h = WHOLE(*(f32 []) { find_floor(fx, fy, fz, &s) });
        if (!s) { e->yaw += 0x8000; return; }
        if (s->normal.y < 0.5f && h > (s16) (e->y >> 16)) { e->yaw = off_wall(s, e->yaw); return; }
        e->floor = h; e->run = s->type == SURFACE_BURNING ? 1 : s->type == SURFACE_DEATH_PLANE ? 2 : 0;
    }
    e->x = x; e->z = z;
    if (e->vy || (s16) (e->y >> 16) != e->floor) {
        e->vy -= 640; if (e->vy < -75 * 256) e->vy = -75 * 256;
        e->y += (s32) e->vy << 8;
        if ((s16) (e->y >> 16) <= e->floor) { e->y = (s32) e->floor << 16; e->vy = 0; }
    }
}
static void bomb_gone(struct Enemy *e) { u8 bit = 1 << (e->row & 7), at = e->row >> 3; e->on = 0; if (sHolds == e) sHolds = 0; sGone[at] |= bit; sBack[at] |= bit; }  /* create_respawner */
static NOINLINE void bobomb(struct Enemy *e, u8 turn) {
    struct MarioState *m = gMarioState;
    const struct Placed *p = &sRows[e->row];
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, dx = x - mx, dy = y - my, dz = z - mz, t = e->timer++, r = 65, d;
    if (sHolds == e && sCarried && e->state != 11) { bomb_to(e, 11); e->speed = 0; }
    switch (e->state) {
        case 0: case 1:
            if (e->floor == -11000) turn = 3;
            if (e->state) { if ((sTime + e->row) & 1) turn |= 1; }
            else {
                if (e->size) break;
                d = my - p->y;
                if (mag(mx - p->x) < 400 && mag(mz - p->z) < 400 && mag(d) < 400 && mul_32(mx - p->x, mx - p->x) + mul_32(d, d) + mul_32(mz - p->z, mz - p->z) < 160000) { /* he is near its home */
                    d = (s16) turn_to(-dz, -dx) - (s16) e->yaw;
                    if (mag(d) < 0x2000) { bomb_to(e, 1); if (!e->walk) e->walk = 1; }
                } else foe_turn(e, turn_to(p->z - z, p->x - x), 0x140);
            }
            e->speed = e->state ? 20 * 256 : 5 * 256;
            bomb_steps(e, turn);
            if (e->state) { foe_turn(e, turn_to(mz - (s16) (e->z >> 16), mx - (s16) (e->x >> 16)), 0x800); if (t % 11 == 2) sound_at(SND_BOBOMB_WALK, dx, dz); }
            if (e->run && !e->vy && (s16) (e->y >> 16) == e->floor) { if (e->run == 2) { bomb_gone(e); return; } bomb_to(e, 12); }
            break;
        case 9:
            bomb_steps(e, 3);
            if (!e->vy && (s16) (e->y >> 16) == e->floor) bomb_to(e, 10);
            break;
        case 10:
            if (t < 5) { r = 65 + 13 * t; break; }
            if (t == 5) {
                u8 bit = 1 << (e->row & 7), at = e->row >> 3;
                sound_at(SND_EXPLOSION, dx, dz); gShake = 12;
                if (sHolds == e) sHolds = 0;
                if (!(sGave[at] & bit)) { u16 a = chance(); sGave[at] |= bit; d = chance() & 15; drop(L_COIN, x, y, z, q15(d, sine(a)), q15(d, cosine(a))); }
            }
            if (t < 14) { if (touches(dx, dy - 150, dz, 187, 150)) hurt(x, y, z, 2); return; }
            death_smoke(x, y, z); bomb_gone(e);
            return;
        case 11:
            if (sCarried == 2 && m->heldObj) { e->x = (s32) (mx + q15(100, sine(m->faceAngle[1]))) << 16; e->z = (s32) (mz + q15(100, cosine(m->faceAngle[1]))) << 16; e->y = (s32) (my + 60) << 16; e->yaw = m->faceAngle[1]; if (!e->walk) e->walk = 1; }
            else if (m->action != ACT_PICKING_UP && m->action != ACT_DIVE && m->action != ACT_DIVE_SLIDE && m->action != ACT_DIVE_PICKING_UP) { sHolds = 0; sCarried = 0; bomb_to(e, 0); }
            break;
        case 12:
            if (t > 30) { bomb_gone(e); return; }
            e->y -= 10L << 16;
            if (!(t & 7)) { sound_at(SND_BULLY_DIES, dx, dz); death_smoke(x, y, z); }
            return;
    }
    if (e->walk) {
        sound_at(SND_FUSE, dx, dz);
        if (e->walk++ > 150 && e->state != 10) {
            if (e->state == 11) { if (sCarried == 2) { mario_drop_held_object(m); set_mario_action(m, ACT_IDLE, 0); } sHolds = 0; sCarried = 0; }
            bomb_to(e, 10); return;
        }
    }
    if (e->state == 11) return;
    x = e->x >> 16; y = e->y >> 16; z = e->z >> 16; dx = x - mx; dy = y - my; dz = z - mz;
    if (!(m->action & ACT_FLAG_INTANGIBLE) && touches(dx, dy, dz, r + 37, 113) && struck(dx, y, dz) == 1 && (m->flags & (MARIO_KICKING | MARIO_TRIPPING))) {
        if (sHolds == e) sHolds = 0;
        sound_on(SND_HIT, 220); recoil();
        bomb_to(e, 9); e->yaw = m->faceAngle[1]; e->speed = 25 * 256; e->vy = 30 * 256; e->y += 0x10000;
        return;
    }
    if (e->state != 10) { if (e->state == 9 || ((sTime + e->row) & 1)) bomb_hits(e); to_hold(e, r, 113); }
    else if (touches(dx, dy, dz, r + 37, 113)) shoved(x, z, r + 32);
}

/* The chain chomp. state: 0 turns to him and hops, 1 leaps at him, 2 its chain holds it; and free: 3 waits, 4 jumps about, 5 to the gate,
   6 through it, 7 away. speed: 16 is 1; run: how long its chain is */

static __attribute__((noinline)) void chomp_gone(struct Enemy *e) { open_gate(sRows[e->row].b); show(e->row, 0); e->on = 0; }

static __attribute__((noinline)) void no_longer(s16 *v, s16 most) {
    u16 far;
    u8 k;
    if (mag(v[0]) + mag(v[1]) + mag(v[2]) <= most) return;
    far = root(mul_32(v[0], v[0]) + mul_32(v[1], v[1]) + mul_32(v[2], v[2]));
    if (far > (u16) most) for (k = 0; k < 3; k++) v[k] = mul_32(v[k], most) / (s16) far;
}
/* chain_chomp_update_chain_segments: each link falls, is pulled by the one before it, and the pivot holds it */
static __attribute__((noinline)) void chain_hangs(struct Enemy *e) {
    s16 fall = e->vy < 0 ? e->vy >> 8 : -20, one = e->run / 5, v[3];
    u8 i, k;
    sChain[0][0] = (s16) (e->x >> 16) - sPivot[0]; sChain[0][1] = (s16) (e->y >> 16) - sPivot[1]; sChain[0][2] = (s16) (e->z >> 16) - sPivot[2];
    for (i = 1; i < 5; i++) {
        s16 *s = sChain[i], *was = sChain[i - 1];
        s[1] += fall; if (s[1] < 0) s[1] = 0;
        for (k = 0; k < 3; k++) v[k] = s[k] - was[k];
        no_longer(v, one);
        for (k = 0; k < 3; k++) v[k] += was[k];
        no_longer(v, one * (5 - i));
        for (k = 0; k < 3; k++) s[k] = v[k];
    }
}
/* bhv_wooden_post_update: at each pound 45, then 20 more, 190 at most. sPounding: 0 no, 1 to 3 how far it is, 3 until he is done */
static __attribute__((noinline)) void post_driven(u8 row) {
    const struct Surface *under = gMarioState->floor;
    u8 pounds = gMarioState->action == ACT_GROUND_POUND_LAND && under && OWNER(under) && ((struct Moving *) OWNER(under))->row == row, i;
    if (!sPounding) { if (pounds && sPounds < 3) { sound_on(SND_POUND_POST, 230); sPounds++; sPounding = 1; } return; }
    if (sPounding == 3) { if (!pounds) sPounding = 0; return; }
    sPounding++;
    for (i = 0; i < MOVING; i++) if (sMoving[i].on && sMoving[i].row == row) { sMoving[i].y = sRows[row].y - (sPounding == 2 ? 65 * sPounds - 20 : SUNK); sMoving[i].moved = 1; }
}

static __attribute__((noinline)) void chomp(struct Enemy *e) {
    const struct Placed *p = &sRows[e->row];
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, d[3], turn;
    u16 to = turn_to(mz - z, mx - x);
    u8 down, k;
    post_driven(p->a);
    if (e->state < 3 && sPounds == 3 && (!sPounding || sPounding == 3)) { e->state = 3; e->timer = 0; e->speed = 0; }
    if (sTime & 1 || e->state > 4) {
        struct Surface *s;
        f32 h;
        gLevelOnly = 1; h = find_floor(x, y + 100, z, &s); gLevelOnly = 0;
        if (s) e->floor = WHOLE(h);
    }
    down = y <= e->floor && e->vy <= 0;
    turn = to - e->yaw;
    switch (e->state) {
        case 0:
            slow_to(&e->run, 750, 20);
            if (!down) { e->timer = 0; e->yaw += turn > 400 ? 400 : turn < -400 ? -400 : turn; break; }
            e->yaw += turn > 0x400 ? 0x400 : turn < -0x400 ? -0x400 : turn;
            if (turn >= 0x800 || turn <= -0x800) { e->speed = 10 * 16; e->vy = 20 * 256; sound_at(SND_CHOMP1, x - mx, z - mz); break; }
            e->speed = 0;
            if (++e->timer > 40) { e->state = 1; e->run = 900; e->speed = 140 * 16; e->vy = 20 * 256; sound_at(SND_CHOMP2, x - mx, z - mz); }
            break;
        case 1: break;
        case 2:
            turn = turn_to(sPivot[2] - z, sPivot[0] - x) - e->yaw;
            e->yaw += turn > 0x1000 ? 0x1000 : turn < -0x1000 ? -0x1000 : turn;
            if (!--e->timer) e->state = 0;
            break;
        case 3:
            e->yaw += turn > 800 ? 800 : turn < -800 ? -800 : turn;
            if (down && ++e->timer > 60) { e->state = 4; e->timer = 0; }
            break;
        case 4:
            if (!down) break;
            e->vy = 50 * 256;
            sound_at(SND_CHOMP1, x - mx, z - mz);
            if (++e->timer <= 4) { e->yaw = to + (chance() & 1 ? 0x2000 : 0xE000); e->speed = 30 * 16; break; }
            to = p->b; p = &sRows[to];
            d[0] = p->x - x; d[2] = p->z - z;
            e->yaw = turn_to(d[2], d[0]); e->speed = root(mul_32(d[0], d[0]) + mul_32(d[2], d[2])) * 2; e->state = 5; e->timer = 0;
            break;
        case 5:
            p = &sRows[p->b];
            if (++e->timer > 24 || (mag(p->x - x) < 250 && mag(p->z - z) < 250)) {
                open_gate(sRows[e->row].b);
                e->yaw += 0x8000; e->speed = 12 * 16; e->state = 6;
            }
            break;
        case 6:
            if (!down) break;
            d[0] = 3288 - x; d[2] = -1770 - z;
            e->yaw = turn_to(d[2], d[0]); e->speed = root(mul_32(d[0], d[0]) + mul_32(d[2], d[2])) / 3; e->vy = 120 * 256; e->state = 7;
            break;
        default: if (down) { chomp_gone(e); return; }
    }
    if (e->speed) { e->x += (s32) q15(e->speed, sine(e->yaw)) << 12; e->z += (s32) q15(e->speed, cosine(e->yaw)) << 12; }
    if (e->state != 1 && e->state != 2) { if (e->vy > -75 * 256) e->vy -= 4 * 256; }
    e->y += (s32) e->vy << 8;
    if ((s16) (e->y >> 16) < e->floor) { e->y = (s32) e->floor << 16; e->vy = 0; }
    x = e->x >> 16; y = e->y >> 16; z = e->z >> 16;
    d[0] = x - sPivot[0]; d[1] = y - sPivot[1]; d[2] = z - sPivot[2];
    if (mag(d[0]) > 400 || mag(d[1]) > 400 || mag(d[2]) > 400) { /* else the chain is long enough */
        u32 q = mul_32(d[0], d[0]) + mul_32(d[1], d[1]) + mul_32(d[2], d[2]);
        if (q > (u32) mul_32(e->run, e->run)) {
            u16 far = root(q);
            for (k = 0; k < 3; k++) d[k] = mul_32(d[k], e->run) / (s16) far;
            if (e->state > 3) { sPivot[0] = x - d[0]; sPivot[1] = y - d[1]; sPivot[2] = z - d[2]; }
            else {
                x = sPivot[0] + d[0]; y = sPivot[1] + d[1]; z = sPivot[2] + d[2];
                e->x = (s32) x << 16; e->y = (s32) y << 16; e->z = (s32) z << 16;
                if (e->state == 1) { e->state = 2; e->timer = 38; e->speed = e->vy = 0; }
            }
        }
    }
    chain_hangs(e);
    if (e->state < 3 && touches(x - mx, y - my, z - mz, 197, 320)) hurt(x, y, z, 3);
}

static void let_go(s16 fore, s16 up) { /* what Mario held flies off */
    struct Enemy *e = sHolds;
    if (!e) return;
    where();
    if (e->kind == BOWSER) { sHolds = 0; sCarried = 0; bowser_flies(e); return; }
    e->yaw = gMarioState->faceAngle[1];
    e->x = (s32) (mx + q15(80, sine(e->yaw))) << 16; e->z = (s32) (mz + q15(80, cosine(e->yaw))) << 16; e->y = (s32) (my + 100) << 16;
    sHolds = 0; sCarried = 0;
    if (e->kind == BOBOMB) { e->state = fore == 25 ? 9 : 0; e->timer = 0; e->speed = fore == 25 ? 25 * 256 : 0; e->vy = fore == 25 ? 20 * 256 : 0; if (fore != 25) e->y = (s32) my << 16; e->floor = -11000; return; }    /* its fuse burns on; the floor is looked for */
    e->speed = fore << 8; e->vy = up << 8; e->state = K_THROWN; e->wall = 0; e->timer = 0;
}

static void king_to(struct Enemy *e, u8 state) { e->state = state; e->wall = 0; e->timer = 0; e->speed = 0; }

static void king_left(struct Enemy *e) { if (sBoss) { sBoss = 0; song(0); } if (sHolds == e) { sHolds = 0; sCarried = 0; gMarioState->heldObj = 0; } }

static s16 king_turn(struct Enemy *e, u16 to, s16 by) { s16 d = to - e->yaw; e->yaw += d > by ? by : d < -by ? -by : d; return to == e->yaw; }

static __attribute__((noinline)) void king(struct Enemy *e) {
    const struct Placed *p = &sRows[e->row];
    struct MarioState *m = gMarioState;
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, dx = x - mx, dy = y - my, dz = z - mz, d;
    u16 to = turn_to(-dz, -dx), t = e->timer++;
    u8 near = mag(dx) < 500 && mag(dz) < 500 && mag(dy) < 200 && !(m->action & ACT_FLAG_AIR), landed = 0;
    if (sBoss > 1 && !--sBoss) song(0);
    if (e->state == K_GONE) { if (t > 70) { e->on = 0; sBeaten = 1; sBoss = 0; song(0); } return; }
    if (e->state == K_HELD) {           /* he bends down for him, or carries him */
        if (sCarried == 2 && m->heldObj) { e->x = (s32) mx << 16; e->z = (s32) mz << 16; e->y = (s32) (my + 110) << 16; e->yaw = m->faceAngle[1] + 0x4000; return; }
        if (m->action != ACT_PICKING_UP) { sHolds = 0; sCarried = 0; king_to(e, K_WALKS); }
        return;
    }
    if (sTime & 1 || e->state == K_THROWN || e->state == K_HOME) {
        struct Surface *s;
        f32 h;
        gLevelOnly = 1; h = find_floor(x, y + 100, z, &s); gLevelOnly = 0;
        if (s) e->floor = WHOLE(h);
    }
    switch (e->state) {
        case K_WAITS:
            e->size = 3;
            if (!near) { e->timer = 0; break; }
            king_turn(e, to, 0x400);
            if (!say(17)) break;
            king_to(e, K_WALKS); sBoss = 1; song(SONG_BOSS);
            break;
        case K_STANDS:
            king_turn(e, to, 0x200);
            if (mag(dx) < 2500 && mag(dz) < 2500) king_to(e, K_WALKS);
            break;
        case K_WALKS:
            if (y < p->y - 100) { king_to(e, K_HOME); break; }
            if (e->run) { e->run--; e->speed = 0; }
            else { e->speed = 3 * 256; king_turn(e, to, 0x100); if (!(e->timer & 15)) sound_at(SND_KING_STEP, dx, dz); }
            break;
        case K_HAS_HIM:
            if (e->wall == 0) { /* lifts him */
                if (!t) { e->walk = 0; sound_on(SND_KING_GRAB, 230); }
                if (t >= 23) { e->wall = 1; e->timer = 0; }
            } else if (e->wall == 1) {
                if (m->controller->stickMag < 30.0f) e->target = 0;
                else if (!e->target && m->controller->stickMag > 40.0f) { e->target = 1; e->walk++; }
                if (m->input & INPUT_A_PRESSED) e->walk++;
                if (e->walk > 10) { /* he got away */
                    m->marioObj->oInteractStatus |= INT_STATUS_MARIO_UNK2 | INT_STATUS_MARIO_UNK6;
                    m->forwardVel = 10.0f; m->vel[1] = 10.0f;
                    king_to(e, K_WALKS); e->run = 35;
                    break;
                }
                e->speed = 3 * 256;
                if (!(e->timer & 15)) sound_at(SND_KING_STEP, 0, 0);
                if (t > 20 && king_turn(e, 0, 0x400)) { e->wall = 2; e->timer = 0; e->speed = 0; }
            } else {
                if (t == 8) { /* and throws him */
                    m->marioObj->oInteractStatus |= INT_STATUS_MARIO_UNK2 | INT_STATUS_MARIO_UNK6;
                    m->forwardVel = 50.0f; m->vel[1] = 50.0f;
                    sound_on(SND_KING_THROW, 230);
                }
                if (t >= 25) king_to(e, K_STANDS);
                if (t >= 8) break;
            }
            break;
        case K_THROWN:
            if (e->vy <= 0 && y <= e->floor) landed = 1;
            if (e->wall) { if (t >= 38 && (far_away(dx, dz) || say(128))) king_to(e, K_HOME); break; }
            if (!landed) break;
            sound_at(SND_KING_HIT, dx, dz); puffs(x, y, z, 100);
            if (y > p->y - 100) king_to(e, --e->size ? K_LIES : K_DIES);
            else { e->wall = 1; e->timer = 0; e->speed = 0; e->target = 0; } /* off the hill: that does not count */
            break;
        case K_HOME:
            if (e->wall == 0) {
                if (!t) sound_at(SND_KING_JUMP, dx, dz);
                dx = p->x - x; dz = p->z - z;
                e->yaw = turn_to(dz, dx);
                e->vy = 100 * 256;
                if (y >= p->y) { e->speed = (s16) (root(mul_32(dx, dx) + mul_32(dz, dz)) << 5) / 49 << 3; e->wall = 1; }
            } else if (e->wall == 1) {
                if (e->vy < 0 && y < p->y) {
                    e->x = (s32) p->x << 16; e->y = (s32) p->y << 16; e->z = (s32) p->z << 16;
                    e->vy = e->speed = 0; e->floor = p->y; e->wall = 2;
                    sound_at(SND_KING_HIT, dx, dz);
                }
            } else if (near) king_to(e, K_WALKS);
            break;
        case K_LIES:
            if (t < 32) { if (touches(dx, dy, dz, 137, 100)) hurt(x, y, z, 1); }
            else if (t > 58 && king_turn(e, to, 0x800)) king_to(e, K_WALKS);
            break;
        case K_DIES:
            if (t < 40 || !say(116)) break;
            breaks(e->x >> 16, e->y >> 16, e->z >> 16);
            sound_on(SND_KING_GONE, 240);
            king_to(e, K_GONE); puffs(e->x >> 16, e->y >> 16, e->z >> 16, 200);
            show(p->a, 1); sound_on(SND_STAR_APPEARS, 255); jingle(SND_JINGLE_APPEARS);
            return;
    }
    if (e->state > K_STANDS && e->state != K_THROWN && e->state != K_HOME && dy > 1200) { king_to(e, K_WAITS); king_left(e); } /* Mario fell off */
    if (e->speed) { e->x += (s32) q15(e->speed, sine(e->yaw)) << 8; e->z += (s32) q15(e->speed, cosine(e->yaw)) << 8; }
    if (e->vy > -75 * 256) e->vy -= 4 * 256;
    e->y += (s32) e->vy << 8;
    if ((s16) (e->y >> 16) < e->floor && !(e->state == K_HOME && e->wall == 1)) { e->y = (s32) e->floor << 16; e->vy = 0; }
    x = e->x >> 16; y = e->y >> 16; z = e->z >> 16; dx = x - mx; dy = y - my; dz = z - mz;
    if (e->state == K_HAS_HIM && (e->wall < 2 || e->timer < 9)) { /* in his hands */
        mx = x + q15(150, sine(e->yaw)); mz = z + q15(150, cosine(e->yaw)); my = y + K_HIGH + (e->wall ? 100 : e->timer * 4);
        RAW(m->marioObj->header.gfx.pos[0]) = RAW(m->pos[0]) = (s32) mx << 16;
        RAW(m->marioObj->header.gfx.pos[1]) = RAW(m->pos[1]) = (s32) my << 16;
        RAW(m->marioObj->header.gfx.pos[2]) = RAW(m->pos[2]) = (s32) mz << 16;
        sUsed.oMoveAngleYaw = e->yaw;
        m->faceAngle[1] = e->yaw;
        return;
    }
    if (!sCarried) sHolds = 0;
    if (e->state != K_WALKS || !touches(dx, dy, dz, 137, 100)) return;
    d = to - e->yaw;
    if (d >= -0x2AAA && d <= 0x2AAA) {  /* he sees him */
        if (sCarried || m->invincTimer || (m->action & (ACT_FLAG_AIR | ACT_FLAG_INVULNERABLE | ACT_FLAG_ATTACKING | ACT_FLAG_INTANGIBLE))) return;
        use(e->row, x, y, z, e->yaw);
        m->interactObj = m->usedObj = &sUsed;
        m->faceAngle[1] = e->yaw;
        sound_on(SND_OOOF, 230);
        king_to(e, K_HAS_HIM);
        set_mario_action(m, ACT_GRABBED, 0);
        return;
    }
    if (sCarried) { e->state = K_HELD; e->speed = 0; return; }
    sHolds = e;                         /* from behind Mario can take him */
    if (!grabs()) shoved(x, z, 132);    /* and does not walk through him */
}

static void boss_song(void);
static void leaves_star(const struct Placed *p);
#define IS_FOE(k) ((k) == GOOMBA || (k) == BOBOMB || (k) == CHOMP || (k) == KING || ((k) >= SPINDRIFT && (k) <= LAST_FOE))
static s16 dist3(s16 dx, s16 dy, s16 dz);
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
#include "moves.inc"
#ifndef ON_PC
#pragma clang attribute pop
#endif
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
#include "bosses.inc"
#ifndef ON_PC
#pragma clang attribute pop
#endif
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
#include "ending.inc"
#include "paint.inc"
#ifndef ON_PC
#pragma clang attribute pop
#endif
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
#include "foes.inc"
#ifndef ON_PC
#pragma clang attribute pop
#endif

static NOINLINE void enemies(void) {
    struct Enemy *e;
    u8 i;
    if (!sFoes) return;
    sFoes = 0;
    for (i = 0, e = sEnemies; i < ENEMIES; i++, e++) {
        if (!e->on) continue;
        sFoes = 1; sAtX = e->x >> 16; sAtY = e->y >> 16; sAtZ = e->z >> 16;
        if (e->kind == BOWSER || (e->kind >= PENGUIN && (from_afar(e) || (sHolds == e && sCarried)))) { foe(e, 0); continue; }      /* thrown, he flies far */
        if (mag((s16) (e->x >> 16) - mx) > 3000 || mag((s16) (e->z >> 16) - mz) > 3000 || mag((s16) (e->y >> 16) - my) > 3000) { if (e->kind == CHOMP && e->state > 3) chomp_gone(e); if (e->kind == KING) king_left(e); if (sHolds == e) sHolds = 0; e->on = 0; continue; }
{
            s16 ax = mag((s16) (e->x >> 16) - mx), az = mag((s16) (e->z >> 16) - mz);
            u8 turn;
            if (e->kind == CHOMP) { if ((ax < 1500 && az < 1500) || e->state > 3) chomp(e); continue; }
            if (e->kind == KING) { king(e); continue; }
            if ((ax > 1500 || az > 1500) && ((e->kind != BUBBA && !(e->kind == BOBOMB && (e->walk || e->state)) && e->kind != EYEROK && e->kind != SUSHI && e->kind != KLEPTO && e->kind != MANTA && e->kind != SCHOOL && e->kind != WHIRL) || ax > 2900 || az > 2900)) continue;       /* it waits for him */
            if (e->kind >= SPINDRIFT) { foe(e, ((sTime & 3) == (i & 3)) | ((sTime + 2 & 3) == (i & 3) ? 2 : 0)); continue; }
            turn = e->state ? ((sTime & 3) == (i & 3)) | ((sTime + 2 & 3) == (i & 3) ? 2 : 0) : ((sTime & 7) == ((2 * i | i >> 2) & 7)) | ((sTime & 3) == (i & 3) ? 2 : 0); /* they are slow */
            if (e->kind == GOOMBA) goomba(e, turn); else bobomb(e, turn);
        }
    }
}

/* ---------- each step ---------- */
/* Buddies and Toads near him are not the lists' pictures, but turned: bobomb_buddy_act_idle */
static void folk_mark(u8 i, int on) { u16 l[2]; l[0] = 1; l[1] = ((const u16 *) (sBase + sThings->at_mark_of))[sFolk.row[i] - 1]; if (l[1] != 0xFFFF) render_rooms(l, on, 1); }
static void folk_found(u8 row, const struct Placed *p) {
    u8 i, free = FOLK;
    if (render_hidden(((const u16 *) (sBase + sThings->at_mark_of))[row])) return;    /* in another room */
    for (i = 0; i < FOLK; i++) if (sFolk.row[i] == row + 1) return; else if (!sFolk.row[i]) free = i;
    if (free == FOLK) return;
    sFolk.row[free] = row + 1; sFolk.yaw[free] = p->yaw; folk_mark(free, 0);
}
static u8 folk_turns(u8 i, s16 by) { /* 1: he looks at him */
    const struct Placed *p = &sRows[sFolk.row[i] - 1];
    u16 to = turn_to(mz - p->z, mx - p->x);
    s16 d = to - sFolk.yaw[i];
    sFolk.yaw[i] += d > by ? by : d < -by ? -by : d;
    return to == sFolk.yaw[i];
}
static void folk_step(void) {
    u8 i;
    for (i = 0; i < FOLK; i++) if (sFolk.row[i]) {
        const struct Placed *p = &sRows[sFolk.row[i] - 1];
        s16 dx = mag(p->x - mx), dz = mag(p->z - mz);
        if (dx > 1300 || dz > 1300 || (sThings->rooms && (render_hidden(((const u16 *) (sBase + sThings->at_mark_of))[sFolk.row[i] - 1])))) { folk_mark(i, 1); sFolk.row[i] = 0; }
        else if (p->kind == SIGNPOST && within(dx, p->y - my, dz, 1000)) folk_turns(i, 0x140);
    }
}
static u8 blinks(u8 row) { u16 t = sTime + row * 53; u8 at = (u8) t & 127, from = (u8) ((t >> 7) * 29 + row * 7) % 110; at -= from; return at < 5 || (u8) (at - 10) < 5; }     /* curr_obj_random_blink: twice, now and then */
static void found(u8 row, const struct Placed *p) { /* it is within 3000 units, across */
    s16 d, e, limit;
    u8 k = p->kind;
    if (k == PLATFORM && mag(p->y - my) > 3000 && p->move != HULL) return;     /* most of a tower: the same as below, but at once */
    d = mag(p->x - mx); e = mag(p->z - mz);
    if (gone(row)) return;
    if (e > d) d = e;
    limit = k == PLATFORM || IS_FOE(k) ? 2500 : k == SOLID && p->param ? 1000 : k == CANNON && p->a == -2 ? 2500 : 900;       /* gates are wide */
    if (k == SOLID || (k == PLATFORM && p->move == HULL)) limit += p->a;                              /* and some much more */
    if (k == WARP) limit += p->b;
    if (k == NOISE) { if (d < 2900) noise_near(row, p, d); return; }
    if (k == WATERS || (k == SOLID && p->mesh == 255)) return;
    if (k == PLATFORM && p->move != STILL) limit += 500;        /* they go about */
    if (k == PLATFORM && p->move == CANNONS) return;            /* talk.inc starts them */
    if (k == PLATFORM && (p->move == TUMBLE || p->move == DONUT) && p->param) limit = 700;
    if (k == MANTA || k == JETRING || k == BOULDER) limit = 3000;       /* and then go on wherever he is: from_afar */
    if (d > limit) return;
    e = mag(p->y - my);
    if (e > limit && k != POLE && k != JETRING) return;
    if (k == KING && sBeaten) return;
    if (IS_FOE(k)) { start_enemy(row); return; }
    if (k == TOAD || (k == SIGNPOST && p->param == 30)) folk_found(row, p);
    if (k == PLATFORM || ((k == SOLID || k == DOOR || k == WARPDOOR || k == STARDOOR || k == SWITCH || k == BOX || k == XBOX || k == PURPLE || k == CAPSWITCH || (k == SIGNPOST && p->mesh != 255)) && d < (k == SOLID ? (p->param ? 1000 : 500) + p->a : 500))) start_moving(row, d > e ? d : e);
    if (k == PLATFORM || k == SOLID) return;
    for (k = 0; k < sNears; k++) if (sNear[k] == row) return;
    if (sNears == NEAR_MAX) { /* the farthest one gives its place to a nearer */
        u8 far = 0;
        s16 most = -1;
        for (k = 0; k < NEAR_MAX; k++) {
            const struct Placed *q = &sRows[sNear[k]];
            s16 a = mag(q->x - mx), b = mag(q->z - mz);
            if (b > a) a = b;
            if (a > most) { most = a; far = k; }
        }
        if (most <= d) return;
        sNears--;
        sNear[far] = sNear[sNears]; gThings.x0[far] = gThings.x0[sNears]; gThings.z0[far] = gThings.z0[sNears]; gThings.r2[far] = gThings.r2[sNears];
    }
    if (sNears < NEAR_MAX) { sNear[sNears] = row; e = p->kind == WARP ? p->b + 37 : p->kind == TRIGGER && p->param > 1 ? 537 : p->kind == BOX || p->kind == SIGNPOST ? 187 : p->kind == CANNON ? (p->a == -2 ? 2600 : 500) : 137; if (p->kind == SIGNPOST && p->param == 30) e = 500; gThings.x0[sNears] = p->x - e; gThings.z0[sNears] = p->z - e; gThings.r2[sNears++] = 2 * e; }
}
static void look_around(void) {
    { /* eight rows a step: a Bob-omb that went off comes back when he is far from its place */
        u8 at = (u8) sTime & 31;
        if (sBack[at]) {
            u8 k;
            for (k = 0; k < 8; k++) if (sBack[at] >> k & 1) {
                const struct Placed *q = &sRows[at << 3 | k];
                if (mag(q->x - mx) > 3000 || mag(q->z - mz) > 3000 || mag(q->y - my) > 3000) { sBack[at] &= ~(1 << k); sGone[at] &= ~(1 << k); }
            }
        }
    }
    const struct Placed *p = sRows + sLook;
    s16 x = 3000 - mx, z = 3000 - mz;
    u16 n = sCount ? sSome : 0;
    if (gMarioState->forwardVel > 40.0f || gMarioState->vel[1] < -45.0f) n <<= 1;    /* they are found from 900 units on: 20 steps of 45 */
#ifndef ON_PC
    if (!n) return;
    for (;;) {
        u16 row;
        SEEK->x = x; SEEK->z = z; SEEK->left = n; SEEK->at = sLook; ROWS->count = sCount; ROWS->rows = (u16) (u32) sRows; ROWS->bank = (u32) sRows >> 16;
        row = row_next();
        n = SEEK->left; sLook = SEEK->at;
        if (row == 0xFFFF) break;
        found(row, sRows + row);
    }
#else
    for (; n; n--) {
        if (++sLook >= sCount) { sLook = 0; p = sRows; } else p++;
        if ((u16) (p->x + x) <= 6000 && (u16) (p->z + z) <= 6000 || p->kind == WARP) found(sLook, p);
    }
#endif
}

void objects_arrive(void) { /* What he arrives at is found at once: a door would be in the picture until then, and a place that takes him elsewhere (sJustTeleported) would take him back */
    u16 i;
    where(); sJustWarped = 1;
    for (i = 0; i < sCount; i++) { u8 k = sRows[i].kind; if (k == DOOR || k == WARPDOOR || k == STARDOOR || k == FADE || k == WARP) found(i, &sRows[i]); }
}

static NOINLINE void near(void) {
    u8 warped = 0;
    u16 j;
    if (sNears) { /* one of them a step: is it still near? */
        const struct Placed *p;
        u16 r;
        if (sNearLook >= sNears) sNearLook = 0;
        p = &sRows[sNear[sNearLook]];
        r = (gThings.r2[sNearLook] >> 1) + 963;
        if (gone(sNear[sNearLook]) || (u16) (p->x - mx + r) > (u16) (r << 1) || (u16) (p->z - mz + r) > (u16) (r << 1)) {
            sNears--;
            sNear[sNearLook] = sNear[sNears]; gThings.x0[sNearLook] = gThings.x0[sNears]; gThings.z0[sNearLook] = gThings.z0[sNears]; gThings.r2[sNearLook] = gThings.r2[sNears];
        } else sNearLook++;
    }
    for (j = 0;; j++) {
        u8 row, k;
        const struct Placed *p;
        s16 dx, dy, dz, ax, az;
#ifndef ON_PC
        SEEK->x = mx; SEEK->z = mz; SEEK->left = sNears; SEEK->at = j;
        j = thing_next();
        if (j == 0xFFFF) break;
#else
        while (j < sNears && !((u16) (mx - gThings.x0[j]) < gThings.r2[j] && (u16) (mz - gThings.z0[j]) < gThings.r2[j])) j++;
        if (j >= sNears) break;
#endif
        row = sNear[j];
        if (gone(row)) continue;
        p = &sRows[row];
        dx = p->x - mx; dy = p->y - my; dz = p->z - mz; ax = mag(dx); az = mag(dz);
        k = p->kind;
        if (k == WARP) {
            if (touches(dx, dy, dz, p->b + 37, 50)) { warped = 1; if (!sJustWarped && !gGoing && gMarioState->action != ACT_SPECIAL_EXIT_AIRBORNE) { go(p->a, 0); set_mario_action(gMarioState, ACT_DISAPPEARED, 0); sound_on(gWarp.how == 1 ? SND_PIPE_IN : SND_HOLE, 230); } }
            continue;
        }
        if (k != BOX && k != SIGNPOST && k != CANNON && (ax > 137 || az > 137) && (k != TRIGGER || p->param < 2)) continue;
        switch (k) {
            case COIN: if (touches(dx, dy, dz, 137, 64)) { show(row, 0); coins(1); coin_sparkles(p->x, p->y, p->z); sound_on(SND_COIN, 220); } break;
            case BLUE: if (touches(dx, dy, dz, 137, 64)) { show(row, 0); coins(5); coin_sparkles(p->x, p->y, p->z); sound_on(SND_COIN, 220); } break;
            case RED: if (touches(dx, dy, dz, 137, 64)) { show(row, 0); coins(2); sound_on(SND_RED_COIN_, 200); sound_on(SND_RED_COIN + (gReds & 7), 220); if (++gReds == 8) appear(REDSTAR); else number(gReds, p->x, p->y, p->z); } break;
            case STAR: case REDSTAR: case SECRETSTAR: case BOSSSTAR: if (touches(dx, dy, dz, 117, 50)) star(row); break;
            case SECRET: if (touches(dx, dy, dz, 137, 100)) { show(row, 0); sound_on(SND_COLLECT_SECRET + sSecrets, 220); if (++sSecrets == 5) appear(SECRETSTAR); else number(sSecrets, p->x, p->y, p->z); } break;
            case TREE: if (touches(dx, dy, dz, 117, 500)) pole(row, p); if (dy < 10 && dy > -530 && !(gMarioState->action & MARIO_PUNCHING)) away_from(p->x, p->z, 70); break;
            case POLE: if (touches(dx, dy, dz, 117, p->param * 10)) pole(row, p); if (p->param != 210 && dy < 10 && dy > -30 - p->param * 10 && !(gMarioState->action & MARIO_PUNCHING)) away_from(p->x, p->z, 70); break;
            case DOOR: case WARPDOOR: case STARDOOR: if (touches(dx, dy, dz, 117, 100)) door(row); break;
            case FADE: if (touches(dx, dy, dz, 122, 50)) { warped = 1; if (!sJustWarped && !gGoing && gMarioState->action & ACT_FLAG_IDLE) { go(p->a, 0); gWarp.wipe = WIPE_TELE; TELEPORTS } } break;
            case CANNON: cannon(row, p, dx, dy, dz); break;
            case SIGNPOST: case TOAD: talker(row, p, dx, dy, dz); break;
            case BOX: case XBOX: {
                u8 hit = 0;
                if (k == BOX && p->a < 0) break;
                const struct Surface *f = gMarioState->floor;
                if (gMarioState->action == ACT_GROUND_POUND_LAND && f && OWNER(f) && ((struct Moving *) OWNER(f))->row == row) hit = 3;
                else if (k == BOX ? touches(dx, dy, dz, 187, 200) : touches(dx, dy - 5, dz, 77, 30)) hit = attack(dx, p->y, dz);
                if (!hit || hit == 2) break;
                if (hit == 5) gMarioState->vel[1] = 0.0f;
                broken(row);
                break;
            }
            case SHELL: /* under water */
                if (gMarioState->action != ACT_WATER_PUNCH || gMarioState->heldObj || !touches(dx, dy, dz, 137, 100)) break;
                show(row, 0); use(255, p->x, p->y, p->z, 0);
                sUsed.behavior = bhvKoopaShellUnderwater; gMarioState->heldObj = gMarioState->usedObj = &sUsed;
                song(SONG_POWERUP);
                set_mario_action(gMarioState, ACT_WATER_SHELL_SWIMMING, 0);
                break;
            case FLAME: if (touches(dx, dy, dz, 87, 60)) burn(); break;
            case CHEST: chest(row, p, dx, dy, dz); break;
            case CLAM: clam(row, p, dx, dy, dz); break;
            case DIAMOND: if (touches(dx, dy, dz, 107, 30)) diamond(p); break;
            case MINE: if (touches(dx, dy, dz, 137, 200)) { show(row, 0); blast(p->x, p->y, p->z); sound_on(SND_EXPLOSION, 255); hurt(p->x, p->y, p->z, 2); } break;
            case ONEUP: if (touches(dx, dy, dz, 67, 30)) { show(row, 0); one_up(); } break;
            case TRIGGER:
                if (p->param == 2 ? touches(dx, dy, dz, 200, 200) : p->param == 3 ? touches(dx, dy, dz, 537, 500) : touches(dx, dy, dz, 137, 100)) {
                    u16 i, n = 0;
                    show(row, 0);
                    if (p->param == 2) { jingle(SND_JINGLE_PUZZLE); break; }
                    if (p->param == 3) { show(p->a, 1); sound_on(SND_STAR_APPEARS, 230); jingle(SND_JINGLE_APPEARS); break; }     /* the end of the slide */
                    if (p->param) { sPlaces++; if (sPlaces == 4) jingle(SND_JINGLE_PUZZLE); break; }  /* the pyramid's: game/moves.inc */
                    if (p->a < 0) break;
                    for (i = 0; i < sCount; i++) if (sRows[i].kind == TRIGGER && sRows[i].a == p->a && gone(i)) n++;
                    if (n == sRows[p->a].a) mushroom(3, sRows[p->a].x, sRows[p->a].y, sRows[p->a].z, 0, 0, 40 * 256);
                }
                break;
            case HEART:
                if (!touches(dx, dy, dz, 87, 50)) break;
                if (sHeartSpeed < 1000) sound_on(SND_HEART_SPIN, 220);
                sHeart = 1; sHeartSpeed = 200 * (s16) (s32) gMarioState->forwardVel + 1000;
                if (sHeartSpeed < 400) sHeartSpeed = 400;
                heart_turns();
                break;
        }
    }
    if (!warped) sJustWarped = 0;
    if (sDoorSaid) sDoorSaid--;
}


NOINLINE void objects_before(void) {
    if (!gObjects) return;
    sTime++; if (gLevel == 7) puzzle();
    where();
    moving();
}

NOINLINE void objects_after(void) {
    struct MarioState *m = gMarioState;
    struct Surface *f = m->floor;
    const s16 *q;
    if (!gObjects) return;
    where();
    if (m->invincTimer > 0) m->invincTimer--;
    if (gShake) gShake--;
    if (sBitsOn || gLevel == 7 || gLevel == 25) bits_step();       /* asked here: a call for nothing takes 150 cycles */
    if (m->particleFlags) bits_of_his(m);
    if (m->riddenObj) shell_bits(m);
    shown_step();
    song_softer(4, m->action == ACT_FIRST_PERSON || m->action == ACT_SLEEPING);
    if (sFilming == 4) key_film();
    look_around();
    if (paintings()) paint_step(f ? f->type : 0);
    near();
    enemies();
    if (gLevel == 6) render_rock(gAct == 1 ? 0 : hull_pitch());
    loots();
    if (sHat.on) hat_step();
    boxes_step();
    cannon_step();
    folk_step();
    places();
    m->flags &= ~(MARIO_PUNCHING | MARIO_KICKING | MARIO_TRIPPING);
    close_door();
    if (sDoor.to >= 0 && gHarnessWarpRequest) { gHarnessWarpRequest = 0; go(sDoor.to, 0); sDoor.to = -1; gWarp.wipe = m->action == ACT_BBH_ENTER_SPIN ? WIPE_WHITE : WIPE_CIRCLE;
        if (gWarp.how == 11) { if (sDoor.arg & 2) gWarp.yaw += 0x8000; gWarp.x += q15(300, sine(gWarp.yaw)); gWarp.z += q15(300, cosine(gWarp.yaw)); gWarp.how = 0; } }
    if (sBlues) { /* blue_coin.inc.c: 200 steps, then they blink for 40 */
        ticks(sBlues, 40);
        if (--sBlues < 40) { u16 i, n = 0; for (i = 0; i < sCount; i++) if (sRows[i].kind == BLUE && !gone(i)) { n++; if (sBlues) pictured(i, !(sBlues & 1)); else show(i, 0); } if (!n) sBlues = 0; }
    }
    if (!f) return;
    if (f->type == SURFACE_BURNING && !(m->action & (ACT_FLAG_AIR | ACT_FLAG_SWIMMING | ACT_FLAG_RIDING_SHELL)) && RAW(m->pos[1]) < RAW(m->floorHeight) + (10L << 16)) { /* check_lava_boost */
        m->hurtCounter += m->flags & MARIO_CAP_ON_HEAD ? 12 : 18;
        set_mario_action(m, ACT_LAVA_BOOST, 0);
    }
    if (!gGoing && f->type >= 0xD3 && f->type <= 0xFC && RAW(m->pos[1]) - RAW(m->floorHeight) < 80L << 16) { /* into a painting */
        for (q = (const s16 *) (sBase + sThings->at_paint); *q; q += 2) if (*q == f->type) { sEntry = my; if (gLevel == 13 && q[1] == 21) clock_set(); go(q[1], 0); gWarp.wipe = WIPE_PAINT; paint_film(); set_mario_action(m, ACT_DISAPPEARED, 0); sound_on(SND_STAR_SOUND, 230); break; }
    }
    if (f->type >= SURFACE_INSTANT_WARP_1B && f->type <= SURFACE_INSTANT_WARP_1B + 3 && !(gLevel >= 12 && gLevel <= 14 && gStarCount >= 70)) { /* the endless stairs end */
        for (q = (const s16 *) (sBase + sThings->at_instant); *q; q += 5) if (*q == f->type) {
            gWarp.area = q[1]; gWarp.how = 0; gWarp.keep = 1; gWarp.x = mx + q[2]; gWarp.y = my + q[3]; gWarp.z = mz + q[4]; gWarp.yaw = m->faceAngle[1];
            break;
        }
    }
    if (f->room && f->room != sRoom && sThings->rooms && !sDoor.on) { u32 bits = seen_from(f->room); sRoom = f->room; if (bits) see_rooms(bits); }
}

void objects_camera_sound(void) { sound_on(SND_CAMERA_TURN, 200); }
u8 objects_lives(void) { s8 n = gMarioState->numLives; return n > 0 ? n : 0; }
int objects_health(void) { return gMarioState->health >> 8; }
struct Shown gShown FAR2;
static NOINLINE void shown_step(void) { /* update_hud_values, render_hud_power_meter: y as there, 200 is its place */
    struct Shown *s = &gShown;
    struct MarioState *m = gMarioState;
    u8 h = m->health > 0 ? m->health >> 8 : 0, f = m->floor ? m->floor->type : 0;
    if (s->timing == 2 && s->time < 17999) s->time++;
    if (gLevel == 29 && (m->action & ACT_GROUP_MASK) != ACT_GROUP_CUTSCENE) { /* Peach's slide: SURFACE_TIMER_START, SURFACE_TIMER_END */
        if (f == 0x33 && !s->timing) { s->timing = 2; s->time = 0; }
        if (f == 0x34 && s->timing == 2) { s->timing = 1; if (s->time < 630) { u16 i; for (i = 0; i < sCount; i++) if (sRows[i].kind == BOSSSTAR && sRows[i].param == 1) show(i, 1); sound_on(SND_STAR_APPEARS, 255); } }     /* the other one is in the box */
    }
    if (h > s->wedges) sound_on(SND_POWER_METER, 200);
    s->wedges = h;
    if (s->how != 4) {
        if (h < 8 && s->was == 8 && !s->how) { s->how = 1; s->y = 166; }
        if (h == 8 && s->was == 7) s->wait = 0;
        if (h == 8 && s->wait > 45) s->how = 4;
        s->was = h;
        if (m->action & ACT_FLAG_SWIMMING) { if (s->how < 2) { s->how = 2; s->y = 166; } s->wait = 0; }
    }
    if (!s->how) return;
    if (s->how == 1) { if (m->hurtCounter) s->wait = 0; else if (s->wait == 45) s->how = 2; }
    else if (s->how == 2) { s->y += s->y > 195 ? 1 : s->y > 190 ? 2 : s->y > 180 ? 3 : 5; if (s->y > 200) { s->y = 200; s->how = 3; } }
    else if (s->how == 4) { s->y += 20; if (s->y > 300) { s->how = 0; s->wait = 0; } }
    if (s->wait < 200) s->wait++;
}

/* ---------- and each picture ---------- */
/* The shadow under a creature, GEO_SHADOW: a disc on its ground, every other line; as low as it looks from here, and down to half as large 600 above it.
   Only of those that keep in floor where their ground is, and near him */
static NOINLINE void shadow_drawn(const struct Enemy *e, s16 x, s16 y, s16 z) {
    s16 up = y - e->floor, low, size;
    switch (e->kind) {
        case GOOMBA: case BOBOMB: case KING: case SPINDRIFT: case SCUTTLE: case KOOPA: case CHUCKYA: case HEAVEHO: case BULLY: case POKEY: case SPINY: case BOO: case BOMBER:
        case PENGUIN: case KRACER: case MIPS: case UKIKI: case MONEYBAG: case BOWSER: break;
        default: return;
    }
    if (up < -40 || up > 600 || e->scale < 64 || !render_flat_room()) return;
    size = e->kind == KING ? 768 : e->kind == BOWSER ? 1024 : e->kind == BOMBER ? 410 : e->kind == BOBOMB || e->kind == BOO || e->kind == BULLY ? 180 : 256;
    if (e->scale != 256 && e->kind != KING && e->kind != BOWSER) size = mul_8(size, e->scale);
    if (up > 0) size -= mul_q15(size, up * 27);
    low = mag(sine(gView.pitch)) >> 7; if (low < 24) low = 24;
    render_low = low;
    render_actor_flat(x, e->floor + 4 - (mul_8(mul_8(100, size), low) >> 1), z, SHAPE_BLACK, size, 0);
    render_low = 256; render_fade = 0;
}
static void enemy_drawn(const struct Enemy *e) {
    s16 x = e->x >> 16, y = e->y >> 16, z = e->z >> 16, scale = e->scale;
    u16 a = e->yaw - gView.yaw;     /* 0: it looks at the camera */
    if (e->kind == BOWSER) { fires_drawn(x, z); wave_drawn(); }     /* these are to be seen even where he is not */
    if (e->kind != SCHOOL && e->kind != WHIRL && render_behind(x, y, z, 200)) return;
    if (mag(x - mx) < 1500 && mag(z - mz) < 1500) shadow_drawn(e, x, y, z);
    if (e->kind >= SPINDRIFT) { foe_drawn(e, x, y, z, a); return; }
    int shape = e->kind == GOOMBA ? SHAPE_GOOMBA : SHAPE_BOBOMB;
    if (e->kind == KING) {
        if (e->state == K_GONE) return;
        shape = e->state == K_THROWN || e->state == K_LIES || e->state == K_DIES || (e->state == K_HELD && sCarried == 2) ? SHAPE_KING + 8 : SHAPE_KING;
    }
    if (e->kind == CHOMP) { /* and its chain, near enough to be seen */
        u8 i;
        render_actor_flat(x, y + 240, z, SHAPE_CHOMP + ((u16) (a + 0x1000) >> 13), 512, 0);
        if (mag(x - mx) > 1500 || mag(z - mz) > 1500) return;
        for (i = 1; i < 5; i++) { x = sPivot[0] + sChain[i][0]; y = sPivot[1] + sChain[i][1]; z = sPivot[2] + sChain[i][2]; if (!render_behind(x, y, z, 50)) render_actor_flat(x, y + 40, z, SHAPE_BALL, 512, 0); }
        return;
    }
    if (e->kind == BOBOMB) {
        s16 a, s;
        if (e->state == 10) {
            if (e->timer > 5) { render_actor_flat(x, y + 100, z, SHAPE_BLAST + (e->timer - 6 >> 1 & 3), 512 + (e->timer - 6) * 57, 0); return; }
            scale += 51 * e->timer;
        }
        for (a = 0; a < 10 && (s = e->walk - 2 - a) >= 0; a++) if (!(s & (s > 120 ? 1 : 7))) /* the fuse's smoke stays where it came, ten steps */ {
            seen_through(100);
            render_actor_flat(x - (q15(e->speed, sine(e->yaw)) >> 8) * a + (s * 53) % 80 - 40, y + (s * 29) % 80 + 20, z - (q15(e->speed, cosine(e->yaw)) >> 8) * a + (s * 71) % 80 - 40, SHAPE_SMOKE + (a > 4), 307, 0);
            render_fade = 0;
        }
    }
    if (e->kind == GOOMBA) foe_flat(e);
    if (e->kind == BOBOMB && blinks(e->row)) { u8 k = (u16) (a + 0x1000) >> 13; if (k < 2 || k == 7) { render_actor_flat(x, y, z, SHAPE_BLINK + (k == 7 ? 2 : k), scale, 0); return; } }
    render_actor_flat(x, y, z, shape + ((u16) (a + 0x1000) >> 13), scale, 0);
    render_low = render_thin = 256;
}

#define HINGE 72 /* to the left of its middle */
static s16 sLeaf[3][3];         /* in bank 40, for render_actor_mesh */
static void leaf(s16 row) { /* of the door that opens */
    s16 (*t)[3] = sLeaf;
    struct Moving d;
    const struct Placed *p = &sRows[row];
    s16 k = sDoor.time, x = p->x, z = p->z;
    d.pitch = d.roll = 0; d.yaw = p->yaw; d.r = 0; d.turns = 0;
    d.mesh = mesh_at(p->mesh);
    if (p->kind == STARDOOR) {
        s16 s = k < 16 ? k * 8 : k < 48 ? 128 : (64 - k) * 8;
        if (s < 0) s = 0;
        x -= q15(s, cosine(p->yaw)); z += q15(s, sine(p->yaw));
    } else {
        s16 w = k < 12 ? 0 : k < 28 ? (k - 12) * 0x400 : k < 56 ? 0x4000 : k < 72 ? (72 - k) * 0x400 : 0;
        d.yaw += sDoor.arg & 1 ? -w : w;
        x += q15(HINGE, cosine(d.yaw)) - q15(HINGE, cosine(p->yaw)); z -= q15(HINGE, sine(d.yaw)) - q15(HINGE, sine(p->yaw));
    }
    turned(&d);
    { u8 i, j; for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) t[i][j] = d.axes[i][j]; }
    render_rot = d.rot;
    render_actor_mesh(d.mesh, x, p->y, z, t);
}

static const u8 kShot[] = { SHAPE_BLUE, SHAPE_FLAME, SHAPE_BOWL, SHAPE_PUFF, SHAPE_PEBBLE, SHAPE_SHELL };
static s16 loot_size(u8 i) { u8 on = sLoot[i].on; return on == L_FIRE ? sFire[i] : on == L_ROCK ? 512 : on == L_BULLET ? sFire[i] ? 768 : 26 : 256; }
static void loot_drawn(u8 i, int shape, int size, s16 off) {
    s16 x = sLoot[i].x, y = sLoot[i].y, z = sLoot[i].z;
    if (shape == SHAPE_FLAME) { shape = render_flames[0]; y += mul_8(size, 105); }
    if (sLoot[i].on == L_BULLET && sFire[i]) shape = SHAPE_MARBLE;        /* Mr. I's */
    if (sLoot[i].on == L_SNOW) { shape = SHAPE_WHITE; size = 512; }
    if (sLoot[i].on >= L_BULLET && sLoot[i].on <= L_ROCK) y += 10;
    if (sLoot[i].on == L_1UP) y += 30;
    if (sLoot[i].on == L_FIRE && !(sTime & 1)) render_actor_flat(x - q15(sLoot[i].vx, sine(sLoot[i].floor)), y, z - q15(sLoot[i].vx, cosine(sLoot[i].floor)), shape, size * 2 / 5, 0);  /* it leaves small ones behind */
    render_actor_flat(x, y, z, shape, size, off);
}
/* A door between him and the camera, that he has come through: the wall is not drawn from behind, nor is it */
static NOINLINE u8 door_between(const struct Placed *p) {
    s16 s = sine(p->yaw), c = cosine(p->yaw), a = q15(mx - p->x, s) + q15(mz - p->z, c), b = q15(gView.x - p->x, s) + q15(gView.z - p->z, c);
    return mag(p->y - my) < 200 && mag(q15(mx - p->x, c) - q15(mz - p->z, s)) < 500 && ((a > 20 && a < 1200 && b < 0) || (a < -20 && a > -1200 && b > 0));
}
static NOINLINE void doors_seen(void) {
    u8 j, k, now[2] = { 0, 0 };
    if (sDoor.on) { sUnseen[0] = sUnseen[1] = 0; return; }       /* it moves, and then is shown */
    for (j = k = 0; j < sNears && k < 2; j++) {
        const struct Placed *p = &sRows[sNear[j]];
        if ((p->kind == DOOR || p->kind == WARPDOOR || p->kind == STARDOOR) && door_between(p)) now[k++] = sNear[j] + 1;
    }
    for (j = 0; j < 2; j++) if (sUnseen[j] && sUnseen[j] != now[0] && sUnseen[j] != now[1]) door_shown(sRows[sUnseen[j] - 1].param, 1);
    for (j = 0; j < 2; j++) if (now[j] && now[j] != sUnseen[0] && now[j] != sUnseen[1]) door_shown(sRows[now[j] - 1].param, 0);
    sUnseen[0] = now[0]; sUnseen[1] = now[1];
}
NOINLINE void objects_draw(void) {
    u8 i, used = 0;
    render_actors_begin();
    if (gObjects) {
        s16 w = cosine(sTime * 0x800);
        render_spin = w < 0 ? -w : w;
        { u8 k = sTime >> 1 & 3; render_flames[0] = k ? SHAPE_FLAMES - 1 + k : SHAPE_FLAME; render_flames[1] = k ? SHAPE_FLAMES + 2 + k : SHAPE_BLUEFLAME; }
        if (render_spin < 6000) render_spin = 6000;
        doors_seen();
        if (sDoor.on && !(sDoor.time > 55 && door_between(&sRows[sDoor.row]))) { leaf(sDoor.row); if (sDoor.other >= 0) leaf(sDoor.other); }
        if (sIn || sPit) used = cannon_drawn();
        if (sGun.row) used += gun_drawn();
        if (paintings()) used += paint_drawn();
        if (FILM->kind) used += pipe_drawn();
        if (sMovings) { /* the nearest ones before the camera: render.h has MESHES places */
            struct Moving *o;
            u8 n = 0;
#ifndef ON_PC
            u16 given = 0;                  /* bits */
#else
            s16 r[MOVING], k;
            for (k = 0; k < MOVING; k++) r[k] = sReach[k];
#endif
            while (n + used < MESHES) {
                u16 best;
#ifndef ON_PC
                SEEK->at = given;
                best = reach_next();        /* the nearest that is left */
                if (best == 0xFFFF) break;
                given = SEEK->at;
#else
                for (best = 0, k = 1; k < MOVING; k++) if (r[k] < r[best]) best = k;
                if (r[best] == NOWHERE) break;
                r[best] = NOWHERE;
#endif
                o = &sMoving[best];
                if (o->on && o->move == DORRIE) { if (!render_behind(o->x, o->y, o->z, 1000)) n += dorrie_drawn(o); continue; }
                if (o->on && o->drawn && o->move == WHOMP) { if (!render_behind(o->x, o->y, o->z, o->mesh->radius) && whomp_drawn(o)) { n++; if (o->ridden) render_ridden(); } continue; }
                if (!o->on || !o->drawn || !o->mesh->faces || render_behind(o->x, o->y, o->z, o->mesh->radius)) continue;   /* without faces: only there to be stood on */
                n++;
                if (o->reach > 700 && o->timed) move(o);
                fresh(o);
                render_rot = o->rot;
                if (o->move == CLOCKWORK && o->param == C_BELT && o->reach < 2000 && n + used < MESHES) { /* and what moves on it: tools/objects.py */
                    s16 at = (KEPT->belt.at & 1023) * 11 >> 7, mid = o->y + o->mesh->mid[1];
                    render_parts();
                    render_actor_part(o->mesh, o->x, o->y, o->z, o->axes, mid, 0);
                    render_actor_part(mesh_at(sRows[o->row].mesh + 1), o->x + q15(at, sine(o->yaw)), o->y, o->z + q15(at, cosine(o->yaw)), o->axes, mid, 0);
                    render_parts();
                    n++;
                } else {
                    s16 was = render_mesh_far;
                    if (o->move == LID && !o->pitch && !render_fancy) render_mesh_far = 1100;       /* shut: its shell is enough */
                    if (sPounds && o->move == STILL && sRows[o->row].param) post_drawn(o);
                    else if (o->move == WAVE || o->move == SINK || o->move == FLOAT || o->move == WOOD || o->move == OCTA || o->move == MOUND || o->move == CHECKER) {
                        /* these go into the ground or the lava: as long as their top is above it, it is drawn before them (else it hides them, and Mario behind them) */
                        render_parts(); render_actor_part(o->mesh, o->x, o->y, o->z, o->axes, o->y + o->mesh->box[1][1], 0); render_parts();
                    } else render_actor_mesh(o->mesh, o->x, o->y, o->z, o->axes);
                    render_mesh_far = was;
                }
                if (o->move == SPIN && o->b > 1) spin_burns(o);
                if (o->ridden && gView.y > my) render_ridden();       /* not its highest point: that may be a roof over him */
            }
        }
        if (sFoes) for (i = 0; i < ENEMIES; i++) if (sEnemies[i].on) enemy_drawn(&sEnemies[i]);
        for (i = 0; i < FOLK; i++) if (sFolk.row[i]) {
            const struct Placed *p = &sRows[sFolk.row[i] - 1];
            u8 k = (u16) (sFolk.yaw[i] - gView.yaw + 0x1000) >> 13;
            if (!render_behind(p->x, p->y, p->z, 100)) render_actor_flat(p->x, p->y, p->z, p->kind == TOAD ? SHAPE_TOADS + k : !k && blinks(sFolk.row[i]) ? SHAPE_BUDDYBLINK : SHAPE_BUDDY + k, 256, 0);
        }
        if (gMarioState->riddenObj) render_actor_flat(WHOLE(gMarioState->pos[0]), WHOLE(gMarioState->pos[1]), WHOLE(gMarioState->pos[2]), SHAPE_SHELL, 256, 0);
        if (sFilming == 4) key_drawn();
        if (sLoots) for (i = 0; i < LOOT; i++) if (sLoot[i].on) { if (!render_behind(sLoot[i].x, sLoot[i].y, sLoot[i].z, 50)) loot_drawn(i, sLoot[i].on >= L_BLUE ? kShot[sLoot[i].on - L_BLUE] : sLoot[i].on == L_COIN ? SHAPE_COIN : sLoot[i].on == L_1UP ? SHAPE_1UP : SHAPE_CAP + sLoot[i].on - L_WING, loot_size(i), 0); }
        hat_drawn();
        if (sMarker) { /* bhvRedCoinStarMarker: 1.5 large, flat */
            const struct Placed *p = &sRows[sMarker - 1];
            if (mag(p->x - mx) < 4000 && mag(p->z - mz) < 4000 && !render_behind(p->x, p->yaw, p->z, 100)) { s16 was = render_spin; render_spin = 32767; render_low = 90; render_actor_flat(p->x, (s16) p->yaw + 51, p->z, SHAPE_BLUESTAR, 384, 0); render_low = 256; render_spin = was; }
        }
        for (i = 0; i < sPale.n; i++) if (sPale.on[i]) {
            const struct Placed *p = &sRows[sPale.row[i]];
            if (mag(p->x - mx) < 6000 && mag(p->z - mz) < 6000 && !render_behind(p->x, p->y, p->z, 100)) {
                if (sPale.on[i] == 1) { render_actor_flat(p->x, p->y, p->z, SHAPE_BLUESTAR, 256, 0); continue; }
                /* a box whose cap he has not found yet: seen through, and a mark that turns in it */
                if (mag(p->x - mx) > 3000 || mag(p->z - mz) > 3000) continue;
                { s16 thin = mag(cosine(sTime << 11)) >> 7; render_thin = thin < 40 ? 40 : thin; }
                render_actor_flat(p->x, p->y, p->z, SHAPE_MARK, 512, 0); render_thin = 256;
                render_fade = 0x8000; render_actor_flat(p->x, p->y, p->z, SHAPE_OUTLINE + p->a, 512, 0); render_fade = 0;
            }
        }
        air_and_clam_drawn();
        if (gLevel == 4) mist_drawn();
        if (sBitsOn) bits_drawn();
        if (FILM->kind || FILM->star || FILM->cast) film_drawn();
        if (gLevel == 13) mirror_drawn();
    }
    render_actors_end();
}

#if defined(SCRIPT) || defined(ON_PC)
void objects_log(void (*word)(u16)) { /* test/objects.sh: 12 words */
    struct MarioState *m = gMarioState;
    u16 i, on = 0, ridden = 0;
    for (i = 0; i < ENEMIES; i++) if (sEnemies[i].on) on++;
    for (i = 0; i < MOVING; i++) if (sMoving[i].on && sMoving[i].ridden) ridden = sMoving[i].row + 1;
    word(gLevel); word(mx); word(my); word(mz); word(m->action); word(m->action >> 16); word(m->health); word(gCoins); word(gStarCount); word(on | sDoor.on << 8 | sRoom << 9); word(ridden); word(sNears | gSolids << 8);
}
#endif

#ifdef ON_PC
int printf(const char *, ...);
void objects_foes(int step) { /* FOES=1 test/objects.sh PCONLY=1: where they are, for writing test/obj */
    int i;
    for (i = 0; i < ENEMIES; i++) if (sEnemies[i].on) printf("foe %d: row %d state %d at %d %d %d yaw %d timer %d size %d walk %d\n", step, sEnemies[i].row, sEnemies[i].state, sEnemies[i].x >> 16, sEnemies[i].y >> 16, sEnemies[i].z >> 16, (s16) sEnemies[i].yaw, sEnemies[i].timer, sEnemies[i].size, sEnemies[i].walk);
    for (i = 0; i < MOVING; i++) if (sMoving[i].on) printf("foe %d: shape row %d at %d %d %d, box %d %d, %d %d, %d %d turned %d %d %d ridden %d\n", step, sMoving[i].row, sMoving[i].x, sMoving[i].y, sMoving[i].z,
        sMoving[i].box[0][0], sMoving[i].box[0][1], sMoving[i].box[1][0], sMoving[i].box[1][1], sMoving[i].box[2][0], sMoving[i].box[2][1], (s16) sMoving[i].pitch, sMoving[i].yaw, (s16) sMoving[i].roll, sMoving[i].ridden);
    printf("foe %d: place %d %d %d %d %d %d %d\n", step, sNext, sWrong, sTop, sDry, sDrained, sLake.on, sLake.now);
    printf("clock %d: %d %d power %d %d floor %x\n", step, gShown.timing, gShown.time, gShown.how, gShown.y, gMarioState->floor ? gMarioState->floor->type : 0);
    if (sGun.row) printf("foe %d: row 1000 state %d at %d %d %d yaw %d timer %d size %d walk %d\n", step, sGun.rest, sGun.at[0], sGun.at[1], sGun.at[2], sGun.yaw, sGun.fly, sGun.back, sGun.pitch);
    for (i = 0; i < LOOT; i++) if (sLoot[i].on) printf("foe %d: loot %d state 0 at %d %d %d\n", step, sLoot[i].on, sLoot[i].x, sLoot[i].y, sLoot[i].z);
}
#endif
#ifndef ON_PC
#pragma clang attribute push(__attribute__((minsize)), apply_to = function)     /* seldom or short: small rather than quick */
#endif
#include "save.inc"
#ifndef ON_PC
#pragma clang attribute pop
#endif
