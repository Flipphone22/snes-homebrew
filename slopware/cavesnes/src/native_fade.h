#ifndef CS_NATIVE_FADE_H
#define CS_NATIVE_FADE_H
#include <stdint.h>
#define CS_FADE_WIDTH 16
#define CS_FADE_HEIGHT 14
extern uint8_t cs_fade_mode,cs_fade_direction,cs_fade_count,cs_fade_held;
extern uint8_t cs_fade_pending,cs_fade_advanced;
extern uint16_t cs_fade_commits;
/* Set by every other writer of the text map (console text and clears, the
 * dialogue map and its inventory overlay): the wipe must be written again. */
extern uint8_t cs_fade_map_stale;
extern const uint8_t cs_fade_tiles[1024];
void cs_fade_init(void);
void cs_fade_cancel(void);
void cs_fade_begin(uint8_t mode,uint8_t direction);
void cs_fade_update(void);
uint8_t cs_fade_frame(uint8_t x,uint8_t y);
void cs_fade_prepare_map(uint16_t *map);
void cs_fade_inventory_palette(uint8_t inventory);
void cs_fade_committed(void);
/* The wipe's block loop in assembly (entity_hotspots.S) on the text map;
 * without --asm-hotspots the C loop in cs_fade_prepare_map runs. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
void cs_fade_blocks_asm(void);
void cs_fade_rows_asm(void);
void cs_fade_columns_asm(void);
/* Directions 0 and 2 move sideways, 1 and 3 up or down, 4 is the diamond. */
#define CS_FADE_BLOCKS() ((cs_dialog_active||cs_fade_direction>3?cs_fade_blocks_asm(): \
    cs_fade_direction&1?cs_fade_rows_asm():cs_fade_columns_asm()),1)
#else
#define CS_FADE_BLOCKS() 0
#endif
#endif
