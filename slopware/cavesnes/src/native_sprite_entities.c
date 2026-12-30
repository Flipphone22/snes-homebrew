#include "common.h"
#include "entity.h"
#include "npc.h"
#include "native_sheet_routes.h"
#include "native_sprite_scene.h"
#include "vdp.h"
#ifdef CS_NATIVE65816
#include "native_credits.h"
#endif

void cs_native_sprite_entity_init(Entity *e) {
    /* These parts have native art but no imported VDP frame metadata.
     * Retain one logical attribute record for the original AI palette loop;
     * native geometry and OAM counts still come from the generated assets. */
    if((e->type==OBJ_UDCORE_FRONT||e->type==OBJ_UDCORE_BACK)&&!e->sprite_count) {
        e->sprite_count=1;
        e->sprite[0].attr=TILE_ATTR(PAL2,0,0,0,0);
    }
}

static void asset(uint16_t sprite,uint8_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height) {
    cs_native_sprite_frame(sprite,cs_native_sprites[sprite].first+frame,x,y,flip,width,height);
}
/* Keep uncommon multipart geometry out of the ordinary actor's register
 * allocation. This is the same C renderer; only these cases take the call. */
static __attribute__((noinline)) void draw_special_entity(const Entity *e,int16_t x,int16_t y,uint8_t flip) {
    CSNativeVisual visual;uint8_t status;
    if(e->type==OBJ_X_TREAD) {
        if(cs_native_sheet_frame(SHEET_XTREAD,e->frame,&visual)==CS_VISUAL_FRAME)
            cs_native_sprite_frame(visual.sprite,visual.frame,x-e->display_box.left,y-e->display_box.top,e->y<0x18000L?2:0,0,0);
        else {++cs_native_sprite_missing;cs_native_sprite_last_type=e->type;}
    } else if(e->type==360+BOSS_MONSTERX) {
        asset(CS_SPR_XBody,0,x-64,y-40,0,32,32);
        asset(CS_SPR_XBody,0,x+32,y-40,1,32,32);
        asset(CS_SPR_XBody,0,x-64,y+8,2,32,32);
        asset(CS_SPR_XBody,0,x+32,y+8,3,32,32);
    } else if(e->type==OBJ_MINICORE) {
        asset(e->grounded?CS_SPR_MiniCore2:CS_SPR_MiniCore1,0,x-28,y-20,0,0,0);
        asset(CS_SPR_MiniCore3,0,x+4,y-20,0,0,0);
        asset(CS_SPR_MiniCore4,0,x-28,y+12,0,0,0);
        asset(CS_SPR_MiniCore5,0,x+4,y+12,0,0,0);
    } else if(e->type>=OBJ_CLOUD && e->type<=OBJ_CLOUD4) {
        uint8_t sheet=CS_SHEET_CLOUD1+(e->type-OBJ_CLOUD),i;
        uint8_t columns=e->type==OBJ_CLOUD?6:e->type==OBJ_CLOUD4?1:3;
        uint8_t size=e->type==OBJ_CLOUD3?24:32;
        for(i=0;i<cs_native_sheets[sheet].count;i++) if(cs_native_sheet_frame(sheet,i,&visual)==CS_VISUAL_FRAME)
            cs_native_sprite_frame(visual.sprite,visual.frame,x-e->display_box.left+(i%columns)*size,
                y-e->display_box.top+(i/columns)*size,0,0,0);
    } else if(e->type==OBJ_THE_CAST) {
        uint16_t type=cs_native_cast_type((uint8_t)e->id);
        status=cs_native_npc_frame(type,e->frame,&visual);
        if(status==CS_VISUAL_FRAME) {
            const CSNativeSprite *s=&cs_native_sprites[visual.sprite];
            cs_native_sprite_frame(visual.sprite,visual.frame,flip?x+e->display_box.left-s->width:x-e->display_box.left,
                y-e->display_box.top,flip,0,0);
        } else {++cs_native_sprite_missing;cs_native_sprite_last_type=e->type;}
    } else if(e->type==360+BOSS_CORE || e->type==360+BOSS_SISTERS || e->type==OBJ_BALLOS_BONE_SPAWNER) {
        /* Controllers/spawners; their separate parts are the visible objects. */
    }
}
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* port/native/entity_hotspots.S provides cs_native_sprite_entity: it submits
 * an ordinary retained actor itself and passes every other case here. */
