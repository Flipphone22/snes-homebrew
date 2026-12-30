/* Particle state machines adapted from pinned GBA effect.c. Platform tile
 * uploads and sprite submission are replaced by native shared-art routes. */
#include "common.h"
#include "native_present.h"
#include "camera.h"
#include "entity.h"
#include "player.h"
#include "sheet.h"
#include "tables.h"
#include "vdp.h"
#include "effect.h"
#include "native_sheet_routes.h"
#include "native_sprite_scene.h"
#include <string.h>

typedef struct {
    VDPSprite sprite;
    uint8_t type,ttl,timer,timer2;
    int16_t x,y;
    int8_t x_speed,y_speed;
    uint8_t digit_count;
} Effect;
Effect effSmoke[MAX_SMOKE];     /* also in direct_hotspots.S */
static Effect effMisc[MAX_MISC];
/* Position and speed of each smoke puff, in sub-pixels. */
typedef struct {
    int32_t x,y;
    int16_t x_speed,y_speed;
} SmokeMotion;
SmokeMotion smokeMotion[MAX_SMOKE];
/* speed*20/21 is speed-SMOKE_DRAG(speed); a puff starts below 0x600. */
#define SMOKE_DRAG(n) (((n)+20)/21)
#define DRAG_4(n) SMOKE_DRAG(n),SMOKE_DRAG((n)+1),SMOKE_DRAG((n)+2),SMOKE_DRAG((n)+3)
#define DRAG_16(n) DRAG_4(n),DRAG_4((n)+4),DRAG_4((n)+8),DRAG_4((n)+12)
#define DRAG_64(n) DRAG_16(n),DRAG_16((n)+16),DRAG_16((n)+32),DRAG_16((n)+48)
#define DRAG_256(n) DRAG_64(n),DRAG_64((n)+64),DRAG_64((n)+128),DRAG_64((n)+192)
const uint8_t smoke_drag[0x600]={
    DRAG_256(0),DRAG_256(0x100),DRAG_256(0x200),DRAG_256(0x300),DRAG_256(0x400),DRAG_256(0x500)
};
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* port/native/direct_hotspots.S */
extern void cs_smoke_update_asm(uint16_t end,int16_t left,int16_t top,uint16_t sprite);
extern uint16_t cs_direct_row(uint16_t count,uint16_t first,uint16_t sprite,int16_t x,int16_t y,const uint8_t *pictures);
_Static_assert(sizeof(Effect)==21&&__builtin_offsetof(Effect,sprite.attr)==6&&__builtin_offsetof(Effect,ttl)==11&&
    __builtin_offsetof(Effect,timer)==12&&__builtin_offsetof(Effect,x)==14&&__builtin_offsetof(Effect,y)==16&&
    sizeof(SmokeMotion)==12&&__builtin_offsetof(SmokeMotion,x_speed)==8&&CS_NATIVE_GROUP_WORLD_EFFECT==0x40,
    "smoke layout in direct_hotspots.S");
#endif
typedef struct {
    Entity *follow;
    int16_t x,y,xoff,yoff;
    uint8_t ttl,digit_count,glyphs[4];
} DamageNumber;
static DamageNumber effDamage[MAX_DAMAGE];
/* First unused trailing slot, not a live count: holes retain their original
 * allocation and draw order. Expiring slots still receive their final tick. */
static uint8_t smoke_end,misc_end,damage_end;
uint8_t dqueued;
/* These are logical offsets, not VRAM destinations. A native shared frame
 * replaces each old fixed tile allocation. Keep the upstream animation steps. */
#define TILE_BONKINDEX 0
#define TILE_BOOSTINDEX 0
#define TILE_DISSIPINDEX 0
#define TILE_GIBINDEX 0
#define TILE_BOOMINDEX 0
#define TILE_HITINDEX 0
#define TILE_SHOOTINDEX 0
#undef TILE_SMOKEINDEX
#define TILE_SMOKEINDEX 0
#undef TILE_QMARKINDEX
#define TILE_QMARKINDEX 0

