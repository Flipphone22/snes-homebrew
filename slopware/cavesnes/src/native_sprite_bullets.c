/* Keep the upstream weapon routines' individual sprite submissions, positions,
 * and flips. Translate their logical tile offsets into native frame routes. */
#include "native_sprite_bullets.h"
#include "weapon.h"
#include "vdp.h"
#include "native_sheet_routes.h"
#include "native_sprite_scene.h"

static const Bullet *current_bullet;
void cs_native_bullet_begin(const Bullet *bullet) {
    current_bullet=bullet;
    cs_native_sprite_group_begin_world(3);
}
void cs_native_bullet_end(void) {
    cs_native_sprite_group_end();
    current_bullet=0;
}
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The shots of a stream look alike, update after update. The picture found for
 * one is kept for the next; a second place is for the tail of a long shot, whose
 * tile number is 4 higher. */
typedef struct {
    uint16_t attr,base,sprite,frame;
    uint8_t type;
} BulletLook;
static __attribute__((section(".mos.far.bss.bullets"))) BulletLook looks[2];
extern void cs_direct_frame(uint16_t sprite,uint16_t frame,int16_t x,int16_t y,uint8_t flip,uint8_t width,uint8_t height);
/* Types whose picture depends on nothing but the sprite's attributes. */
static uint8_t plain_look(uint8_t type) {
    return type==WEAPON_POLARSTAR||type==WEAPON_FIREBALL||type==WEAPON_MACHINEGUN||
        type==WEAPON_SPUR||type==WEAPON_SPUR_TAIL||type==WEAPON_SNAKE;
}
#endif
void cs_native_bullet_sprite(const VDPSprite *sprite) {
    const Bullet *b=current_bullet;
    CSNativeVisual visual;
    uint16_t base,offset;
    uint8_t sheet,stride=4,frame,width=0,height=0;
    if(!b) return;
    base=sheets[b->sheet].index;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    BulletLook *look=&looks[(sprite->attr>>2)&1];
    if(look->type==b->type&&look->attr==sprite->attr&&look->base==base) {
        cs_direct_frame(look->sprite,look->frame,sprite->x-128,sprite->y-128,(sprite->attr>>11)&3,0,0);
        return;
    }
#endif
    switch(b->type) {
    case WEAPON_SNAKE: sheet=SHEET_SNAKE;break;
    case WEAPON_POLARSTAR: sheet=SHEET_PSTAR;break;
    case WEAPON_FIREBALL: sheet=SHEET_FBALL;break;
    case WEAPON_MACHINEGUN: sheet=SHEET_MGUN;break;
    case WEAPON_MISSILE: case WEAPON_SUPERMISSILE: sheet=SHEET_MISSL;break;
    case WEAPON_BUBBLER: sheet=SHEET_BUBB;stride=1;break;
    case WEAPON_BLADE:
        sheet=SHEET_BLADE;stride=9;
        if(b->level==1) {width=16;height=16;}
        break;
    case WEAPON_BLADE_SLASH: sheet=SHEET_BLADES;base=TILE_SLASHINDEX;break;
    case WEAPON_NEMESIS:
        stride=6;
        if(b->dir==UP || b->dir==DOWN) {sheet=SHEET_NEMESV;base=TILE_NEMINDEX;}
        else sheet=SHEET_NEMES;
        break;
    case WEAPON_SPUR: case WEAPON_SPUR_TAIL: sheet=SHEET_SPUR;break;
    default: goto missing;
    }
    offset=((sprite->attr&TILE_INDEX_MASK)-base)&TILE_INDEX_MASK;
    if(offset%stride || offset/stride>255) goto missing;
    frame=offset/stride;
    if(cs_native_sheet_frame(sheet,frame,&visual)!=CS_VISUAL_FRAME) goto missing;
    if(b->type==WEAPON_BLADE && b->level==3) {
        if(b->native_frame>=cs_native_sprites[visual.sprite].frames) goto missing;
        visual.frame=cs_native_sprites[visual.sprite].first+b->native_frame;
    }
#ifdef CS_NATIVE_ASM_HOTSPOTS
    if(plain_look(b->type)&&visual.sprite!=CS_SPR_Boomflash) {
        look->type=b->type;look->attr=sprite->attr;look->base=base;
        look->sprite=visual.sprite;look->frame=visual.frame;
    }
#endif
    cs_native_sprite_frame(visual.sprite,visual.frame,sprite->x-128,sprite->y-128,
                          (sprite->attr>>11)&3,width,height);
    return;
missing:
    ++cs_native_sprite_missing;
    cs_native_sprite_last_type=0x8000|b->type;
}
