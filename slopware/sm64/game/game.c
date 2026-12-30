/* The playable part of sm64-gba's demo (demo/demo_main.c), for the SNES's pad: levels, camera, what
 * the pad does, respawning. Mario's own code is the decomp's. */
#include <PR/ultratypes.h>
#include "sm64.h"
#include "types.h"
#include "engine/math_util.h"
#include "engine/graph_node.h"
#include "engine/surface_load.h"
#include "engine/surface_collision.h"
#include "game/area.h"
#include "game/camera.h"
#include "game/game_init.h"
#include "game/level_update.h"
#include "game/mario.h"
#include "game/memory.h"
#include "game/object_list_processor.h"
#include "surface_terrains.h"
#include "levels.h"
#include "game.h"
#include "objects.h"
#ifndef ON_PC
#include "menu.h"
#endif
extern s16 gSaveOptSelectIndex;

void adjust_analog_stick(struct Controller *controller);
void copy_mario_state_to_object(void);
void mario_anim_render_step(struct Object *marioObj);
void setup_dma_table_list(struct DmaHandlerList *list, void *srcAddr, void *buffer);
extern s32 gHarnessWarpRequest;
#include "rom.h"
#include "mul.h"
#ifdef ON_PC
#define ANIMS ((void *) ROM(ROM_ANIMS))
#else
#define ANIMS ((void *) &gMarioAnims)
#endif

struct MarioState gMarioStates[1];
#ifndef ON_PC
extern u16 scan_mario;            /* sa1/scan.S */
#endif
static struct Object sMarioObject;
static struct Area sArea;
static struct Camera sGameCamera;
static u8 sMarioAnimBuffer[64];
int gLevel;
struct View gView;
static struct { u16 yaw; s16 dist; u8 jump; s32 focus; u8 shorter, hold; } sCam; /* focus: 16 x the height it looks at */
#ifdef GAME_LOG
s16 gLogStick[2], gLogYaw;
u16 gLogButtons;
#endif

static s16 sReach_ = 700;
static void spawn(void) {
    init_mario_from_save_file();
    init_mario();
    gHarnessWarpRequest = 0;
    sCam.yaw = gMarioState->faceAngle[1] + 0x8000;
    sCam.dist = sReach_;            /* as it was chosen in the menu */
    sCam.jump = 1;
}

#ifdef ON_PC
#define FAR2
#else
#define FAR2 __attribute__((section(".mos.far.noinit")))
#endif
static struct { struct Warp to; u32 action; f32 vel[3], forward; s16 health, coins, from; u16 yaw, state, timer; s8 lives; } sGo FAR2;
void game_start(void) {
    static const u8 none[sizeof sGo];
    sGo = *(const __typeof__(sGo) *) none;
    film_new();
    setup_dma_table_list(&gMarioAnimsBuf, ANIMS, sMarioAnimBuffer);
}

__attribute__((noinline)) void game_level(int n) {
    const struct HarnessLevel *l = &gHarnessLevels[n];
    int i;
    gLevel = n;
    collision_level(n);
    sArea.index = 1;
    sArea.terrainType = l->terrainType;
    sArea.camera = &sGameCamera;
    gCurrentArea = &sArea;
    gCurrAreaIndex = 1;
    gCamera = &sGameCamera;
    gMarioSpawnInfo = &gPlayerSpawnInfos[0];
    gMarioSpawnInfo->areaIndex = 1;
    for (i = 0; i < 3; i++) gMarioSpawnInfo->startPos[i] = l->spawnPos[i];
    gMarioSpawnInfo->startAngle[0] = 0;
    gMarioSpawnInfo->startAngle[1] = l->spawnYawDegrees * 0x8000 / 180;
    gMarioSpawnInfo->startAngle[2] = 0;
    sMarioObject.header.gfx.node.flags = GRAPH_RENDER_ACTIVE | GRAPH_RENDER_HAS_ANIMATION;
    sMarioObject.header.gfx.areaIndex = 1;
    sMarioObject.header.gfx.activeAreaIndex = 1;
    gMarioObject = &sMarioObject;
    gCurrentObject = gMarioObject;
    gMarioState = &gMarioStates[0];
    gPlayer1Controller = &gControllers[0];
    gCurrSaveFileNum = 1;
    spawn();
}