static uint8_t effect_sheet(uint8_t type) {
    switch(type) {
    case EFF_ZZZ:return SHEET_ZZZ;
    case EFF_PSTAR_HIT:return SHEET_PSTAR;
    case EFF_MGUN_HIT:return SHEET_MGUN;
    case EFF_BUBB_POP:return SHEET_BUBB;
    case EFF_FIRETRAIL:return SHEET_FBALL;
    case EFF_SNAKETRAIL:return SHEET_SNAKE;
    default:return NOSHEET;
    }
}
static void effect_draw(const Effect *e,uint8_t smoke) {
#ifdef CS_NATIVE65816
    CSNativeVisual visual;
    uint16_t sprite,frame=e->sprite.attr&TILE_INDEX_MASK;
    uint8_t sid;
    if(smoke) {sprite=CS_SPR_Smoke;frame/=4;}
    else switch(e->type) {
    case EFF_BONKL:case EFF_BONKR:case EFF_FANL:case EFF_FANU:
    case EFF_FANR:case EFF_FAND:case EFF_SPLASH:sprite=CS_SPR_Bonk;frame=0;break;
    case EFF_BOOST8:case EFF_BOOST2:sprite=CS_SPR_BoostPuff;break;
    case EFF_QMARK:sprite=CS_SPR_QMark;frame=0;break;
    case EFF_DISSIPATE:sprite=CS_SPR_Dissipate;frame/=4;break;
    case EFF_GIB:sprite=CS_SPR_Gib;break;
    case EFF_BOOMFLASH:sprite=CS_SPR_Boomflash;frame/=16;break;
    case EFF_HIT:sprite=CS_SPR_CaretHit;frame/=4;break;
    case EFF_SHOOT:sprite=CS_SPR_CaretShoot;frame/=4;break;
    case EFF_FIRETRAIL:case EFF_SNAKETRAIL:
        sid=effect_sheet(e->type);
        if(cs_native_sheet_frame(sid,0,&visual)!=CS_VISUAL_FRAME || frame<12 || frame>15) goto missing;
        if(visual.sprite==CS_SPR_FirebB1) sprite=CS_SPR_FirebB1Trail;
        else if(visual.sprite==CS_SPR_FirebB2) sprite=CS_SPR_FirebB2Trail;
        else if(visual.sprite==CS_SPR_FirebB3) sprite=CS_SPR_FirebB3Trail;
        else goto missing;
        frame-=12;break;
    default:
        sid=effect_sheet(e->type);
        if(e->type==EFF_PSTAR_HIT || e->type==EFF_MGUN_HIT) frame/=4;
        if(cs_native_sheet_frame(sid,frame,&visual)!=CS_VISUAL_FRAME) goto missing;
        sprite=visual.sprite;frame=visual.frame-cs_native_sprites[sprite].first;
        break;
    }
    if(frame>=(uint16_t)cs_native_sprites[sprite].frames*cs_native_sprites[sprite].animations) goto missing;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    if(sprite!=CS_SPR_Boomflash) {
        cs_direct_effect(sprite,cs_native_sprites[sprite].first+frame,e->sprite.x-128,e->sprite.y-128,
            smoke?CS_NATIVE_GROUP_WORLD_EFFECT:0);
        return;
    }
#endif
    if(smoke)cs_native_sprite_group_begin_world_effect(3);
    else cs_native_sprite_group_begin(3);
    cs_native_sprite_frame_world(sprite,cs_native_sprites[sprite].first+frame,e->sprite.x-128,e->sprite.y-128,0,0,0);
    cs_native_sprite_group_end();return;
missing:
    ++cs_native_sprite_missing;cs_native_sprite_last_type=0x9000|e->type;
#else
    vdp_sprite_add(&e->sprite);
#endif
}
/* Keep the GBA damage label timing/coordinates; glyph IDs replace its
 * writable tile buffer. Shared pre-eroded frames retain every erase row. */
void effect_create_damage(int16_t num,Entity *follow,int16_t xoff,int16_t yoff) {
    int32_t value=num;
    uint8_t negative=value<0;
    if(!value || dqueued) return;
    if(negative) value=-value;
    if(value>999) value=999;
    for(uint8_t i=0;i<MAX_DAMAGE;i++) {
        DamageNumber *d=&effDamage[i];uint8_t reversed[3],digits=0;
        uint16_t remaining;
        if(d->ttl) continue;
        remaining=(uint16_t)value;
        while(remaining) {reversed[digits++]=remaining%10;remaining/=10;}
        memset(d,0,sizeof(*d));
        d->digit_count=digits;d->glyphs[0]=(negative?11:0)+10;
        for(uint8_t j=0;j<digits;j++) d->glyphs[j+1]=(negative?11:0)+reversed[digits-j-1];
        d->follow=follow;d->xoff=xoff;d->yoff=yoff;
        d->x=(follow?(follow->x>>CSF):0)+xoff-8;
        d->y=(follow?(follow->y>>CSF):0)+yoff;
        d->ttl=60;dqueued=TRUE;
        if(damage_end<=i) damage_end=i+1;
        return;
    }
}
void effects_detach(Entity *entity) {
    for(uint8_t i=0;i<MAX_DAMAGE;i++) {
        DamageNumber *d=&effDamage[i];
        if(d->follow!=entity) continue;
        if(d->ttl>=8) {
            d->x=(entity->x>>CSF)+d->xoff-8;
            d->y=(entity->y>>CSF)+d->yoff-8;
        }
        d->follow=NULL;
    }
}
/* The camera does not move while effects update: one 32-bit shift per axis,
 * not two per effect (the calls between them hid that from the compiler).
 * The 16-bit sums keep the low bits the sprite fields and frame calls keep. */
