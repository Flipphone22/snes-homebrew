#include "native_sheet_routes.h"
#include "native_fill.h"
#include <string.h>
CSNativeSheet cs_native_sheets[CS_NATIVE_SHEET_COUNT];
uint16_t cs_native_route_errors;
void cs_native_sheets_clear(void) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
    fill_words((uint16_t *)cs_native_sheets,0,sizeof(cs_native_sheets)/2);
#else
    memset(cs_native_sheets,0,sizeof(cs_native_sheets));
#endif
}
uint8_t cs_native_sheet_id(uint8_t sid) {
    return sid<CS_NATIVE_SHEET_COUNT && cs_native_sheets[sid].sprite ? sid : NOSHEET;
}

void cs_native_route_set(uint8_t id,uint16_t sprite,uint8_t count,const uint16_t *offsets) {
    uint8_t i;uint16_t total;
    if(id>=CS_NATIVE_SHEET_COUNT || !sprite || sprite>=CS_NATIVE_SPRITE_COUNT || !count || count>16) {
        ++cs_native_route_errors;return;
    }
    total=(uint16_t)cs_native_sprites[sprite].frames*cs_native_sprites[sprite].animations;
    for(i=0;i<count;i++) if(offsets[i]>=total) {++cs_native_route_errors;return;}
    cs_native_sheets[id].sprite=sprite;cs_native_sheets[id].count=count;cs_native_sheets[id].offsets=offsets;
}
uint8_t cs_native_sheet_frame(uint8_t sheet,uint8_t frame,CSNativeVisual *out) {
    const CSNativeSheet *route;
    if(sheet>=CS_NATIVE_SHEET_COUNT) return CS_VISUAL_MISSING;
    route=&cs_native_sheets[sheet];
    if(!route->sprite || frame>=route->count) return CS_VISUAL_MISSING;
    out->sprite=route->sprite;
    out->frame=cs_native_sprites[route->sprite].first+route->offsets[frame];
    return CS_VISUAL_FRAME;
}
uint8_t cs_native_npc_frame(uint16_t type,uint8_t frame,CSNativeVisual *out) {
    uint16_t sprite;
    if(type>=409) return CS_VISUAL_MISSING;
    if(!cs_native_npc_visible[type]) return CS_VISUAL_INVISIBLE;
    sprite=cs_native_npc_sprites[type];
    if(sprite) {
        if(frame>=cs_native_sprites[sprite].frames) return CS_VISUAL_MISSING;
        out->sprite=sprite;out->frame=cs_native_sprites[sprite].first+frame;
        return CS_VISUAL_FRAME;
    }
    if(cs_native_npc_sheets[type]!=NOSHEET) return cs_native_sheet_frame(cs_native_npc_sheets[type],frame,out);
    return CS_VISUAL_SPECIAL;
}