/* Through a door, a painting, a pipe: into gWarp's area. The caller has it loaded if this says so; then game_arrive */
extern const u8 kCourse[ROM_LEVELS];
const u8 kCourse[ROM_LEVELS] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 12, 12, 15, 16, 17, 17, 17, 20, 21, 22, 23, 23, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 2, 6, 7, 5, 8, 8, 20, 20, 20, 9 };
int game_leaves(void) {
    struct MarioState *m = gMarioState;
    int i;
    if (!gObjects || gWarp.area < 0) return -1;
    objects_choose(gWarp.area);
    if (gWarp.how >= 13) gAct = film_act();
    sGo.to = gWarp;
    gWarp.area = -1;
    sGo.action = m->action; sGo.forward = m->forwardVel; sGo.health = m->health; sGo.yaw = m->faceAngle[1];
    sGo.state = m->actionState; sGo.timer = m->actionTimer; sGo.coins = gCoins; sGo.from = gLevel; sGo.lives = m->numLives + 1;    /* 0: none said */
    for (i = 0; i < 3; i++) sGo.vel[i] = m->vel[i];
    return sGo.to.area;
}
void game_arrive(void) {
    struct MarioState *m = gMarioState;
    s16 health = sGo.health;
    if (kCourse[sGo.from] == kCourse[gLevel]) { gCoins = sGo.coins; m->numCoins = gCoins; }
    m->pos[0] = sGo.to.x; m->pos[1] = sGo.to.y; m->pos[2] = sGo.to.z;
    m->faceAngle[1] = sGo.to.yaw;
    m->health = health < 0x100 ? 0x880 : health;
    m->numStars = gStarCount;
    m->marioObj->header.gfx.node.flags |= GRAPH_RENDER_ACTIVE; m->flags &= ~MARIO_TELEPORTING;
    if (sGo.lives) m->numLives = sGo.lives - 1; /* a new area gives him four */
    m->floorHeight = find_floor(m->pos[0], m->pos[1] + 60.0f, m->pos[2], &m->floor);
    if (gObjects) objects_arrive();
    if (sGo.to.how >= 13) { film_arrives(sGo.to.how); return; }
    film_ends();
    if (sGo.to.keep) {
        int i;
        set_mario_action(m, sGo.action, 0);
        m->actionState = sGo.state; m->actionTimer = sGo.timer; m->forwardVel = sGo.forward;
        for (i = 0; i < 3; i++) m->vel[i] = sGo.vel[i];
        return;
    }
#if !defined(SCRIPT) && !defined(MARKS) && !defined(ON_PC)
    if (sGo.to.wipe == WIPE_TELE && !sGo.to.how) set_mario_action(m, ACT_TELEPORT_FADE_IN, 0); else
#endif
    if (sGo.to.how == 1) set_mario_action(m, ACT_EMERGE_FROM_PIPE, 0);
    else if (sGo.to.how == 2) set_mario_action(m, ACT_SPAWN_NO_SPIN_AIRBORNE, 0);
    else if (sGo.to.how == 3) set_mario_action(m, ACT_WATER_IDLE, 0);
    else if (sGo.to.how == 4) set_mario_action(m, ACT_SPECIAL_EXIT_AIRBORNE, 0);      /* flies out, backwards */
    else if (sGo.to.how >= 5) { /* out of a course: the decomp's set_mario_initial_action */
        static const u32 kActs[] = { ACT_EXIT_AIRBORNE, ACT_FALLING_EXIT_AIRBORNE, ACT_DEATH_EXIT, ACT_UNUSED_DEATH_EXIT, ACT_SPECIAL_DEATH_EXIT, ACT_FALLING_DEATH_EXIT };
        set_mario_action(m, kActs[sGo.to.how - 5], 0);
    }
    else {
        if (m->floor != NULL && m->pos[1] < m->floorHeight + 300.0f) m->pos[1] = m->floorHeight;
        set_mario_action(m, !m->heldObj ? ACT_IDLE : m->action == ACT_HOLD_HEAVY_IDLE ? ACT_HOLD_HEAVY_IDLE : ACT_HOLD_IDLE, 0);
    }
    sCam.yaw = m->faceAngle[1] + 0x8000;
    sCam.jump = 1; sCam.hold = 0;
}

