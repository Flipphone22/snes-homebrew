#ifndef CS_NATIVE_SHEET_ROUTES_H
#define CS_NATIVE_SHEET_ROUTES_H
#include "common.h"
#include "sheet.h"
#include "weapon.h"
#include "native_sprite_data.h"
enum { CS_SHEET_CLOUD1=SHEET_WSTAR+1,CS_SHEET_CLOUD2,CS_SHEET_CLOUD3,CS_SHEET_CLOUD4,CS_NATIVE_SHEET_COUNT };
typedef struct { uint16_t sprite; uint8_t count,reserved; const uint16_t *offsets; } CSNativeSheet;
typedef struct { uint16_t sprite,frame; } CSNativeVisual;
enum { CS_VISUAL_INVISIBLE=0,CS_VISUAL_FRAME=1,CS_VISUAL_SPECIAL=2,CS_VISUAL_MISSING=3 };
extern CSNativeSheet cs_native_sheets[CS_NATIVE_SHEET_COUNT];
extern const uint16_t cs_native_npc_sprites[409];
extern const uint8_t cs_native_npc_visible[409];
extern const uint8_t cs_native_npc_sheets[409];
extern uint16_t cs_native_route_errors;
void cs_native_route_set(uint8_t id,uint16_t sprite,uint8_t count,const uint16_t *offsets);
void cs_native_sheets_clear(void);
void cs_native_sheets_load_stage(uint16_t sid,uint8_t init_base,uint8_t init_tiloc);
void cs_native_sheets_load_weapon(const Weapon *w);
void cs_native_sheets_refresh_weapon(const Weapon *w);
uint8_t cs_native_sheet_frame(uint8_t sheet,uint8_t frame,CSNativeVisual *out);
uint8_t cs_native_npc_frame(uint16_t type,uint8_t frame,CSNativeVisual *out);
#endif
