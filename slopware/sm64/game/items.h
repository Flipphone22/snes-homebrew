#pragma once
#include <PR/ultratypes.h>
// Where things are, in RAM or in the cartridge; in tools/squeeze.c's order
void unpack_there(u32 where);
extern u8 gBlock;
const u8 *texts(void);           // tools/dialogs.py's, until
void texts_done(void);           // which must come before anything of the level is read
const u8 *there(u32 where);      // what is only read while no level is there, or while one is loaded: tools/pack.py, LOAD
enum { ITEM_GRIDF, ITEM_GRIDW, ITEM_CELLS, ITEM_LIST, ITEM_LISTW, ITEM_OBJS, ITEM_MAPS, ITEM_POLYS, ITEM_SURF, ITEM_SURFW, ITEMS };
extern const u8 *gItems[ITEMS];
void load_items(int level);
void unpack_sky(int k);