void game_camera_reach(s16 dist) { sCam.dist = sReach_ = dist; }
void intro_arrive(s16 x, s16 y, s16 z, u16 yaw) {
    sGo.to.x = x; sGo.to.y = y; sGo.to.z = z; sGo.to.yaw = yaw; sGo.to.how = 1; sGo.to.keep = 0;
    sGo.health = 0x880; sGo.coins = 0; sGo.from = gLevel;
    game_arrive();
}

u8 gGod, gOver, gGoing;
static __attribute__((noinline)) void leaves_dead_or_done(void) { /* with a star, or dead: where the original puts him; the harness: he begins again */
    u8 star = (u8) gHarnessWarpRequest == WARP_OP_STAR_EXIT;
    if (gGoing) { gHarnessWarpRequest = 0; return; }
    if (gDemo) { gDemo = 0; gOver = 3; gHarnessWarpRequest = 0; return; }
    if (film_leaves((u8) gHarnessWarpRequest)) { gHarnessWarpRequest = 0; return; }
    if (!star && !gGod && gSaves && gMarioState->numLives <= 0) { gOver = 1; gHarnessWarpRequest = 0; return; }        /* level_trigger_warp */
    if ((gGod && !star) || !objects_exit(star)) { s8 lives = gMarioState->numLives; spawn(); if (gObjects) gMarioState->numLives = lives; }
    gHarnessWarpRequest = 0;
}
/* The title's demos, run_demo_inputs. tools/demos.py makes them of the original's recordings: a byte: how the stick has moved (4 bits each), for one step; 88: so many steps, x, y, the
   buttons; 0 steps: the end. And, beginning where the first word says, pairs: so many steps, which way his camera looked: what "up" on the stick was */
