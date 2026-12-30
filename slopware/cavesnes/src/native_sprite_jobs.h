#ifndef CS_NATIVE_SPRITE_JOBS_H
#define CS_NATIVE_SPRITE_JOBS_H
/* Draw jobs, shared by the scene renderer (native_sprite_scene.c) and the
 * direct placement of the assembly builds (native_sprite_direct.c). */
#include <stdint.h>
/* DrawJob flip bits above the two flips. */
#define FIXED 0x80u
#define WATER_COVERED 0x40u
#define FLASH_COVERED 0x20u
typedef struct {
    /* tile is a VRAM index for FIXED jobs; asset jobs use it to remember
     * whether their last validated request used both natural dimensions. */
    uint16_t sprite,frame,tile;
    int16_t x,y;
    uint8_t flip,width,height,palette;
} DrawJob;
typedef struct { uint8_t start,count,priority; } DrawGroup;
/* One hardware object of the flattened scene. */
typedef struct {
    uint16_t block,tile;
    int16_t x,y;
    uint8_t properties,large,job;
} ScenePart;
#endif
