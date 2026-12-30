#ifndef CS_NATIVE_SPRITE_DIRECT_H
#define CS_NATIVE_SPRITE_DIRECT_H
/* Direct sprite placement (port/native/direct_hotspots.S), used by the scene
 * renderer in the assembly builds. */
#include <stdint.h>
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* Start a scene; it may be placed directly unless a mode forbids it. */
void cs_direct_begin(uint8_t allowed);
/* Nothing is collected: the last scene still waits for the screen. */
void cs_direct_hold(void);
/* The palettes in the hardware changed: forget where each sprite's colors are. */
void cs_direct_palettes_changed(void);
/* Finish the OAM buffer from the staged objects. 0: the scene must be built
 * from its jobs instead. shown: objects in the OAM buffer. */
uint8_t cs_direct_prepare(uint16_t *shown);
/* The scene renderer takes over the collected jobs: restore their group list
 * and forget the staged objects. */
void cs_direct_abandon(void);
/* Finds palettes for the count sprites of the scene and sets their
 * cs_direct_slots. 0: six palettes cannot hold them. */
uint8_t cs_direct_assign_palettes(uint16_t *sprites,uint8_t count);
/* The kinds of actors remembered in cs_modal_work are overwritten, or their
 * art or colors changed: start again with the next scene that may use them. */
void cs_direct_kinds_lost(void);
void cs_direct_keep_kinds(void);
extern uint8_t cs_direct_slots[];
extern uint8_t cs_direct_open;
/* Tile memory by 16x16 cells, for cs_obj_cache_load: see direct_hotspots.S. */
void cs_direct_mark_cells(uint16_t shown_end);
uint16_t cs_direct_unused_cell(void);
extern uint8_t cs_direct_cells_marked;
extern uint16_t cs_direct_cell_cursor;
/* Protect the art of the OAM buffer's objects before offset end. */
void cs_direct_pin_shown(uint16_t end);
#else
static inline void cs_direct_kinds_lost(void) {}
#endif
#endif