const u8 *gDemo;
static struct { const u8 *yaws; s16 yaw; s8 x, y; u8 buttons, left, turns; } sDemo;
void demo_new(const u8 *d) {
    gDemo = d + 2; sDemo.yaws = d + (d[0] | d[1] << 8); sDemo.x = sDemo.y = sDemo.buttons = sDemo.left = sDemo.turns = 0;
    set_mario_action(gMarioState, ACT_IDLE, 0); objects_even(); sDemo.yaw = sDemo.yaws[1] << 8; sCam.yaw = sDemo.yaw;
}
static __attribute__((noinline)) u16 demo_step(struct Controller *c) {
    const u8 *d = gDemo;
    if (!sDemo.left) {
        u8 b = *d++;
        sDemo.left = 1;
        if (b != 0x88) { sDemo.x += (s8) b >> 4; sDemo.y += (s8) (u8) (b << 4) >> 4; }
        else { sDemo.left = d[0]; sDemo.x = d[1]; sDemo.y = d[2]; sDemo.buttons = d[3]; d += 4; if (!sDemo.left) { gDemo = 0; gOver = 3; return 0; } }
        gDemo = d;
    }
    sDemo.left--;
    if (!sDemo.turns) { sDemo.turns = sDemo.yaws[0]; sDemo.yaw = sDemo.yaws[1] << 8; sDemo.yaws += 2; }
    sDemo.turns--;
    c->rawStickX = sDemo.x; c->rawStickY = sDemo.y; sGameCamera.yaw = sDemo.yaw;
    return (sDemo.buttons & 0xF0) << 8;
}
/* The harness' sequence (src/harness.c): so the physics can be compared to the PC's */
__attribute__((noinline)) void game_step(u16 pad) {
    struct Controller *c = gPlayer1Controller;
    struct MarioState *m = gMarioState;
    int h = pad & PAD_RIGHT ? 1 : pad & PAD_LEFT ? -1 : 0, v = pad & PAD_UP ? 1 : pad & PAD_DOWN ? -1 : 0, mag = h && v ? 57 : 80;
    u16 buttons = 0;
    if (FILM->kind && !(gObjects && objects_text())) h = v = pad = 0;     /* but what Lakitu says waits for a button */
    if (pad & PAD_X) h = v = 0;
    if (pad & PAD_B) buttons |= A_BUTTON;
    if (pad & PAD_Y) buttons |= B_BUTTON;
    if (pad & PAD_A) buttons |= Z_TRIG;
    { /* aiming: a key is all or nothing, unlike the stick, so it begins slowly */
        static u8 sHeld;
        if (gObjects && m->action == ACT_IN_CANNON && (h || v)) { if (sHeld < 14) sHeld++; mag = 6 + sHeld * (h && v ? 4 : 5); } else sHeld = 0;
    }
    c->rawStickX = h * mag;
    c->rawStickY = v * mag;
    if (gDemo) buttons = demo_step(c);
    c->buttonPressed = buttons & (buttons ^ c->buttonDown);
    c->buttonDown = buttons;
#ifdef GAME_LOG
    gLogStick[0] = c->rawStickX; gLogStick[1] = c->rawStickY; gLogButtons = buttons; gLogYaw = sGameCamera.yaw;
#endif
    if (gObjects && objects_talking(c->buttonPressed, h)) return;
    if (gObjects && (c->buttonPressed & A_BUTTON) && objects_near_talk()) { c->buttonPressed ^= A_BUTTON | B_BUTTON; c->buttonDown &= ~A_BUTTON; }    /* either reads and talks (READ_MASK); held, it would make a kick of it */
    adjust_analog_stick(c);
    gGlobalTimer++;
    gAreaUpdateCounter++;
    gCurrentObject = gMarioObject;
    OBJ_IN;
    objects_before();
    OBJ_OUT;
#ifndef ON_PC
    scan_mario = 1;
#endif
    gCurrentObject->oMarioParticleFlags = execute_mario_action(gCurrentObject);
    c->buttonDown = buttons;
    if (gObjects) objects_after_star();
    if (gMarioState->action == ACT_EXIT_LAND_SAVE_DIALOG && gMarioState->actionState && !gSaveOptSelectIndex) { /* handle_save_menu waits for the choice */
#if !defined(ON_PC) && !defined(SCRIPT) && !defined(MARKS)
        if (gSaves) menu_complete(); else
#endif
        gSaveOptSelectIndex = 3;
    }
#ifndef ON_PC
    scan_mario = 0;
#endif
    copy_mario_state_to_object();
    mario_anim_render_step(gMarioObject);
    OBJ_IN;
    objects_after();
    OBJ_OUT;
    film_step();
    if (FILM->kind && !gHarnessWarpRequest) ; else
    if (gHarnessWarpRequest || m->floor == NULL || m->pos[1] < -10500.0f
        || (m->floor->type == SURFACE_DEATH_PLANE && m->pos[1] < m->floorHeight + 2048.0f))
        leaves_dead_or_done();
    if (gGod) { m->health = 0x880; m->hurtCounter = 0; }
#ifndef OPAQUE
    render_water_clear((m->action & (ACT_FLAG_SWIMMING | ACT_FLAG_METAL_WATER)) != 0);
#endif
}

