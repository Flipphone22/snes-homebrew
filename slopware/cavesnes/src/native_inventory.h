#ifndef CS_NATIVE_INVENTORY_H
#define CS_NATIVE_INVENTORY_H
#include <stdint.h>
extern uint8_t cs_inventory_active,cs_inventory_presented;
extern int8_t selectedItem;
extern const uint8_t cs_inventory_glyphs[288],cs_inventory_window[];
extern const uint16_t cs_inventory_palette[4];
void cs_inventory_init(void);
void cs_inventory_map(uint16_t *map);
void cs_inventory_draw(void);
void cs_inventory_titles_presented(void);
void cs_inventory_prepare_window(void);
void cs_inventory_commit(void);
void cs_inventory_begin_transition(void);
void cs_inventory_finish_transition(void);
#endif
