/* What tools/demo/camlib.c needs to know of Mario: compiled as the game is, so that floats are 16.16 */
#include "sm64.h"
#include "game/mario.h"
#include "game/camera.h"
#include "game/level_update.h"
void side(int *v) {
    struct MarioState *m = gMarioState;
    int i;
    for (i = 0; i < 3; i++) { v[i] = *(int *) &m->pos[i]; v[3 + i] = *(int *) &m->vel[i]; v[6 + i] = m->faceAngle[i]; v[9 + i] = m->angleVel[i]; }
    v[12] = m->action; v[13] = m->prevAction; v[14] = *(int *) &m->forwardVel; v[15] = m->flags; v[16] = m->input; v[17] = m->actionTimer; v[18] = m->statusForCamera ? m->statusForCamera->cameraEvent : 0;
    for (i = 0; i < 3; i++) v[19 + i] = m->usedObj ? *(int *) &m->usedObj->header.gfx.pos[i] : 0;
    v[22] = m->actionState; v[23] = m->usedObj ? m->usedObj->oMoveAngleYaw : 0; v[24] = m->health;
}