#if defined(SCRIPT) || defined(ON_PC) /* the tests put him somewhere */
void objects_coins(s16);
void objects_behind(s16 *x, s16 *y, s16 *z, u16 *yaw);
void game_place(s16 x, s16 y, s16 z, u16 yaw) {
    if (x == 32767) { gAct = 1 << (y - 1); gStarCount = z; game_level(gLevel); render_level(gLevel); objects_level(gLevel); objects_films(yaw); return; }      /* the act, the stars he has */
    if (x == 32758) { static const u32 at[] = ROM_DEMOS; demo_new(ROM(at[y])); return; }        /* the title's demo y, whose level this must be */
    if (x == 32764) { objects_coins(y); return; }
    if (x == 32760) { objects_paint(y); return; }      /* into that painting, but he stays */
    if (x == 32761) { if (y) FILM->entry = y - 1; film_leaves(y ? WARP_OP_CREDITS_NEXT : WARP_OP_CREDITS_START); return; }        /* the ending, or the credits from there on */
    if (x == 32759) { gMarioState->pos[0] = -1328.0f; gMarioState->pos[1] = 260.0f; gMarioState->pos[2] = 4664.0f; gMarioState->faceAngle[1] = 0x8000; set_mario_action(gMarioState, ACT_INTRO_CUTSCENE, 0); film_starts(FILM_INTRO); if (y) { FILM->shot = y; FILM->t = 0; } return; }        /* the opening, from this shot on */
    if (x == 32763) { const s16 *p = gHarnessLevels[y].spawnPos; gWarp.area = y; gWarp.how = gWarp.keep = 0; gWarp.x = p[0]; gWarp.y = p[1]; gWarp.z = p[2]; gWarp.yaw = 0; return; }      /* into another level */
    if (x == 32762) { objects_behind(&x, &y, &z, &yaw); }       /* behind Bowser's tail */
    if (x == 32765) { gMarioState->health = 0x880; gMarioState->hurtCounter = 0; return; }       /* well again */
    if (x == 32766) { gMarioState->faceAngle[1] = yaw; set_mario_action(gMarioState, ACT_SHOT_FROM_CANNON, 0); gMarioState->forwardVel = y; gMarioState->vel[1] = z; return; }     /* out of a cannon */
    sGo.to.x = x; sGo.to.y = y; sGo.to.z = z; sGo.to.yaw = yaw; sGo.to.how = find_water_level(x, z) > (f32) y + 100.0f ? 3 : 0; sGo.to.keep = 0;
    sGo.health = gMarioState->health; sGo.coins = gCoins; sGo.from = gLevel;
    game_arrive();
}
#endif

/* the angle whose tangent is y / x, both positive */
static u16 angle(s16 y, s16 x) { /* the largest multiple of 16 below it: nearly always the last one, or a few beside it */
    static u16 last;
    u16 a = last, step = 16, lo = 0, hi = 0x4000;
#define BELOW(q) (mul_32(y, cosine(q)) > mul_32(x, sine(q)))
    if (BELOW(a)) for (lo = a; (hi = lo + step) < 0x4000 && BELOW(hi); step <<= 1) lo = hi;
    else for (hi = a; hi && (hi < step ? (lo = 0) : (lo = hi - step), lo) && !BELOW(lo); step <<= 1) hi = lo;
    if (hi > 0x4000) hi = 0x4000;
    while (hi - lo > 16) {
        u16 mid = (u16) (lo + hi) >> 1 & 0xFFF0;
        if (BELOW(mid)) lo = mid; else hi = mid;
    }
    last = lo;
    return lo;
}

void game_camera(u16 pad) {
    struct MarioState *m = gMarioState;
    if (FILM->kind || (gObjects && objects_text())) return;
    s16 my = (s16) (s32) m->pos[1], v = (s16) (s32) m->forwardVel;
    s32 to = ((s32) my + 125) * 16;
    { static u16 was; if (pad & ~was & (PAD_L | PAD_R)) objects_camera_sound(); was = pad; }
    if (pad & PAD_L) sCam.yaw -= 0x380;
    if (pad & PAD_R) sCam.yaw += 0x380;
    if (pad & PAD_X) {
        if ((pad & PAD_UP) && sCam.dist > 600) sCam.dist -= 40;
        if ((pad & PAD_DOWN) && sCam.dist < 2000) sCam.dist += 40;
    }
    if (gDemo) { sCam.yaw += (s16) (sDemo.yaw - sCam.yaw) / 6; if (gLevel == 15) sCam.dist = 600; }    /* as he saw it; its cameras in the haunted house are in the rooms' corners: before the furniture */
    else if (!(pad & (PAD_L | PAD_R)) && (v > 4 || v < -4)) {
        /* drift behind Mario while he runs, unless he runs at the camera */
        s16 diff = m->faceAngle[1] + 0x8000 - sCam.yaw;
        if (diff > -0x5000 && diff < 0x5000) sCam.yaw += diff / 24;
    }
    /* the height follows smoothly: less bobbing in jumps */
    if (sCam.jump) sCam.focus = to;
    else sCam.focus += (to - sCam.focus) / 5;
    if (m->action == ACT_RIDING_HOOT || m->action == ACT_TORNADO_TWIRLING) sCam.focus += (to - sCam.focus) / 3;    /* fast up */
    if (m->action == ACT_IN_CANNON && m->usedObj->oAction == 1) { sCam.yaw = m->faceAngle[1] + 0x8000; sCam.focus = to; }
    sCam.jump = 0;
    sGameCamera.yaw = sCam.yaw; /* the stick's directions are the camera's */
}

