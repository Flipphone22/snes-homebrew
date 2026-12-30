/* Source teleporter behavior with original-slot identity retained through
 * list compaction. All graphics use the normal bounded native OBJ planner. */
#ifdef CS_NATIVE65816
#include "common.h"
#include "native_teleport.h"
#include "native_sprite_data.h"
#include "native_sprite_scene.h"
#include "system.h"
#include "tsc.h"
extern uint16_t bossHealth;
uint8_t cs_teleport_slots[8];
void cs_teleport_build(void) {
    uint8_t slot;
    teleMenuSlotCount=0;
    for(slot=0;slot<8;slot++)if(teleportEvent[slot]) {
        cs_teleport_slots[teleMenuSlotCount]=slot;
        teleMenuEvent[teleMenuSlotCount++]=teleportEvent[slot];
    }
    if(teleMenuSelection>=teleMenuSlotCount)teleMenuSelection=0;
    bossHealth=0;
}
uint16_t cs_teleport_name_event(void) {
    if(!teleMenuSlotCount || teleMenuSelection>=teleMenuSlotCount)return 1000;
    return 1000u+cs_teleport_slots[teleMenuSelection];
}
void cs_teleport_move(int8_t direction) {
    if(!teleMenuSlotCount){teleMenuSelection=0;return;}
    if(direction<0)teleMenuSelection=teleMenuSelection?teleMenuSelection-1:teleMenuSlotCount-1;
    else teleMenuSelection=teleMenuSelection+1<teleMenuSlotCount?teleMenuSelection+1:0;
    bossHealth=0;
}
static void sprite(uint16_t id,uint16_t frame,int16_t x,int16_t y) {
    cs_native_sprite_frame(id,cs_native_sprites[id].first+frame,x,y,0,0,0);
}
void cs_teleport_draw(void) {
    uint8_t i;
    int16_t x;
    if(!teleMenuActive || tscState!=TSC_TELEMENU || !teleMenuSlotCount)return;
    x=SCREEN_HALF_W-(int16_t)teleMenuSlotCount*20;
    cs_native_sprite_group_begin(3);
    sprite(cfg_language==LANG_JA?CS_SPR_MenuWarpJ:CS_SPR_MenuWarpE,0,SCREEN_HALF_W-32,32);
    for(i=0;i<teleMenuSlotCount;i++) {
        uint8_t slot=cs_teleport_slots[i];
        /* Stock scripts define slots1..5 and their matching source art.
           Report malformed/extended slots rather than indexing past the PNG. */
        if(slot<1 || slot>5){++cs_native_sprite_missing;continue;}
        sprite(CS_SPR_TeleMenu,slot-1+((i==teleMenuSelection&&bossHealth)?5:0),x+(int16_t)i*40,48);
    }
    cs_native_sprite_group_end();
}
#endif
