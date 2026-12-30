/* ref K RAW OUT: demo K with the original's own code only, floats and all, but without any objects: where he should be in each step */
#include "camlib.c"
#include "game/object_list_processor.h"
void adjust_analog_stick(struct Controller *controller); void copy_mario_state_to_object(void); void mario_anim_render_step(struct Object *marioObj); void setup_dma_table_list(struct DmaHandlerList *list, void *srcAddr, void *buffer);
int raw_read(const char *name, unsigned char *to); void raw_out(const char *name, int t, const int *v);
static const s16 kAt[7][4] = { { 0, 307, 0, 180 }, { 2600, 256, 5120, 90 }, { -1512, 2560, -2305, 140 }, { 666, -204, 5350, 180 }, { -6750, 1126, 1482, 90 }, { -7152, 2161, 7181, 135 }, { 5632, 6451, -5631, 270 } };
static u8 sAnims[0x4000] __attribute__((aligned(16)));
int ref(int k, const char *in, const char *out) {
    static unsigned char d[30000]; const unsigned char *p = d; int t, i, left = 0, v[8]; s8 x = 0, y = 0; u8 b = 0; struct Controller *c;
    raw_read(in, d);
    alloc_surface_pools(); load_area_terrain(0, (TerrainData *) kLevels[k].c, NULL, NULL);
    sArea.index = 1; sArea.terrainType = kLevels[k].terrain; sArea.camera = &sCam; gCurrentArea = &sArea; gCurrAreaIndex = 1; gCurrLevelNum = kLevels[k].level; gCurrDemoInput = &sDemo; gCamera = &sCam;
    gMarioSpawnInfo = &gPlayerSpawnInfos[0]; gMarioSpawnInfo->areaIndex = 1;
    for (i = 0; i < 3; i++) { gMarioSpawnInfo->startPos[i] = kAt[k][i]; gMarioSpawnInfo->startAngle[i] = 0; }
    gMarioSpawnInfo->startAngle[1] = kAt[k][3] * 0x8000 / 180;
    sObj.header.gfx.node.flags = GRAPH_RENDER_ACTIVE | GRAPH_RENDER_HAS_ANIMATION; sObj.header.gfx.areaIndex = sObj.header.gfx.activeAreaIndex = 1;
    gMarioObject = gCurrentObject = &sObj; setup_dma_table_list(&gMarioAnimsBuf, (void *) &gMarioAnims, sAnims);
    gMarioState = &gMarioStates[0]; gPlayer1Controller = &gControllers[0]; gPlayer2Controller = &gControllers[1]; gCurrSaveFileNum = 1;
    init_mario_from_save_file(); init_mario();
    sCam.mode = sCam.defMode = kLevels[k].mode; sCam.areaCenX = kLevels[k].x; sCam.areaCenY = kLevels[k].y; sCam.areaCenZ = kLevels[k].z; sCam.pos[1] = 2000; sCam.pos[2] = 6000;
    reset_camera(&sCam); set_mario_action(gMarioState, ACT_IDLE, 0); c = gPlayer1Controller;
    for (t = 0; ; t++) {
        struct MarioState *m = gMarioState; u16 buttons;
        if (!left) { u8 q = *p++; left = 1; if (q != 0x88) { x += (s8) q >> 4; y += (s8) (u8) (q << 4) >> 4; } else { left = p[0]; x = p[1]; y = p[2]; b = p[3]; p += 4; if (!left) break; } }
        left--; buttons = (b & 0xF0) << 8;
        c->rawStickX = x; c->rawStickY = y; c->buttonPressed = buttons & (buttons ^ c->buttonDown); c->buttonDown = buttons; adjust_analog_stick(c);
        gGlobalTimer++; gAreaUpdateCounter++; gCurrentObject = gMarioObject;
        gCurrentObject->oMarioParticleFlags = execute_mario_action(gCurrentObject); copy_mario_state_to_object(); mario_anim_render_step(gMarioObject);
        if ((m->action & ACT_GROUP_MASK) == ACT_GROUP_SUBMERGED) { f32 below = (f32) (m->waterLevel - 80) - m->pos[1]; if (below > 800.0f && sCam.mode != CAMERA_MODE_BEHIND_MARIO) set_camera_mode(&sCam, CAMERA_MODE_BEHIND_MARIO, 1); if (below < 400.0f && sCam.mode != CAMERA_MODE_WATER_SURFACE) set_camera_mode(&sCam, CAMERA_MODE_WATER_SURFACE, 1); sWas = 1; }
        else if (sWas) { sWas = 0; set_camera_mode(&sCam, sCam.defMode, 1); }
        update_camera(&sCam);
        for (i = 0; i < 3; i++) v[i] = m->pos[i]; v[3] = m->action; v[4] = m->health; v[5] = (u16) sCam.yaw; v[6] = (u16) m->faceAngle[1]; v[7] = m->forwardVel; raw_out(out, t, v);
    }
    return t;
}