static void shake(void) { /* set_camera_pitch_shake(0x60, 8, 0x4000) */
    u8 k = 12 - gShake;
    if (gShake) gView.pitch += (k & 1) ? (k & 2 ? -1 : 1) * (0x60 - 8 * k) : 0;
}
/* where that is: only for a picture */
__attribute__((noinline)) void game_camera_place(void) {
    struct MarioState *m = gMarioState;
    s16 mx = (s16) (s32) m->pos[0], mz = (s16) (s32) m->pos[2];
    s16 hd, vd, cx, cy, cz, fy;
    struct Surface *surf;
    struct WallCollisionData wall;
    if (film_view()) return;
    vd = objects_door_view(&sCam.yaw);
    if (vd == 1) return;
    if (vd) { /* through the open door */
        sCam.focus = ((s32) (s16) (s32) m->pos[1] + 125) * 16; sCam.hold = 30; if (!sCam.shorter) sCam.shorter = 1;
        gView.x = mx + (s16) ((s32) vd * sine(sCam.yaw) >> 15); gView.y = (s16) (s32) m->pos[1] + 125; gView.z = mz + (s16) ((s32) vd * cosine(sCam.yaw) >> 15);
        gView.yaw = sCam.yaw; gView.pitch = 0;
        return;
    }
    fy = (s16) (sCam.focus >> 4);
    hd = (s16) ((s32) sCam.dist * cosine(0x0E00) >> 15); /* 20 degrees down */
    vd = (s16) ((s32) sCam.dist * sine(0x0E00) >> 15);
    if (m->action == ACT_IN_CANNON && m->usedObj->oAction == 1) { /* he looks along it */
        s16 up = m->faceAngle[0];
        u16 off = objects_aim();        /* update_in_cannon: from 125 above him to a point 800 ahead; at first as much higher */
        gView.x = mx; gView.y = (s16) (s32) m->pos[1] + 125; gView.z = mz; gView.yaw = sCam.yaw;
        if (off) up = atan2s((s16) ((s32) cosine(up) * 800 >> 15), (s16) ((s32) sine(up) * 800 >> 15) + (s16) off);
        gView.pitch = -up;
        if (!objects_view()) shake();
        return;
    }
    gLevelOnly = 1;
    if (sCam.hold) { sCam.hold--; if (sCam.shorter) { hd = hd * 5 / 8; vd = vd * 5 / 8; } if (sCam.shorter > 1) { hd = hd * 5 / 8; vd = vd * 5 / 8; } }
    else sCam.shorter = 0;
    for (;;) {
        cx = mx + (s16) ((s32) hd * sine(sCam.yaw) >> 15);
        cz = mz + (s16) ((s32) hd * cosine(sCam.yaw) >> 15);
        cy = fy + vd;
        if (!gObjects || hd < 200) break;
        find_floor(cx, cy, cz, &surf);          /* not in a room that is not shown: nearer */
        if (!objects_room_hidden(surf)) break;
        hd = hd * 5 / 8; vd = vd * 5 / 8;
        if (sCam.shorter < 2) sCam.shorter++;
        sCam.hold = 30;         /* it stays near for a while: no jumping to and fro */
    }
    gView.yaw = sCam.yaw;
    /* out of walls, under ceilings, above the ground */
    wall.x = cx; wall.y = cy; wall.z = cz; wall.offsetY = 0.0f; wall.radius = 80.0f;
    if (find_wall_collisions(&wall) > 0) {
        cx = (s16) (s32) wall.x; cz = (s16) (s32) wall.z;
        if (cx - mx > 60 || mx - cx > 60 || cz - mz > 60 || mz - cz > 60) gView.yaw = atan2s(cz - mz, cx - mx);    /* he stays in the middle */
    }
    {
        s16 h = (s16) (s32) find_ceil(cx, fy, cz, &surf);
        s16 top = cy + 300, own = (s16) (s32) m->ceilHeight - 80;
        if (own > fy && top > own) top = own;
        if (surf != NULL) {
            if (cy > h - 60) cy = h - 60;
            if (top > h - 80) top = h - 80;     /* not the floor of the storey above */
        }
        h = (s16) (s32) find_floor(cx, top, cz, &surf);
        if (surf != NULL && cy < h + 140) cy = h + 140;
    }
    gLevelOnly = 0;
    gView.x = cx;
    gView.y = cy;
    gView.z = cz;
    gView.pitch = cy > fy ? angle(cy - fy, hd) : 0;
    if (gShake) shake();
    if (gObjects) objects_view();       /* a cannon comes up, or its lid opens */
#ifdef FUZZ                     /* test/fuzz.sh: any view, from anywhere near by */
    {
        static u32 r = 1;
        static const s16 most[5] = { 511, 255, 511, -1, 0x3FFF };
        s16 q[5];
        int i;
        for (i = 0; i < 5; i++) { r = r * 1103515245UL + 12345; q[i] = (s16) (r >> 16) & most[i]; }
        gView.x += q[0] - 256; gView.y += q[1] - 128; gView.z += q[2] - 256; gView.yaw = q[3]; gView.pitch = q[4] - 0x1000;
    }
#endif
}