#define EFFECT_VIEW int16_t view_x=(int16_t)sub_to_pixel(camera.x)-SCREEN_HALF_W,view_y=(int16_t)sub_to_pixel(camera.y)-SCREEN_HALF_H
static void damage_update(void) {
    EFFECT_VIEW;
    while(damage_end && !effDamage[damage_end-1].ttl) --damage_end;
    DamageNumber *d=effDamage;
    for(uint16_t left=damage_end;left;left--,d++) {
        uint16_t ttl=d->ttl,first_glyph=0;
        const Entity *follow=d->follow;
        if(!ttl) continue;
        d->ttl=--ttl;
        if(ttl<8) first_glyph=(8-ttl)*22; /* erased row by row */
        else if(follow) {
            if(ttl>40) d->yoff-=ttl&1;
            d->x=(follow->x>>CSF)+d->xoff-8;
            d->y=(follow->y>>CSF)+d->yoff-8;
        } else if(ttl>40) d->y-=ttl&1;
#ifdef CS_NATIVE65816
        const uint8_t *glyph=d->glyphs;
        int16_t x=d->x-view_x,y=d->y-view_y;
        first_glyph+=cs_native_sprites[CS_SPR_DamageGlyphs].first;
        cs_native_sprite_group_begin(3);
        uint16_t glyphs=d->digit_count+1;
#ifdef CS_NATIVE_ASM_HOTSPOTS
        uint16_t drawn=cs_direct_row(glyphs,first_glyph,CS_SPR_DamageGlyphs,x,y,glyph);
        glyphs-=drawn;glyph+=drawn;x+=drawn*8;
#endif
        for(;glyphs;glyphs--,x+=8)
            cs_native_sprite_frame(CS_SPR_DamageGlyphs,first_glyph+*glyph++,x,y,0,0,0);
        cs_native_sprite_group_end();
#endif
    }
}
#ifndef CS_NATIVE_ASM_HOTSPOTS
static inline int16_t smoke_slow(int16_t speed) {
    return speed<0?speed+smoke_drag[-speed]:speed-smoke_drag[speed];
}
#endif
static void smoke_update(void) {
    EFFECT_VIEW;
    while(smoke_end && !effSmoke[smoke_end-1].ttl) --smoke_end;
#ifdef CS_NATIVE_ASM_HOTSPOTS
    if(smoke_end) cs_smoke_update_asm(smoke_end,view_x+8,view_y+8,CS_SPR_Smoke);
#else
	Effect *puff = effSmoke;
	SmokeMotion *motion = smokeMotion;
	for(uint16_t left = smoke_end; left; left--, puff++, motion++) {
		uint16_t ttl = puff->ttl;
		int16_t speed, x, y;
		if(!ttl) continue;
		if(!(left & 3)) CS_PRESENT_POLL();
		puff->ttl = ttl - 1;
		// CSE2 ActNpc004 drag: xm = xm * 20 / 21
		speed = smoke_slow(motion->x_speed);
		motion->x_speed = speed;
		motion->x += speed;
		speed = smoke_slow(motion->y_speed);
		motion->y_speed = speed;
		motion->y += speed;
		// Convert sub-pixel to pixel for rendering
		x = (int16_t)(motion->x >> CSF);
		y = (int16_t)(motion->y >> CSF);
		puff->x = x;
		puff->y = y;
		// CSE2 ActNpc004 animation: ++ani_wait > 4: next frame, gone after the last
		uint16_t wait = puff->timer + 1;
		if(wait > 4) {
			wait = 0;
			puff->sprite.attr += 4;
			if((puff->sprite.attr & 0x3FF) > TILE_SMOKEINDEX + 6*4) {
				puff->timer = 0;
				puff->ttl = 0;
				continue;
			}
		}
		puff->timer = wait;
		sprite_pos(puff->sprite, x - view_x - 8, y - view_y - 8);
		effect_draw(puff, TRUE);
	}
#endif
}
void effects_init() {
    smoke_end=misc_end=damage_end=0;
    memset(effDamage,0,sizeof(effDamage));dqueued=FALSE;
	for(uint8_t i = 0; i < MAX_SMOKE; i++) {
		effSmoke[i].ttl = 0;
		smokeMotion[i] = (SmokeMotion) {0};
	}
	for(uint8_t i = 0; i < MAX_MISC; i++) effMisc[i].ttl = 0;

}

