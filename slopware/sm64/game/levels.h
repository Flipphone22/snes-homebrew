#ifndef HARNESS_LEVELS_H
#define HARNESS_LEVELS_H
#include <PR/ultratypes.h>
#include "types.h"
// What sm64-gba's levels.h has, with the number of the level in place of its collision
struct HarnessLevel {
    const char *name;
    const Collision *collision;
    s16 spawnPos[3];
    s16 spawnYawDegrees;
    s16 terrainType;
};
extern const struct HarnessLevel gHarnessLevels[];
extern const s32 gNumHarnessLevels;
void collision_level(int level);
#endif