#define RAW(f) (*(s32 *) &(f))
void game_pose(void) {
    struct MarioState *m = gMarioState;
    struct GraphNodeObject *g = &gMarioObject->header.gfx;
    gPose.x = (s16) (s32) g->pos[0];
    gPose.y = (s16) (s32) g->pos[1];
    gPose.z = (s16) (s32) g->pos[2];
    gPose.shadow = (s16) (s32) m->floorHeight;
    gPose.pitch = g->angle[0];
    gPose.yaw = g->angle[1];
    gPose.roll = g->angle[2];
    gPose.anim = g->animInfo.animID;
    gPose.frame = g->animInfo.animFrame;
    {
        const struct MarioBodyState *b = m->marioBodyState;
        u16 s = b->modelState;
        gPose.look = (s & 0x200 ? 1 : 0) | (s & 0x100 && (s & 0xFF) < 200 ? 2 : 0) | (b->capState & 1 ? 4 : 0) | (b->capState == MARIO_HAS_WING_CAP_ON ? 8 : 0);
        if (gPose.look & 8 && (gAreaUpdateCounter + (b->wingFlutter ? 2 : 4)) & (b->wingFlutter ? 4 : 8) ? 0 : 1) gPose.look |= gPose.look & 8 ? 16 : 0;
    }
    gPose.grow = 0;
    {   /* squish_mario_model, act_squished, act_bbh_enter_spin */
        u16 wide = RAW(g->scale[0]) >> 8, high = RAW(g->scale[1]) >> 8;
        if (wide && (wide != 256 || high != 256)) { u32 part = ((u32) high << 15) / wide; gPose.grow = wide; gPose.high = part > 32767 ? 32767 : (s16) part; }
    }
    gPose.on = g->animInfo.curAnim != NULL && gPose.anim < 209 && (s16) gPose.frame >= 0 && !(g->node.flags & GRAPH_RENDER_INVISIBLE) && (g->node.flags & GRAPH_RENDER_ACTIVE);
}

#ifdef MORE_TRACE /* for test/play.sh's trace.txt */
void game_trace(void (*word)(u16)) {
    struct MarioState *m = gMarioState;
    u32 v[6]; int i;
    v[0] = m->action; v[1] = *(u32 *) &m->forwardVel; v[2] = *(u32 *) &m->controller->stickMag; v[3] = m->input; v[4] = *(u32 *) &m->pos[1]; v[5] = m->prevAction;
    for (i = 0; i < 6; i++) { word(v[i]); word(v[i] >> 16); }
}
#endif