void effects_clear() {
    misc_end=damage_end=0;
    memset(effDamage,0,sizeof(effDamage));dqueued=FALSE;
	for(uint8_t i = 0; i < MAX_MISC; i++) effMisc[i].ttl = 0;
	effects_clear_smoke();
}

void effects_clear_smoke() {
    smoke_end=0;
	for(uint8_t i = 0; i < MAX_SMOKE; i++) {
		effSmoke[i].ttl = 0;
		smokeMotion[i] = (SmokeMotion) {0};
	}
}

void effects_update() {
    EFFECT_VIEW;
    dqueued=FALSE;
    damage_update();
    CS_PRESENT_POLL();
    smoke_update();
    while(misc_end && !effMisc[misc_end-1].ttl) --misc_end;
	for(uint8_t i = 0; i < misc_end; i++) {
		if(!effMisc[i].ttl) continue;
		if(!(i & 3)) CS_PRESENT_POLL();
		effMisc[i].ttl--;
		switch(effMisc[i].type) {
			case EFF_BONKL:
			case EFF_BONKR:
			{
				// CSE2 CARET_TINY_PARTICLES: friction (xm*=4/5), blink rcLeft[ani_wait/2%2]
				effMisc[i].x_speed = (effMisc[i].x_speed * 4) / 5;
				effMisc[i].y_speed = (effMisc[i].y_speed * 4) / 5;
				effMisc[i].x += effMisc[i].x_speed;
				effMisc[i].y += effMisc[i].y_speed;
				effMisc[i].timer++;
				// CSE2 ActCaret13 blink: rcLeft[ani_wait/2%2] toggles visibility every 2 frames
#ifdef CS_NATIVE65816
				/* The off phase keeps the caret's job in the retained sprite
				 * scene and hides its object: no scene edit per toggle. */
				if((effMisc[i].timer / 2) % 2 == 0 || cs_native_sprite_can_hide()) {
					uint8_t mark=cs_native_sprite_job_mark();
					sprite_pos(effMisc[i].sprite,
						effMisc[i].x - view_x - 4,
						effMisc[i].y - view_y - 4);
					effect_draw(&effMisc[i],FALSE);
					if((effMisc[i].timer / 2) % 2)cs_native_sprite_hide_since(mark);
				}
#else
				if((effMisc[i].timer / 2) % 2 == 0) {
					sprite_pos(effMisc[i].sprite,
						effMisc[i].x - view_x - 4,
						effMisc[i].y - view_y - 4);
					effect_draw(&effMisc[i],FALSE);
				}
#endif
			}
			break;
			case EFF_ZZZ:
			{
				if(++effMisc[i].timer > 4) {		// CSE2 ActCaret05: ani_wait > 4
					effMisc[i].timer = 0;
					if(++effMisc[i].timer2 >= 7) {
						// sequence 0â†’1â†’2â†’3â†’2â†’1â†’0 then disappear
						effMisc[i].ttl = 0;
					} else if(effMisc[i].timer2 < 4) {
						effMisc[i].sprite.attr++;
					} else {
						effMisc[i].sprite.attr--;
					}
				}
				// CSE2 ActCaret05: x += 0x80, y -= 0x80 each frame (drift up-right)
				effMisc[i].x += (effMisc[i].ttl & 3) == 0;
				effMisc[i].y -= (effMisc[i].ttl & 3) == 0;
				sprite_pos(effMisc[i].sprite,
					effMisc[i].x - view_x - 4,
					effMisc[i].y - view_y - 4);
				effect_draw(&effMisc[i],FALSE);
			}
			break;
			case EFF_BOOST8:
			{
				effMisc[i].y++;
			} /* fallthrough */
			case EFF_BOOST2:
			{
				if(++effMisc[i].timer >= 5) {
					effMisc[i].timer = 0;
					if(effMisc[i].ttl) effMisc[i].sprite.attr++;
				}
				sprite_pos(effMisc[i].sprite,
					effMisc[i].x - view_x - 4,
					effMisc[i].y - view_y - 4);
				effect_draw(&effMisc[i],FALSE);
			}
			break;
			case EFF_QMARK:
			{
				if(effMisc[i].ttl > 20 && (effMisc[i].ttl & 1) == 0) {
					effMisc[i].y -= 2;
				}
				sprite_pos(effMisc[i].sprite,
					effMisc[i].x - view_x - 4,
					effMisc[i].y - view_y - 4);
				effect_draw(&effMisc[i],FALSE);
			}
			break;
			case EFF_FANL:
			case EFF_FANR:
			{
				effMisc[i].x += effMisc[i].x_speed;
				sprite_pos(effMisc[i].sprite,
					effMisc[i].x - view_x - 4,
					effMisc[i].y - view_y - 4);
				effect_draw(&effMisc[i],FALSE);
			}
			break;
			case EFF_FANU:
			case EFF_FAND:
			{
				effMisc[i].y += effMisc[i].y_speed;
				sprite_pos(effMisc[i].sprite,
					effMisc[i].x - view_x - 4,
					effMisc[i].y - view_y - 4);
				effect_draw(&effMisc[i],FALSE);
			}
			break;
			case EFF_SPLASH:
			{
				if(++effMisc[i].timer >= 5) {
					effMisc[i].timer = 0;
					effMisc[i].y_speed++;
				}
				effMisc[i].x += effMisc[i].x_speed;
				effMisc[i].y += effMisc[i].y_speed;
				if(effMisc[i].ttl & 1) {
					sprite_pos(effMisc[i].sprite,
						effMisc[i].x - view_x - 4,
						effMisc[i].y - view_y - 4);
					effect_draw(&effMisc[i],FALSE);
				}
			}
			break;
            case EFF_PSTAR_HIT:
            case EFF_MGUN_HIT:
            {
                if(effMisc[i].ttl && (effMisc[i].ttl & 3) == 0) {
                    effMisc[i].sprite.attr += 4;
                }
                sprite_pos(effMisc[i].sprite,
                   effMisc[i].x - view_x - 8,
                   effMisc[i].y - view_y - 8);
                effect_draw(&effMisc[i],FALSE);
            }
            break;
		    case EFF_BUBB_POP:
            {
                if(effMisc[i].ttl == 4) effMisc[i].sprite.attr++;
                sprite_pos(effMisc[i].sprite,
                   effMisc[i].x - view_x - 4,
                   effMisc[i].y - view_y - 4);
                effect_draw(&effMisc[i],FALSE);
            }
            break;
            case EFF_FIRETRAIL:
            case EFF_SNAKETRAIL:
            {
                if((effMisc[i].ttl & 3) == 0) effMisc[i].sprite.attr++;
                sprite_pos(effMisc[i].sprite,
                           effMisc[i].x - view_x - 4,
                           effMisc[i].y - view_y - 4);
                effect_draw(&effMisc[i],FALSE);
            }
            break;
			case EFF_DISSIPATE:
			{
				if((effMisc[i].ttl % 7) == 0) effMisc[i].sprite.attr += 4;
				effMisc[i].y--;
				sprite_pos(effMisc[i].sprite,
						   effMisc[i].x - view_x - 8,
						   effMisc[i].y - view_y - 8);
				effect_draw(&effMisc[i],FALSE);
			}
			break;
			case EFF_GIB:
			{
				effMisc[i].x += effMisc[i].x_speed;
				effMisc[i].y += effMisc[i].y_speed;
				if((effMisc[i].ttl & 3) == 0) effMisc[i].sprite.attr += 1;
				sprite_pos(effMisc[i].sprite,
						   effMisc[i].x - view_x - 4,
						   effMisc[i].y - view_y - 4);
				effect_draw(&effMisc[i],FALSE);
			}
			break;
            case EFF_BOOMFLASH:
            {
                if(effMisc[i].ttl == 3) effMisc[i].sprite.attr += 16;
                sprite_pos(effMisc[i].sprite,
                           effMisc[i].x - view_x - 16,
                           effMisc[i].y - view_y - 16);
                effect_draw(&effMisc[i],FALSE);
            }
            break;
            case EFF_SHOOT:
            {
                if((effMisc[i].ttl & 3) == 0) effMisc[i].sprite.attr += 4;
                sprite_pos(effMisc[i].sprite,
                           effMisc[i].x - view_x - 8,
                           effMisc[i].y - view_y - 8);
                effect_draw(&effMisc[i],FALSE);
            }
            break;
            case EFF_HIT:
            {
                if((effMisc[i].ttl & 3) == 0) effMisc[i].sprite.attr += 4;
                sprite_pos(effMisc[i].sprite,
                           effMisc[i].x - view_x - 8,
                           effMisc[i].y - view_y - 8);
                effect_draw(&effMisc[i],FALSE);
            }
            break;
		}
	}
}