__attribute__((noinline)) void cs_native_sprite_entity_c(const Entity *e,int16_t x,int16_t y) {
#else
__attribute__((always_inline)) void cs_native_sprite_entity(const Entity *e,int16_t x,int16_t y) {
#endif
    CSNativeVisual visual;uint8_t status,flip=e->dir&1;
#ifdef CS_NATIVE65816
    /* Exact lower-layer composites retain the source PXE painter order. The
       leftmost bed stays OBJ because it crosses the credits BG window. */
    if(cs_credits_infirmary){
        if(e->type==OBJ_BALROG_MEDIC&&e->x==pixel_to_sub(264)&&e->y==pixel_to_sub(196)&&e->frame<2)return;
        if(e->type==OBJ_BED&&e->frame==0&&!e->dir&&e->y==pixel_to_sub(200)&&
           (e->x==pixel_to_sub(200)||e->x==pixel_to_sub(232)||e->x==pixel_to_sub(296)))return;
    }
#endif
    cs_native_sprite_group_begin(2);
    switch(e->type) {
    case OBJ_X_TREAD:case 360+BOSS_MONSTERX:case OBJ_MINICORE:
    case OBJ_CLOUD:case OBJ_CLOUD+1:case OBJ_CLOUD+2:case OBJ_CLOUD4:
    case OBJ_THE_CAST:case 360+BOSS_CORE:case 360+BOSS_SISTERS:case OBJ_BALLOS_BONE_SPAWNER:
        draw_special_entity(e,x,y,flip);break;
    default: {
        /* GBA/MD draw Ironhead's small bricks (frame 255) straight from VRAM
           tiles; here the same source art is a 16x16 view chosen by the AI. */
        if(e->type==OBJ_IRONH_BRICK && e->frame==255) {
            asset(CS_SPR_IronhBlkSmall,e->animtime&3,x-e->display_box.left,y-e->display_box.top,0,0,0);break;
        }
        if(e->type==OBJ_XP && (e->flags&NPC_OPTION2)) status=cs_native_sheet_frame(SHEET_ENERGYL,e->frame,&visual);
        else status=cs_native_npc_frame(e->type,e->frame,&visual);
        if(status==CS_VISUAL_FRAME) {
            if((e->type==OBJ_UDCORE_FRONT||e->type==OBJ_UDCORE_BACK)&&((e->sprite[0].attr>>13)&3)==PAL3){
                uint16_t original=visual.sprite;
                visual.sprite=e->type==OBJ_UDCORE_FRONT?CS_SPR_UCoreFrontHurt:CS_SPR_UCoreBackHurt;
                visual.frame=cs_native_sprites[visual.sprite].first+(visual.frame-cs_native_sprites[original].first);
            }
            const CSNativeSprite *s=&cs_native_sprites[visual.sprite];
            flip|=((e->sprite[0].attr>>12)&1)<<1;
            cs_native_sprite_frame(visual.sprite,visual.frame,(flip&1)?x+e->display_box.left-s->width:x-e->display_box.left,
                y-e->display_box.top,flip,0,0);
            if(cs_native_npc_sheets[e->type]==SHEET_MUCORE) {
                asset(CS_SPR_MUCoreBack,e->frame>>1,x+16,y-16,0,0,0);
                asset(CS_SPR_MUCoreBottom,e->frame>>1,x-8,y+16,0,0,0);
            }
        } else if(status==CS_VISUAL_MISSING || status==CS_VISUAL_SPECIAL) {++cs_native_sprite_missing;cs_native_sprite_last_type=e->type;}
    } break;
    }
    cs_native_sprite_group_end();
}
