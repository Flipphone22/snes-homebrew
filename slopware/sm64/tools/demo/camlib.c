/* The original's camera.c (as it is, with floats) beside the PC's copy of this game: tools/demos.sh. Only to know which way "up" on the stick was in the demos' recordings */
#include <PR/ultratypes.h>
#include "sm64.h"
#include "types.h"
#include "surface_terrains.h"
#include "level_misc_macros.h"
#include "macro_presets.h"
#include "special_presets.h"
#include "level_table.h"
#include "engine/surface_load.h"
#include "game/area.h"
#include "game/camera.h"
#include "game/game_init.h"
#include "game/level_update.h"
#include "game/mario.h"
#include "game/memory.h"
#include "game/object_list_processor.h"
#include "levels/bowser_1/areas/1/collision.inc.c"
#include "levels/wf/areas/1/collision.inc.c"
#include "levels/ccm/areas/1/collision.inc.c"
#include "levels/ccm/areas/2/collision.inc.c"
#include "levels/bbh/areas/1/collision.inc.c"
#include "levels/jrb/areas/1/collision.inc.c"
#include "levels/hmc/areas/1/collision.inc.c"
#include "levels/pss/areas/1/collision.inc.c"
struct MarioState gMarioStates[1];
static struct Area sArea;
static struct Camera sCam;
static struct Object sObj, sUsed;
s16 gCurrActNum = 1, gCurrCourseNum;
struct DemoInput *gCurrDemoInput; static struct DemoInput sDemo;
struct Controller *gPlayer2Controller;
struct Painting *gRipplingPainting;
u32 save_file_get_star_flags(s32 a, s32 b) { return 0; }
f32 random_float(void) { return .5f; }
static const struct { s16 level; const Collision *c; s16 mode, x, y, z, terrain; } kLevels[] = { /* geo.inc.c: GEO_CAMERA */
    { LEVEL_BOWSER_1, bowser_1_seg7_collision_level, 11, 0, 0, 0, TERRAIN_STONE }, { LEVEL_WF, wf_seg7_collision_070102D8, 1, 0, 2000, 0, TERRAIN_STONE }, { LEVEL_CCM, ccm_seg7_area_1_collision, 1, 0, 0, 0, TERRAIN_SNOW },
    { LEVEL_BBH, bbh_seg7_collision_level, 4, 0, 0, 0, TERRAIN_SPOOKY }, { LEVEL_JRB, jrb_seg7_area_1_collision, 16, 0, 0, 0, TERRAIN_WATER }, { LEVEL_HMC, hmc_seg7_collision_level, 16, 0, 0, 0, TERRAIN_STONE },
    { LEVEL_PSS, pss_seg7_collision, 9, 0, 0, 0, TERRAIN_SLIDE } };
static void sync(const int *v) { /* tools/demo/side.c */
    struct MarioState *m = &gMarioStates[0];
    struct PlayerCameraState *s = &gPlayerCameraState[0];
    int i;
    for (i = 0; i < 3; i++) { m->pos[i] = v[i] / 65536.0f; m->vel[i] = v[3 + i] / 65536.0f; m->faceAngle[i] = v[6 + i]; m->angleVel[i] = v[9 + i]; s->pos[i] = m->pos[i]; s->faceAngle[i] = m->faceAngle[i]; s->headRotation[i] = 0; sObj.header.gfx.pos[i] = m->pos[i]; sObj.header.gfx.angle[i] = m->faceAngle[i]; sUsed.header.gfx.pos[i] = v[19 + i] / 65536.0f; (&sUsed.oPosX)[i] = v[19 + i] / 65536.0f; }
    m->action = s->action = v[12]; m->prevAction = v[13]; m->forwardVel = v[14] / 65536.0f; m->flags = v[15]; m->input = v[16]; m->actionTimer = v[17]; s->cameraEvent = v[18]; m->actionState = v[22];
    m->floorHeight = find_floor(m->pos[0], m->pos[1] + 80.0f, m->pos[2], &m->floor);
    m->ceilHeight = find_ceil(m->pos[0], m->floorHeight + 80.0f, m->pos[2], &m->ceil);
    m->waterLevel = find_water_level(m->pos[0], m->pos[2]);
    m->marioObj = &sObj; m->usedObj = &sUsed; s->usedObj = &sUsed; m->area = &sArea; m->statusForCamera = s; m->controller = gPlayer1Controller; m->health = 0x880;
    sUsed.oFaceAngleYaw = sUsed.oMoveAngleYaw = v[23];
}
static int sWas;
void start(int k, const int *v) {
    alloc_surface_pools();
    load_area_terrain(0, (TerrainData *) kLevels[k].c, NULL, NULL);
    sArea.index = 1; sArea.terrainType = kLevels[k].terrain; sArea.camera = &sCam; gCurrentArea = &sArea; gCurrAreaIndex = 1; gCurrLevelNum = kLevels[k].level; gCurrDemoInput = &sDemo;
    gPlayer1Controller = &gControllers[0]; gPlayer2Controller = &gControllers[1]; gMarioObject = &sObj; gCurrentObject = &sObj;
    sCam.mode = sCam.defMode = kLevels[k].mode; sCam.areaCenX = kLevels[k].x; sCam.areaCenY = kLevels[k].y; sCam.areaCenZ = kLevels[k].z; sCam.pos[1] = 2000; sCam.pos[2] = 6000; sCam.yaw = 0;
    gCamera = &sCam; sync(v); sWas = 0;
    reset_camera(&sCam);
}
int step(const int *v, int *mode) { /* the game's step is over: which way it looks for the next one */
    struct MarioState *m = &gMarioStates[0];
    sync(v); gGlobalTimer++;
    if ((m->action & ACT_GROUP_MASK) == ACT_GROUP_SUBMERGED) { /* mario.c, set_submerged_cam_preset_and_spawn_bubbles */
        f32 below = (f32) (m->waterLevel - 80) - m->pos[1];
        if (m->action & ACT_FLAG_METAL_WATER) { if (sCam.mode != CAMERA_MODE_CLOSE) set_camera_mode(&sCam, CAMERA_MODE_CLOSE, 1); }
        else {
            if (below > 800.0f && sCam.mode != CAMERA_MODE_BEHIND_MARIO) set_camera_mode(&sCam, CAMERA_MODE_BEHIND_MARIO, 1);
            if (below < 400.0f && sCam.mode != CAMERA_MODE_WATER_SURFACE) set_camera_mode(&sCam, CAMERA_MODE_WATER_SURFACE, 1);
        }
        sWas = 1;
    } else if (sWas) { sWas = 0; set_camera_mode(&sCam, sCam.defMode, 1); }
    update_camera(&sCam);
    *mode = sCam.mode | sCam.cutscene << 8;
    return (u16) sCam.yaw;
}