/* wave*(0x200+more)>>9 without 32-bit steps, for a wave of -0x200..0x200 and
 * more below 0x400. */
static int16_t smoke_speed(int16_t wave, uint16_t more) {
	uint8_t high = more >> 5, low = more & 31;
	return wave + ((int16_t)((int16_t)(wave * high) + ((int16_t)(wave * low) >> 5)) >> 4);
}

/* random() % 5 without a division: 256 and 16 both leave 1. */
static uint8_t random_below_5(void) {
	uint16_t r = random();
	r = (r & 255) + (r >> 8);
	r = (r & 15) + (r >> 4);
	r = (r & 15) + (r >> 4);
	while(r >= 5) r -= 5;
	return r;
}

/* The first free puff from i on, or MAX_SMOKE. */
static uint8_t free_smoke(uint8_t i) {
	while(i < MAX_SMOKE && effSmoke[i].ttl) i++;
	return i;
}

static void start_smoke(uint8_t i, int16_t x, int16_t y) {
	// Store in sub-pixel (CSF) units so *20/21 friction decays gradually like CSE2
	smokeMotion[i].x = pixel_to_sub(x);
	smokeMotion[i].y = pixel_to_sub(y);
	// CSE2 ActNpc004: random angle, speed Random(0x200, 0x5FF)
	{
		uint8_t deg = random() & 0xFF;
		uint16_t more = random() & 0x3FF;  // speed 0x200-0x5FF
		smokeMotion[i].x_speed = smoke_speed(cos[deg], more);
		smokeMotion[i].y_speed = smoke_speed(sin[deg], more);
	}
	// Initial pixel position for first frame render
	effSmoke[i].x = x;
	effSmoke[i].y = y;
	// CSE2 ActNpc004: 8 frames Ã— ~5 ticks = 40 frames total
	effSmoke[i].ttl = 32;
	// CSE2 ActNpc004: ani_wait = Random(0, 3), ani_no = Random(0, 4)
	effSmoke[i].timer = random_below_5();  // random timer offset
	uint8_t startFrame = random_below_5();  // start at frame 0-4 (CSE2 Random(0,4))
	// Animation frame cycles every 5 ticks (40/8=5), matching CSE2 ani_wait > 4
	effSmoke[i].sprite = (VDPSprite) {
		.size = SPRITE_SIZE(2, 2),
		.attr = TILE_ATTR(PAL1, 1, 0, 0, TILE_SMOKEINDEX) + startFrame * 4
	};
	if(smoke_end<=i) smoke_end=i+1;
}

/* Called from many places: copies of it in each would take 25 KB of ROM. */
__attribute__((noinline)) void effect_create_smoke(int16_t x, int16_t y) {
	uint8_t i = free_smoke(0);
	if(i < MAX_SMOKE) start_smoke(i, x, y);
}

__attribute__((noinline)) void effect_smoke_burst(int16_t x, int16_t y, uint16_t w, uint8_t count) {
	int16_t half = (int16_t)w / 2;
	uint16_t range, mask;
	uint8_t slot = 0;
	if (half < 1) half = 0;
	range = half * 2;
	mask = range & (range - 1) ? 0 : range - 1; /* a power of two needs no division */
	while(count--) {
		uint16_t rx = 0, ry = 0;
		if(half) { rx = random(); ry = random(); }
		slot = free_smoke(slot);
		if(slot == MAX_SMOKE) continue; /* but its random numbers are used up */
		if(half) {
			rx = mask ? rx & mask : rx % range;
			ry = mask ? ry & mask : ry % range;
		}
		start_smoke(slot, x + (int16_t)rx - half, y + (int16_t)ry - half);
		CS_PRESENT_POLL();
	}
}

void effect_create_misc(uint8_t type, int16_t x, int16_t y, uint8_t only_one) {
    uint8_t sid=effect_sheet(type);
    if(type>=EFF_COUNT) return;
#ifdef CS_NATIVE65816
    if(sid!=NOSHEET && !cs_native_sheets[sid].sprite) return;
#endif
    /* Check every occupied slot before taking a hole: only_one must not
       create a second caret when its predecessor is beyond that hole. */
    if(only_one) for(uint8_t i=0;i<MAX_MISC;i++)
        if(effMisc[i].ttl && effMisc[i].type==type) return;

	for(uint8_t i = 0; i < MAX_MISC; i++) {
		if(effMisc[i].ttl) {
			if(only_one && effMisc[i].type == type) break;
			continue;
		}
		memset(&effMisc[i],0,sizeof(effMisc[i]));
		effMisc[i].type = type;
		effMisc[i].x = x;
		effMisc[i].y = y;
		switch(type) {
		case EFF_BONKL: // Dots that appear when player bonks their head on the ceiling
			case EFF_BONKR:
			{
				// CSE2 CARET_TINY_PARTICLES: xm=Random(-0x600,0x600), ym=Random(-0x200,0x200), friction *=4/5
				// Convert sub-pixel range to pixel: x = -3..+3, y = -1..+1
				effMisc[i].ttl = 21;
				effMisc[i].x_speed = (int8_t)((random() % 7) - 3);
				effMisc[i].y_speed = (int8_t)((random() % 3) - 1);
				effMisc[i].timer = 0;
				effMisc[i].sprite = (VDPSprite) {
					.size = SPRITE_SIZE(1, 1),
					.attr = TILE_ATTR(PAL0,1,0,0,TILE_BONKINDEX)
				};
			}
			break;
			case EFF_ZZZ: // Zzz shown above sleeping NPCs like gunsmith, mimiga, etc
			{
				uint8_t sheet = NOSHEET;
				SHEET_FIND(sheet, SHEET_ZZZ);
				if(sheet == NOSHEET) break;
				effMisc[i].ttl = 100;
				effMisc[i].timer2 = 0;
				effMisc[i].sprite = (VDPSprite) {
					.size = SPRITE_SIZE(1, 1),
					.attr = TILE_ATTR(PAL0,1,0,0,sheets[sheet].index)
				};
			}
			break;
			case EFF_BOOST8: // Smoke that emits while using the booster
			case EFF_BOOST2:
			{
				effMisc[i].ttl = 20;
				effMisc[i].sprite = (VDPSprite) {
					.size = SPRITE_SIZE(1, 1),
					.attr = TILE_ATTR(PAL0,1,0,0,TILE_BOOSTINDEX)
				};
			}
			break;
			case EFF_QMARK:
			{
				effMisc[i].ttl = 30;
				effMisc[i].sprite = (VDPSprite) {
					.size = SPRITE_SIZE(1, 1),
					.attr = TILE_ATTR(PAL0,1,0,0,TILE_QMARKINDEX)
				};
			}
			break;

			case EFF_FANL:
			{
				effMisc[i].x_speed = -(random() & 3) - 1;
				effMisc[i].ttl = 20;
				effMisc[i].sprite = (VDPSprite) {
					.size = SPRITE_SIZE(1, 1),
					.attr = TILE_ATTR(PAL0,1,0,0,TILE_BONKINDEX)
				};
			}
			break;
			case EFF_FANU:
			{
				effMisc[i].y_speed = -(random() & 3) - 1;
				effMisc[i].ttl = 20;
				effMisc[i].sprite = (VDPSprite) {
					.size = SPRITE_SIZE(1, 1),
					.attr = TILE_ATTR(PAL0,1,0,0,TILE_BONKINDEX)
				};
			}
			break;
			case EFF_FANR:
			{
				effMisc[i].x_speed = (random() & 3) + 1;
				effMisc[i].ttl = 20;
				effMisc[i].sprite = (VDPSprite) {
					.size = SPRITE_SIZE(1, 1),
					.attr = TILE_ATTR(PAL0,1,0,0,TILE_BONKINDEX)
				};
			}
			break;
			case EFF_FAND:
			{
				effMisc[i].y_speed = (random() & 3) + 1;
				effMisc[i].ttl = 20;
				effMisc[i].sprite = (VDPSprite) {
					.size = SPRITE_SIZE(1, 1),
					.attr = TILE_ATTR(PAL0,1,0,0,TILE_BONKINDEX)
				};
			}
			break;
			case EFF_SPLASH:
			{
				if(random() & 1) {
					effMisc[i].y_speed = -2;
					effMisc[i].ttl = 18;
				} else {
					effMisc[i].y_speed = -3;
					effMisc[i].ttl = 29;
				}
				effMisc[i].x_speed = (player.x_speed >> CSF) - 1 + (random() & 3);
				effMisc[i].sprite = (VDPSprite) {
					.size = SPRITE_SIZE(1, 1),
					.attr = TILE_ATTR(PAL0,1,0,0,TILE_BONKINDEX)
				};
			}
			break;
		    case EFF_PSTAR_HIT:
            {
                effMisc[i].ttl = 12;
                uint8_t loc = 0;
                SHEET_FIND(loc, SHEET_PSTAR);
                effMisc[i].sprite = (VDPSprite) {
                    .size = SPRITE_SIZE(2, 2) | (7 << 4),
                    .attr = TILE_ATTR(PAL0,1,0,0,sheets[loc].index+8)
                };
            }
            break;
            case EFF_MGUN_HIT:
            {
                effMisc[i].ttl = 12;
                uint8_t loc = 0;
                SHEET_FIND(loc, SHEET_MGUN);
                effMisc[i].sprite = (VDPSprite) {
                    .size = SPRITE_SIZE(2, 2),
                    .attr = TILE_ATTR(PAL0,1,0,0,sheets[loc].index+8)
                };
            }
            break;
            case EFF_BUBB_POP:
            {
                effMisc[i].ttl = 8;
                uint8_t loc = 0;
                SHEET_FIND(loc, SHEET_BUBB);
                effMisc[i].sprite = (VDPSprite) {
                        .size = SPRITE_SIZE(1, 1),
                        .attr = TILE_ATTR(PAL0,1,0,0,sheets[loc].index+4)
                };
            }
            break;
            case EFF_FIRETRAIL:
            {
                effMisc[i].ttl = 12;
                uint8_t loc = 0;
                SHEET_FIND(loc, SHEET_FBALL);
                effMisc[i].sprite = (VDPSprite) {
                        .size = SPRITE_SIZE(1, 1),
                        .attr = TILE_ATTR(PAL1,1,0,0,sheets[loc].index+12)
                };
            }
            break;
            case EFF_SNAKETRAIL:
            {
                effMisc[i].ttl = 12;
                uint8_t loc = 0;
                SHEET_FIND(loc, SHEET_SNAKE);
                effMisc[i].sprite = (VDPSprite) {
                    .size = SPRITE_SIZE(1, 1),
                    .attr = TILE_ATTR(PAL1,1,0,0,sheets[loc].index+12)
                };
            }
            break;
            case EFF_DISSIPATE:
            {
                effMisc[i].ttl = 20;
                effMisc[i].sprite = (VDPSprite) {
                    .size = SPRITE_SIZE(2, 2) | (7 << 4),
                    .attr = TILE_ATTR(PAL0,1,0,0,TILE_DISSIPINDEX)
                };
            }
            break;
            case EFF_GIB:
            {
                effMisc[i].x_speed = (random() & 3) - 1;
                effMisc[i].y_speed = (random() & 3) - 1;
                effMisc[i].ttl = 12;
                effMisc[i].sprite = (VDPSprite) {
                    .size = SPRITE_SIZE(1, 1),
                    .attr = TILE_ATTR(PAL1,1,0,0,TILE_GIBINDEX)
                };
            }
            break;
            case EFF_BOOMFLASH:
            {
                effMisc[i].ttl = 6;
                effMisc[i].sprite = (VDPSprite) {
                    .size = SPRITE_SIZE(4, 4) | (7 << 4),
                    .attr = TILE_ATTR(PAL0,1,0,0,TILE_BOOMINDEX)
                };
            }
            break;
            case EFF_SHOOT:
            {
                effMisc[i].ttl = 12;
                effMisc[i].sprite = (VDPSprite) {
                    .size = SPRITE_SIZE(2, 2) | (7 << 4),
                    .attr = TILE_ATTR(PAL0,1,0,0,TILE_SHOOTINDEX)
                };
            }
            break;
            case EFF_HIT:
            {
                effMisc[i].ttl = 12;
                effMisc[i].sprite = (VDPSprite) {
                    .size = SPRITE_SIZE(2, 2) | (7 << 4),
                    .attr = TILE_ATTR(PAL0,1,0,0,TILE_HITINDEX)
                };
            }
            break;
		}
		if(effMisc[i].ttl && misc_end<=i) misc_end=i+1;
		break;
	}
}
