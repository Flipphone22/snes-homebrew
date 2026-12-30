#ifdef CS_NATIVE65816
#include "native_present.h"
#include "native_sprite_scene.h"
#endif
#include <stdlib.h>


#include "common.h"
#ifdef CS_NATIVE65816
#include "native_sheet_routes.h"
#endif
#include "snes_limits.h"
#include "audio.h"
#include "bank_data.h"
#include "camera.h"
//#include "dma.h"
#include "effect.h"
//#include "error.h"
#include "joy.h"
//#include "memory.h"
#include "npc.h"
#include "player.h"
//#include "resources.h"
#include "sheet.h"
#include "stage.h"
#include "system.h"
#include "tables.h"
//#include "tools.h"
#include "tsc.h"
#include "boss_bar.h"
#include "vdp.h"
#include "weapon.h"

#include "entity.h"
#include "ai.h"

//#include "gba.h"

/* Linked List Macros */
#define MAX_ENTITIES 256

typedef struct {
    Entity entity; /* First member: Entity's public layout remains unchanged. */
    uint8_t index,next_free;
} EntitySlot;
static EntitySlot entity_pool[MAX_ENTITIES];
static uint8_t entity_pool_used[MAX_ENTITIES];
static uint8_t entity_free_head,entity_pool_ready;
static uint16_t entity_free_count;
/* Doctor trails never change type. Count active-list membership so each of
   the blast's sixteen shots can enforce the upstream cap without a list scan. */
static uint16_t active_doctor_trails;

static Entity *entity_pool_allocate(void) {
    EntitySlot *slot;
    if(!entity_pool_ready) {
        uint16_t i;
        for(i=0;i<MAX_ENTITIES;i++) {
            entity_pool[i].index=(uint8_t)i;
            entity_pool[i].next_free=(uint8_t)(i+1);
        }
        entity_free_head=0;
        entity_free_count=MAX_ENTITIES;
        entity_pool_ready=1;
    }
    if(!entity_free_count) return NULL;
    slot=&entity_pool[entity_free_head];
    entity_free_head=slot->next_free;
    --entity_free_count;
    entity_pool_used[slot->index]=1;
    return &slot->entity;
}

static void entity_pool_release(Entity *entity) {
    EntitySlot *slot;
    uint8_t index;
    /* The pool lies in one bank: 16 bits tell the place in it. */
    uint16_t place=(uint16_t)((uintptr_t)entity-(uintptr_t)entity_pool);
    /* This also rejects player/foreign objects before reading slot metadata. */
    if((uint16_t)((uintptr_t)entity>>16)!=(uint16_t)((uintptr_t)entity_pool>>16) || place>=sizeof(entity_pool)) {
        cs_video_faults |= CS_VIDEO_ENTITY; return;
    }
    slot=(EntitySlot*)entity;
    index=slot->index;
    if(!entity_pool_used[index] || (uint16_t)(index*sizeof(EntitySlot))!=place) {
        cs_video_faults |= CS_VIDEO_ENTITY; return;
    }
    effects_detach(entity);
    if(water_entity==entity)water_entity=NULL;
    if(bossEntity==entity)bossEntity=NULL;
    if(bossBarEntity==entity)tsc_hide_boss_health();
    entity_pool_used[index]=0;
    slot->next_free=entity_free_head;
    entity_free_head=index;
    ++entity_free_count;
}


#define LIST_PUSH(list, obj) do {                                                             \
	if(&(list)==&entityList && (obj)->type==OBJ_DOCTOR_SHOT_TRAIL) ++active_doctor_trails; \
	obj->next = list;                                                                          \
	obj->prev = NULL;                                                                          \
	if(list) list->prev = obj;                                                                 \
	list = obj;                                                                                \
} while(0)

#define LIST_REMOVE(list, obj) do {                                                            \
	if(&(list)==&entityList && (obj)->type==OBJ_DOCTOR_SHOT_TRAIL) --active_doctor_trails; \
	if(obj->next) obj->next->prev = obj->prev;                                                 \
	if(obj->prev) obj->prev->next = obj->next;                                                 \
	else list = obj->next;                                                                     \
	if((obj)->type==OBJ_MOTION_WALL) WALL_ROW_CHANGED();                                       \
} while(0)

#define LIST_MOVE(fromList, toList, obj) do {                                                  \
	LIST_REMOVE(fromList, obj);                                                                \
	LIST_PUSH(toList, obj);                                                                    \
} while(0)

#define LIST_CLEAR(list) do {                                                                  \
	Entity *temp;                                                                              \
	while(list) {                                                                              \
		temp = list;                                                                           \
		LIST_REMOVE(list, list);                                                               \
		entity_pool_release(temp);                                                              \
	}                                                                                          \
} while(0)

// Heightmaps for slopes
const uint8_t heightmap[4][16] = {
	{ 0x0,0x0,0x1,0x1,0x2,0x2,0x3,0x3,0x4,0x4,0x5,0x5,0x6,0x6,0x7,0x7 },
	{ 0x8,0x8,0x9,0x9,0xA,0xA,0xB,0xB,0xC,0xC,0xD,0xD,0xE,0xE,0xF,0xF },
	{ 0xF,0xF,0xE,0xE,0xD,0xD,0xC,0xC,0xB,0xB,0xA,0xA,0x9,0x9,0x8,0x8 },
	{ 0x7,0x7,0x6,0x6,0x5,0x5,0x4,0x4,0x3,0x3,0x2,0x2,0x1,0x1,0x0,0x0 },
};

Entity *pieces[10] = {NULL}; // List for bosses to keep track of parts

Entity *water_entity = NULL;

uint16_t entity_active_count = 0;

uint8_t moveMeToFront = FALSE;

Entity *entityList = NULL, *inactiveList = NULL, *bossEntity = NULL;

AnimationFrame* get_animation_frame(uint16_t type)
{
    if(type>=NPC_INFO_COUNT) { cs_video_faults |= CS_VIDEO_ENTITY; return NULL; }
    const SpriteDefinition *sprite = npc_info[type].sprite;
    if (npc_info[type].sheet != NOSHEET) {
        uint8_t sheet = NOSHEET;
        SHEET_FIND(sheet, npc_info[type].sheet);
        /* This WIP port leaves parts of sheet loading disabled. Never treat
           an absent sheet as slot zero and dereference its null sprite. */
        if (sheet != NOSHEET) sprite = sheets[sheet].sprite;
    }
    if (!sprite || !sprite->animations || !sprite->animations[0] ||
        !sprite->animations[0]->frames) return NULL;
    return sprite->animations[0]->frames[0];
}

/* From e on, the first entity of its list with a given number. */
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* port/native/entity_hotspots.S: the address in the pool's bank, 0 for none. */
uint16_t cs_entity_seek_id_asm(const Entity *e, uint16_t id);
uint16_t cs_entity_seek_event_asm(const Entity *e, uint16_t event);
uint16_t cs_entity_seek_type_asm(const Entity *e, uint16_t type);
uint16_t cs_entity_seek_near_asm(const Entity *e, uint16_t left, uint16_t top);
_Static_assert(__builtin_offsetof(Entity,next)==0 && __builtin_offsetof(Entity,id)==20 &&
    __builtin_offsetof(Entity,event)==22 && __builtin_offsetof(Entity,type)==24 &&
    __builtin_offsetof(Entity,x)==33 && __builtin_offsetof(Entity,y)==37 &&
    SCREEN_WIDTH==256 && SCREEN_HEIGHT==224 && CSF==9,"entity search assembly layout");
static Entity *pool_entity(uint16_t address) {
	return address ? (Entity *)(uintptr_t)(0x7F0000ul | address) : NULL;
}
#define ENTITY_SEEK(field) \
static Entity *next_with_##field(const Entity *e, uint16_t value) { \
	return pool_entity(cs_entity_seek_##field##_asm(e, value)); \
}
#else
#define ENTITY_SEEK(field) \
static Entity *next_with_##field(Entity *e, uint16_t value) { \
	while(e && e->field != value) e = e->next; \
	return e; \
}
#endif
ENTITY_SEEK(id)
ENTITY_SEEK(event)
ENTITY_SEEK(type)

uint8_t entity_on_screen(Entity *e) {
	uint32_t x = e->x, y = e->y;
	return x - camera_xmin < camera_xsize && y - camera_ymin < camera_ysize;
}

// Move to inactive list, delete sprite
void entity_deactivate(Entity *e) {
	LIST_MOVE(entityList, inactiveList, e);
	// If we had tile allocation release it for future generations to use
	if(e->tiloc != NOTILOC) {
		TILOC_FREE(e->tiloc, e->framesize);
		e->tiloc = NOTILOC;
	}
}

// Move into active list, recreate sprite
void entity_reactivate(Entity *e) {
	LIST_MOVE(inactiveList, entityList, e);
	if(e->sheet == NOSHEET && npc_info[e->type].sprite) {
		// Try to allocate some VRAM
		TILOC_ADD(e->tiloc, e->framesize);
		if(e->tiloc != NOTILOC) {
		const AnimationFrame *f = get_animation_frame(e->type);
			//uint8_t sprite_count = f->numSprite;
			//if(npc_info[e->type].sprite == NULL) sprite_count = 0;
			e->vramindex = tiloc_index + (e->tiloc << 2);
			uint16_t tile_offset = 0;
			for(uint8_t i = 0; f && i < e->sprite_count; i++) {
				sprite_index(e->sprite[i], e->vramindex + tile_offset);
				tile_offset += f->vdpSpritesInf[i]->numTile;
			}
			e->oframe = 255;
		}
	}
}

Entity *entity_delete(Entity *e) {
	Entity *next = e->next;
	LIST_REMOVE(entityList, e);
	if(e->tiloc != NOTILOC) {
		TILOC_FREE(e->tiloc, e->framesize);
		e->tiloc = NOTILOC;
	}
	entity_pool_release(e);
	return next;
}
Entity *entity_delete_inactive(Entity *e) {
	Entity *next = e->next;
	LIST_REMOVE(inactiveList, e);
	entity_pool_release(e);
	return next;
}

Entity *entity_destroy(Entity *e) {
	sound_play(e->deathSound, 5);
	CS_PRESENT_POLL();
	entity_drop_powerup(e);
	// CSE2 SetDestroyNpChar: scatter smoke within entity's display width, count by size tier
	{
		int16_t w = e->display_box.left + e->display_box.right;
		uint8_t count;
		if (w > 16) count = 16;
		else if (w > 8) count = 8;
		else count = 4;
		effect_smoke_burst(e->x >> CSF, e->y >> CSF, w, count);
	}
	effect_create_misc(EFF_BOOMFLASH, e->x >> CSF, e->y >> CSF, FALSE);
	CS_PRESENT_POLL();
	if(e->flags & NPC_EVENTONDEATH) tsc_call_event(e->event);
	if(e->flags & NPC_DISABLEONFLAG) system_set_flag(e->id, TRUE);
	return entity_delete(e);
}

void entities_clear() {
	LIST_CLEAR(entityList);
	LIST_CLEAR(inactiveList);
}

uint16_t entities_count_active() {
	uint16_t count = 0;
	Entity *e = entityList;
	while(e) {
		count++;
		e = e->next;
	}
	return count;
}

uint16_t entities_count_inactive() {
	uint16_t count = 0;
	Entity *e = inactiveList;
	while(e) {
		count++;
		e = e->next;
	}
	return count;
}

uint16_t entities_count() {
	return entities_count_active() + entities_count_inactive();
}

u8 id = 1;
// ---------------------------------------------------------
// SNES Optimization Globals
// We cache 32-bit values into 16-bit variables once per frame
// to avoid expensive shifting and 32-bit math inside loops.
// ---------------------------------------------------------
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The assembly loop (port/native/entity_hotspots.S) reads these directly. */
int16_t cam_x_int, cam_y_int;
#define CS_ENTITY_HELPER __attribute__((noinline))
#else
static int16_t cam_x_int, cam_y_int;
#define CS_ENTITY_HELPER static __attribute__((always_inline)) inline
#endif
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* Read by cs_bullet_next_hit_asm (port/native/collide_hotspots.S). */
#define CS_BULLET_STATE
#else
#define CS_BULLET_STATE static
#endif
CS_BULLET_STATE uint8_t active_bullets_idx[MAX_BULLETS];
CS_BULLET_STATE uint8_t active_bullet_count;
/* Screen position of each active bullet, (int16_t)(b->x >> CSF) - cam_x_int
 * as the bullet test computes it, once per update instead of once per
 * shootable entity (two 32-bit shifts per pair). Positions do not change
 * during the entity loop: a hit deactivates a bullet (ttl, still read live)
 * or turns a missile into an explosion (hit_box, still read live). Curly's
 * fire functions set a free slot's position, possibly one freed earlier in
 * this loop, and call cs_entity_bullets_changed. */
CS_BULLET_STATE int16_t active_bullet_x[MAX_BULLETS],active_bullet_y[MAX_BULLETS];
CS_BULLET_STATE uint8_t active_bullets_stale;
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The bullet test of cs_entity_interact as an assembly leaf: the first i in
 * cs_bullet_scan.from..count-1 whose bullet is live (ttl) and overlaps the
 * entity's live hit box around (ent_x, ent_y), by the C's 16-bit sums and
 * signed comparisons; 255 when none. It calls no C; the C handles each hit
 * and continues from the next index, as the loop below does. */
#define CS_BULLET_AT(field,offset) (__builtin_offsetof(Bullet,field)==(offset))
typedef struct { uint8_t from,count; int16_t ent_x,ent_y; } cs_bullet_scan_t;
cs_bullet_scan_t cs_bullet_scan;
uint8_t cs_bullet_next_hit_asm(Entity *e);
_Static_assert(sizeof(Bullet)==70 && CS_BULLET_AT(hit_box,10) && CS_BULLET_AT(ttl,49) &&
    sizeof(((Bullet *)0)->ttl)==1 && sizeof(bounding_box)==4 && __builtin_offsetof(bounding_box,left)==0 &&
    __builtin_offsetof(bounding_box,top)==1 && __builtin_offsetof(bounding_box,right)==2 &&
    __builtin_offsetof(bounding_box,bottom)==3 && __builtin_offsetof(Entity,hit_box)==68 &&
    sizeof(active_bullets_idx[0])==1 && sizeof(active_bullet_x[0])==2 && MAX_BULLETS<=255 &&
    __builtin_offsetof(cs_bullet_scan_t,count)==1 && __builtin_offsetof(cs_bullet_scan_t,ent_x)==2 &&
    __builtin_offsetof(cs_bullet_scan_t,ent_y)==4,"bullet test assembly layout");
#endif
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The world pixels all placed bullets cover: left, right, top, bottom. */
int16_t cs_bullet_bounds[4];
static void bullet_bounds_reset(int16_t low, int16_t high) {
    cs_bullet_bounds[0] = cs_bullet_bounds[2] = low;
    cs_bullet_bounds[1] = cs_bullet_bounds[3] = high;
}
#endif
#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The loop below, for positions inside any map. */
void cs_bullets_place_asm(void);
_Static_assert(CS_BULLET_AT(x,34) && CS_BULLET_AT(y,38), "bullet position in assembly");
#endif
static void active_bullets_place(void) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
    cs_bullets_place_asm();
#else
    uint8_t i;
    for(i = 0; i < active_bullet_count; ++i) {
        const Bullet *b = &playerBullet[active_bullets_idx[i]];
        active_bullet_x[i] = (int16_t)(b->x >> CSF) - cam_x_int;
        active_bullet_y[i] = (int16_t)(b->y >> CSF) - cam_y_int;
    }
#endif
    active_bullets_stale = 0;
}
void cs_entity_bullets_changed(void) { active_bullets_stale = 1; }

// Update this once per frame to avoid 32-bit global reads in loops
static void update_view_cache() {
    cam_x_int = camera.x_shifted;
    cam_y_int = camera.y_shifted;
}

#ifdef CS_NATIVE_ASM_HOTSPOTS
/* cs_entity_interact_quick (entity_hotspots.S) answers, before this C, the
 * usual case where it would return 0 having changed nothing but the bullet
 * scan below (set as here) and the player's position (special solids): no
 * damage countdown, bullets placed and none hitting, not touching the player
 * when solid, and contact damage not possible or no soft-box overlap. Its
 * player hit boxes: */
const bounding_box cs_player_boxes[2] = {PLAYER_SOFT_HIT_BOX, PLAYER_HARD_HIT_BOX};
_Static_assert(__builtin_offsetof(Entity,x)==33 && __builtin_offsetof(Entity,x_next)==41 && __builtin_offsetof(Entity,y_next)==45,"player layout");
_Static_assert(NPC_SOLID==0x01 && NPC_SHOOTABLE==0x20 && NPC_SPECIALSOLID==0x40 &&
    __builtin_offsetof(Entity,attack)==14 && sizeof(((Entity *)0)->attack)==1 &&
    __builtin_offsetof(Entity,flags)==18 && sizeof(((Entity *)0)->flags)==2 &&
    __builtin_offsetof(Entity,damage_value)==76 && sizeof(((Entity *)0)->damage_value)==2 &&
    __builtin_offsetof(Entity,hit_box)==68 && sizeof(bounding_box)==4 &&
    sizeof(playerIFrames)==1 && sizeof(tscState)==1 && sizeof(active_bullet_count)==1 &&
    sizeof(active_bullets_stale)==1 && sizeof(cam_x_int)==2,"entity interact assembly layout");
#endif
/* Bullet hits, solid/platform reactions, contact damage and the damage
 * number countdown for one entity whose AI has just run. Only entities that
 * are shootable, solid, harmful or showing damage need it.
 * Returns 0 to go on to drawing, 1 when the entity was removed, 2 when the
 * player took damage that ends this update. */
CS_ENTITY_HELPER uint8_t cs_entity_interact(Entity *e) {
    register int16_t i;
    int16_t cam_x = cam_x_int, cam_y = cam_y_int;
    uint8_t bullet_count = active_bullet_count;
    int16_t e_x_i = (int16_t)(e->x >> CSF);
    int16_t e_y_i = (int16_t)(e->y >> CSF);
    uint16_t flags = e->flags;

    // 3. Bullet Collision (Optimized Loop)
    if(flags & NPC_SHOOTABLE) {
        int16_t ent_scr_x = e_x_i - cam_x; // Entity position relative to screen
        int16_t ent_scr_y = e_y_i - cam_y;

        if(active_bullets_stale) active_bullets_place();
#ifdef CS_NATIVE_ASM_HOTSPOTS
        cs_bullet_scan.count = bullet_count;
        cs_bullet_scan.ent_x = ent_scr_x;
        cs_bullet_scan.ent_y = ent_scr_y;
        for(cs_bullet_scan.from = 0;;) {
            uint8_t k = cs_bullet_next_hit_asm(e);
            if(k == 255) break;
            Bullet *b = &playerBullet[active_bullets_idx[k]];
            cs_bullet_scan.from = k + 1;
            entity_handle_bullet(e, b);
            bullet_bounds_reset(-0x4000, 0x3fff); /* its box may have changed */
            if(e->state == STATE_DESTROY) {
                entity_destroy(e);
                return 1;
            } else if(e->state == STATE_DELETE) {
                entity_delete(e);
                return 1;
            }
        }
#else
        for(i = 0; i < bullet_count; i++) {
            Bullet *b = &playerBullet[active_bullets_idx[i]];
            if(!b->ttl) continue;

            // Bullet screen position (active_bullets_place)
            int16_t bul_scr_x = active_bullet_x[i];
            int16_t bul_scr_y = active_bullet_y[i];

            // Now check collision using these small, safe numbers
            if(bul_scr_x + b->hit_box.right >= ent_scr_x - e->hit_box.left &&
               bul_scr_x - b->hit_box.left <= ent_scr_x + e->hit_box.right &&
               bul_scr_y + b->hit_box.bottom >= ent_scr_y - e->hit_box.top &&
               bul_scr_y - b->hit_box.top <= ent_scr_y + e->hit_box.bottom)
            {
                entity_handle_bullet(e, b);
                if(e->state == STATE_DESTROY) {
                    entity_destroy(e);
                    return 1;
                } else if(e->state == STATE_DELETE) {
                    entity_delete(e);
                    return 1;
                }
            }
        }
#endif
    }

    // 4. Physics / Solid Handling
    {
        uint8_t collided = FALSE;

        if(flags & (NPC_SOLID | NPC_SPECIALSOLID)) {
             bounding_box collision = entity_react_to_collision(&player, e);
             // Fast check if struct is not zero
             collided = *((uint32_t*) &collision) > 0;

             if(flags & NPC_SPECIALSOLID) {
                 player.x = player.x_next;
                 player.y = player.y_next;
                 if(collided && player.health > 0 && (e->type == OBJ_BLOCK_MOVEH || e->type == OBJ_BLOCK_MOVEV)) {
                     if(blk(player.x, 0, player.y, 0) == 0x41) player_inflict_damage(100);
                 }
             } else {
                 // Standard Solid
                 if(collision.bottom && e->y > player.y) {
                     player.y -= 1<<CSF;
                     if(flags & NPC_BOUNCYTOP) {
                         player.y_speed = -(1 << CSF);
                         player.grounded = FALSE;
                     } else {
                         playerPlatform = e;
                         playerPlatformTime = 0;
                     }
                 } else if(collision.top && e->y < player.y) {
                     player.y += 1<<CSF;
                 } else if(collision.left && e->x < player.x) {
                     player.x += 1<<CSF;
                 } else if(collision.right && e->x > player.x) {
                     player.x -= 1<<CSF;
                 }
             }

             // Shared platform logic
             if((flags & NPC_SPECIALSOLID) && collision.bottom) {
                 if(flags & NPC_BOUNCYTOP) {
                     player.y_speed = -(1 << CSF);
                     player.grounded = FALSE;
                 } else {
                     playerPlatform = e;
                     playerPlatformTime = 0;
                 }
             }
        }

        // Player Damage
        if(e->attack && !playerIFrames && !tscState) {
            if(!(flags & (NPC_SOLID | NPC_SPECIALSOLID))) {
                // Soft hit box check
                player.hit_box = PLAYER_SOFT_HIT_BOX;
                collided = entity_overlapping(&player, e);
                player.hit_box = PLAYER_HARD_HIT_BOX;
            }
            if(collided) {
                if(flags & NPC_FRONTATKONLY) {
                     // Optimized vertical distance check
                     if(!PLAYER_DIST_Y(e, pixel_to_sub(e->hit_box.top + 3))) {
                         collided = FALSE;
                     } else {
                        if(e->dir) {
                            if(player.x < e->x) collided = FALSE;
                        } else {
                            if(player.x > e->x) collided = FALSE;
                        }
                    }
                }
                if(collided && player_inflict_damage(e->attack)) return 2;
            }
        }
    }

    // 5. Visual Effects
    if(e->damage_value) {
        e->damage_time--;
        // Bitwise optimization for shake
        if(e->shakeWhenHit) e->xoff = (e->damage_time & 3) - 1;
        if(!e->damage_time) {
            if(e->flags & NPC_SHOWDAMAGE) {
                effect_create_damage(e->damage_value, e, 0, 0);
            }
            e->damage_value = 0;
            e->xoff = 0;
        }
    }
    return 0;
}

#ifdef CS_NATIVE_ASM_HOTSPOTS
/* C services for the assembly entity loop. It keeps the list walk, culling,
 * AI dispatch and the ordinary sprite submission; everything else is here. */
#define CS_AT(type,field,offset) (__builtin_offsetof(type,field)==(offset))
_Static_assert(sizeof(Entity)==170 && CS_AT(Entity,next,0) && CS_AT(Entity,attack,14) && CS_AT(Entity,flags,18) &&
    CS_AT(Entity,type,24) && CS_AT(Entity,alwaysActive,26) && CS_AT(Entity,state,27) && CS_AT(Entity,x,33) &&
    CS_AT(Entity,y,37) && CS_AT(Entity,dir,61) && CS_AT(Entity,display_box,72) && CS_AT(Entity,damage_value,76) &&
    CS_AT(Entity,xoff,79) && CS_AT(Entity,hidden,80) && CS_AT(Entity,frame,82) && CS_AT(Entity,sprite,90) &&
    CS_AT(VDPSprite,attr,6) && CS_AT(bounding_box,left,0) && CS_AT(bounding_box,top,1),"Entity assembly layout");
_Static_assert(CS_AT(Entity,timer,29) && CS_AT(Entity,x_speed,57) && sizeof(((Entity *)0)->timer)==2 &&
    BLOCK_WATER==0x20 && BLOCK_SOLID==0x1 && BLOCK_SLOPE==0x10,"water droplet assembly layout");
_Static_assert(sizeof(npc_info_def)==32 && CS_AT(npc_info_def,onFrame,12) && sizeof(EntityMethod)==4,"npc_info assembly layout");
_Static_assert(STATE_DELETE==999 && STATE_DESTROY==998 && (NPC_SHOOTABLE|NPC_SOLID|NPC_SPECIALSOLID)==0x61 &&
    NPC_OPTION2==0x1000 && sizeof(cam_x_int)==2 && sizeof(entity_active_count)==2 && sizeof(moveMeToFront)==1 &&
    sizeof(camera_xmin)==4 && sizeof(camera_xsize)==4,"entity loop assembly constants");
/* Types cs_native_sprite_entity does not draw as one asset frame chosen by
 * type and frame alone (1), or only does without NPC_OPTION2 (2). The
 * assembly sends these, and every type without a plain sprite, to C. */
const uint8_t cs_native_entity_special[409] = {
    [OBJ_X_TREAD]=1,[360+BOSS_MONSTERX]=1,[OBJ_MINICORE]=1,
    [OBJ_CLOUD]=1,[OBJ_CLOUD+1]=1,[OBJ_CLOUD+2]=1,[OBJ_CLOUD4]=1,
    [OBJ_THE_CAST]=1,[360+BOSS_CORE]=1,[360+BOSS_SISTERS]=1,[OBJ_BALLOS_BONE_SPAWNER]=1,
    [OBJ_UDCORE_FRONT]=1,[OBJ_UDCORE_BACK]=1,[OBJ_XP]=2,[OBJ_IRONH_BRICK]=1,
};
extern void cs_entity_clear_asm(Entity *e);
const uint16_t cs_native_boomflash_sprite = CS_SPR_Boomflash;
const uint16_t cs_native_brick_sprite = CS_SPR_IronhBlkSmall;
_Static_assert(OBJ_WATER_DROPLET==73 && CS_AT(Entity,odir,62) && CS_AT(Entity,sprite_count,81),"droplet assembly layout");
_Static_assert(OBJ_IRONH_BRICK==271 && CS_AT(Entity,animtime,84),"small brick assembly layout");
const uint16_t cs_native_sheet_count = CS_NATIVE_SHEET_COUNT;
_Static_assert(sizeof(CSNativeSheet)==8 && CS_AT(CSNativeSheet,sprite,0) && CS_AT(CSNativeSheet,count,2) &&
    CS_AT(CSNativeSheet,offsets,4) && NOSHEET>=CS_NATIVE_SHEET_COUNT,"sheet route assembly layout");
_Static_assert(SHEET_MUCORE==92 && OBJ_CLOUD4==OBJ_CLOUD+3,"sprite submission assembly constants");
void cs_sfx_poll(void);
void cs_entity_poll(void) { cs_sfx_poll(); }
uint16_t cs_entity_view[4]; /* left, width, top, height; see entities_update */
/* The top left of a water droplet's display box from its position, 0 until one
 * was seen, and the same from the camera's corner. */
uint16_t cs_droplet_box[2];
int16_t cs_droplet_origin[2];
/* stage_map_generation at the start of this update and of the one before. */
__attribute__((section(".mos.far.bss.droplets"))) uint16_t cs_droplet_map[2];
void cs_entities_begin(void) {
    uint8_t i, count = 0;
    update_view_cache();
    for(i = 0; i < MAX_BULLETS; ++i) if(playerBullet[i].ttl) active_bullets_idx[count++] = i;
    active_bullet_count = count;
    active_bullets_place();
}
WallRow cs_wall_row;
/* Looks from wall e on. The row must have nothing to react to: see .Leu_idle
 * in port/native/entity_hotspots.S. Only a script or its removal from the list
 * changes a wall, and both ask for a new search. */
void cs_find_wall_row(Entity *e) {
	WallRow row, best = { .first = 1, .more = 0 };
	uint8_t in_row = FALSE;
	for(; e; e = e->next) {
		uint16_t x = (uint32_t)e->x >> 8, y = (uint32_t)e->y >> 8;
		if(e->type != OBJ_MOTION_WALL || e->state || e->damage_value || e->attack || (e->flags & 0x61)) {
			in_row = FALSE;
			continue;
		}
		if(in_row) {
			row.more++;
			if(x < row.left) row.left = x;
			if(x > row.right) row.right = x;
			if(y < row.top) row.top = y;
			if(y > row.bottom) row.bottom = y;
		} else {
			in_row = TRUE;
			row.first = (uint16_t)(uintptr_t)e;
			row.more = 0;
			row.left = row.right = x;
			row.top = row.bottom = y;
		}
		row.last = (uint16_t)(uintptr_t)e;
		if(row.more > best.more) best = row;
	}
	cs_wall_row = best;
}
void cs_entity_front(Entity *e) {
    moveMeToFront = FALSE;
    LIST_REMOVE(entityList, e);
    LIST_PUSH(entityList, e);
}
#else
void entities_update(uint8_t draw) {
    // 16-bit register vars
    register int16_t i; 
    uint16_t new_active_count = 0;
    Entity *e = entityList;
    Entity *next_e; 
    
    // Cache camera to local vars
    update_view_cache();
    int16_t cam_x = cam_x_int;
    int16_t cam_y = cam_y_int;

    // ------------------------------------------------------------------------
    // PHASE 1: PRE-CALCULATION
    // Build a list of active bullet indices.
    // We do NOT cache X/Y coordinates here because bullets have width/height
    // and caching a single point causes collision errors with large bullets.
    // ------------------------------------------------------------------------
    uint8_t bullet_count = 0;
    uint8_t *bidx_ptr = active_bullets_idx;

    for(i = 0; i < MAX_BULLETS; ++i) {
        if(playerBullet[i].ttl) {
            *bidx_ptr++ = i;
            bullet_count++;
        }
    }
    active_bullet_count = bullet_count;
    active_bullets_place();

    // ------------------------------------------------------------------------
    // PHASE 2: ENTITY LOOP
    // ------------------------------------------------------------------------
    while(e) {
#ifdef CS_NATIVE65816
        cs_present_poll();
#endif
        // Cache next pointer immediately. 
        next_e = e->next;

        // 1. Culling
        if(!e->alwaysActive && !entity_on_screen(e)) {
            entity_deactivate(e);
            e = next_e;
            continue;
        }
        
        new_active_count++;

        // 2. AI Update
        ENTITY_ONFRAME(e);
        
        // State Machine Check
        if(e->state == STATE_DELETE) { e = entity_delete(e); e = next_e; continue; }
        if(e->state == STATE_DESTROY) { e = entity_destroy(e); e = next_e; continue; }

        // Cache Entity Data to locals/registers
        int16_t e_x_i = (int16_t)(e->x >> CSF);
        int16_t e_y_i = (int16_t)(e->y >> CSF);
        uint16_t flags = e->flags;

        // 3-5. Bullets, solid reactions, contact damage, damage numbers
        if((flags & (NPC_SHOOTABLE | NPC_SOLID | NPC_SPECIALSOLID)) || e->attack || e->damage_value) {
            uint8_t outcome = cs_entity_interact(e);
            if(outcome == 2) return;
            if(outcome == 1) { e = next_e; continue; }
        }

        // 6. Drawing
        #ifdef CS_NATIVE65816
        if(draw && !e->hidden && (e->type>=409 || cs_native_npc_visible[e->type])) cs_native_sprite_entity(e,e_x_i-cam_x+e->xoff,e_y_i-cam_y);
#else
        if(draw && !e->hidden) {
            int16_t base_x = e_x_i - cam_x + e->xoff;
            
            // Optimization: Rough screen bounds check to skip logic for off-screen sprites
            // SNES width 256. Allow generous buffer (-32 to 288)
            if((uint16_t)(base_x + 32) < 320) {
                int16_t base_y = e_y_i - cam_y;
                
                if(id<128) manual_oam_set(id++, base_x, base_y, 2, 0, 0, 0, 0, 1);

                if(e->sheet != NOSHEET) {
                    int16_t scr_x = base_x - e->display_box.left;
                    int16_t scr_y = base_y - e->display_box.top;
                    
                    sprite_pos(e->sprite[0], scr_x, scr_y);
                    sprite_index(e->sprite[0], e->vramindex + frameOffset[e->sheet][e->frame]);
                    sprite_hflip(e->sprite[0], e->dir);
                    vdp_sprites_add(e->sprite, e->sprite_count);
                } 
                else if(e->tiloc != NOTILOC) {
                    // Optimize pointer chasing
                    const AnimationFrame *f = npc_info[e->type].sprite->animations[0]->frames[e->frame];
                    
                    if(e->frame != e->oframe) {
                        e->oframe = e->frame;
                        TILES_QUEUE(f->tileset->tiles, e->vramindex, e->framesize);
                    }
                    
                    int16_t bx, by;
                    int16_t w = min(f->w, 32);

                    if(e->dir) {
                        bx = base_x + e->display_box.left - w;
                        by = base_y - e->display_box.top;
                        
                        for(i = 0; i < e->sprite_count; i++) {
                            sprite_pos(e->sprite[i], bx, by);
                            sprite_hflip(e->sprite[i], 1);
                            
                            if(w >= f->w) {
                                w = min(f->w, 32);
                                by += 32;
                                bx = base_x + e->display_box.left - w; // Reset X
                            } else {
                                int16_t diff = min(f->w - w, 32);
                                w += diff;
                                bx -= diff; // Move Left
                            }
                        }
                    } else {
                        bx = base_x - e->display_box.left;
                        by = base_y - e->display_box.top;
                        int16_t x_accum = 0;
                        
                        for(i = 0; i < e->sprite_count; i++) {
                            sprite_pos(e->sprite[i], bx + x_accum, by);
                            sprite_hflip(e->sprite[i], 0);

                            x_accum += 32;
                            if(x_accum >= f->w) {
                                x_accum = 0;
                                by += 32;
                            }
                        }
                    }
                    vdp_sprites_add(e->sprite, e->sprite_count);
                }
            }
        }
#endif

        // 7. List Management
        if(moveMeToFront) {
            moveMeToFront = FALSE;
            LIST_REMOVE(entityList, e);
            LIST_PUSH(entityList, e);
        }
        
        // Advance to the pre-calculated next pointer
        e = next_e;
    }
    entity_active_count = new_active_count;
}
#endif
  

void entity_handle_bullet(Entity *e, Bullet *b) {
	//uint16_t flags = e->flags | e->eflags;
	// Destroy the bullet, or if it is a missile make it explode
	if(b->type == WEAPON_MISSILE || b->type == WEAPON_SUPERMISSILE) {
		if(!b->state) {
			bullet_missile_explode(b);
			if((e->flags & NPC_INVINCIBLE) || e->type == OBJ_MA_PIGNON) {
				sound_play(SND_TINK, 5);
			} else {
				if(b->damage < e->health) sound_play(e->hurtSound, 5);
			}
		} else if(e->type == OBJ_MA_PIGNON) {
			// Ma Pignon is invulnerable to missiles
			return;
		}
	} else if(b->type == WEAPON_SPUR || b->type == WEAPON_SPUR_TAIL 
			|| (b->type == WEAPON_BLADE && b->level == 3)) {
		// Don't destroy Spur or Blade L3
		b->hits++;
		if(!(e->flags & NPC_INVINCIBLE) && !(e->damage_time) && b->damage < e->health) {
			sound_play(e->hurtSound, 5);
		}
	} else if(b->type == WEAPON_NEMESIS && b->level < 3) {
        if(e->flags & NPC_INVINCIBLE) {
            bullet_deactivate(b);
            sound_play(SND_TINK, 5);
            return;
        }
        if(b->damage < e->health) {
            if (b->last_hit[0] == e || b->last_hit[1] == e) {
                return;
            } else {
                if (b->last_hit[0] == NULL) {
                    b->last_hit[0] = e;
                } else if (b->last_hit[1] == NULL) {
                    b->last_hit[1] = e;
                } else {
                    b->last_hit[0] = e;
                }
                sound_play(e->hurtSound, 5);
            }
        }
	} else {
        bullet_deactivate(b);
		if(e->flags & NPC_INVINCIBLE) {
			sound_play(SND_TINK, 5);
			effect_create_misc(EFF_HIT, b->x >> CSF, b->y >> CSF, FALSE);
		} else {
			if(b->damage < e->health) sound_play(e->hurtSound, 5);
		}
        //if(b->type == WEAPON_POLARSTAR) {
            //effect_create_misc(EFF_HIT, b->x >> CSF, b->y >> CSF, FALSE);
        //}
	}
	if(!(e->flags & NPC_INVINCIBLE)) {
		if(e->health <= b->damage) {
			if(e->flags & NPC_SHOWDAMAGE) {
				effect_create_damage(e->damage_value - b->damage, NULL, e->x >> CSF, e->y >> CSF);
				e->damage_time = e->damage_value = 0;
			}
			// Killed enemy
			e->health = 0;
			ENTITY_ONDEATH(e);
			if(b->type == WEAPON_SPUR || b->type == WEAPON_SPUR_TAIL) {
				if(--b->damage == 0) b->ttl = 0;
			}
			return;
		}
		// CSE2: spawn 3 CARET_HURT_PARTICLES at midpoint between bullet and NPC
		if(e->damage_time < 14) {
			int16_t mx = ((b->x + e->x) >> 1) >> CSF;
			int16_t my = ((b->y + e->y) >> 1) >> CSF;
			effect_create_misc(EFF_GIB, mx, my, FALSE);
			effect_create_misc(EFF_GIB, mx, my, FALSE);
			effect_create_misc(EFF_GIB, mx, my, FALSE);
		}
		if((e->flags & NPC_SHOWDAMAGE) || e->shakeWhenHit) {
			e->damage_value -= b->damage;
			e->damage_time = 16;
		}
		e->health -= b->damage;
		if(b->type == WEAPON_SPUR || b->type == WEAPON_SPUR_TAIL) {
			if(--b->damage == 0) bullet_deactivate(b);
		}
	}
}

/* Bits 8 to 23 of a position, which cover every stage. */
#define POSITION_MIDDLE(v) ((uint16_t)((uint32_t)(v) >> 8))

/* The first entity from e on that is about on screen. Most of the inactive list
 * is far away: a 16-bit test, one step too generous, spares those the exact one. */
static Entity *next_near(Entity *e, uint16_t left, uint16_t top) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
	return pool_entity(cs_entity_seek_near_asm(e, left, top));
#else
	const uint16_t width = POSITION_MIDDLE(camera_xsize) + 1, height = POSITION_MIDDLE(camera_ysize) + 1;
	while(e && ((uint16_t)(POSITION_MIDDLE(e->x) - left) > width ||
			(uint16_t)(POSITION_MIDDLE(e->y) - top) > height)) e = e->next;
	return e;
#endif
}

void entities_update_inactive() {
	const uint16_t left = POSITION_MIDDLE(camera_xmin), top = POSITION_MIDDLE(camera_ymin);
	Entity *e = next_near(inactiveList, left, top);
	while(e) {
		Entity *next = e->next;
		if(entity_on_screen(e)) entity_reactivate(e);
		e = next_near(next, left, top);
	}
}

void entity_update_collision(Entity *e) {
	if(e->x_speed < 0) {
		collide_stage_leftwall(e);
	} else if (e->x_speed > 0) {
		collide_stage_rightwall(e);
	}
	if(e->grounded) {
		e->grounded = collide_stage_floor_grounded(e);
	} else if(e->y_speed > 0) {
		e->grounded = collide_stage_floor(e);
		return;
	}
	if(e->y_speed < 0) collide_stage_ceiling(e);
}

#ifdef CS_NATIVE_ASM_HOTSPOTS
/* port/native/collide_hotspots.S: assembly leaves that answer the common
 * outcome. 1 means a pool entity in range whose two probed cells are not solid
 * and, for floor and ceiling, no slopes (for a floor check with slopes, nor the
 * centre cell two pixels lower): the C below
 * would return FALSE and change nothing. They call no C; this C calls them,
 * so the compiler sees every call (static-stack frames). */
uint8_t cs_floor_clear_asm(Entity *e);
uint8_t cs_ceiling_clear_asm(Entity *e);
uint8_t cs_leftwall_clear_asm(Entity *e);
uint8_t cs_rightwall_clear_asm(Entity *e);
_Static_assert(CS_AT(Entity,hit_box,68) && CS_AT(bounding_box,left,0) && CS_AT(bounding_box,top,1) &&
    CS_AT(bounding_box,right,2) && CS_AT(bounding_box,bottom,3) && CS_AT(Entity,enableSlopes,65) &&
    sizeof(((Entity *)0)->enableSlopes)==1 && CS_AT(Entity,x_next,41) && CS_AT(Entity,y_next,45) && CS_AT(Entity,dir,61),
    "floor/ceiling assembly layout");
#endif
uint8_t collide_stage_leftwall(Entity *e) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
	if(cs_leftwall_clear_asm(e)) return FALSE;
#endif
	int16_t xoff = e->dir ? e->hit_box.right : e->hit_box.left;
	uint16_t pixel_x = (e->x_next >> CSF) - xoff;
	uint16_t pixel_y = (e->y_next >> CSF);
	uint16_t block_x = pixel_to_block(pixel_x);
	uint16_t block_y1 = pixel_to_block(pixel_y - e->hit_box.top + 3);
	uint16_t block_y2 = pixel_to_block(pixel_y + e->hit_box.bottom - 3);
	uint8_t pxa1 = stage_get_block_type(block_x, block_y1);
	uint8_t pxa2 = stage_get_block_type(block_x, block_y2);
	if(pxa1 == 0x41 || pxa2 == 0x41 || pxa1 == 0x43 || pxa2 == 0x43 ||
			(!((e->flags)&NPC_IGNORE44) && (pxa1 == 0x44 || pxa2 == 0x44))) {
		e->x_speed = 0;
		e->x_next &= ~0x1FF; // Align to pixel
		e->x_next += pixel_to_sub(min((pixel_x & ~0xF) + 16 - pixel_x, 3));
		return TRUE;
	}
	return FALSE;
}

uint8_t collide_stage_rightwall(Entity *e) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
	if(cs_rightwall_clear_asm(e)) return FALSE;
#endif
	int16_t xoff = e->dir ? e->hit_box.left : e->hit_box.right;
	uint16_t pixel_x = (e->x_next >> CSF) + xoff;
	uint16_t pixel_y = (e->y_next >> CSF);
	uint16_t block_x = pixel_to_block(pixel_x);
	uint16_t block_y1 = pixel_to_block(pixel_y - e->hit_box.top + 3);
	uint16_t block_y2 = pixel_to_block(pixel_y + e->hit_box.bottom - 3);
	uint8_t pxa1 = stage_get_block_type(block_x, block_y1);
	uint8_t pxa2 = stage_get_block_type(block_x, block_y2);
	if(pxa1 == 0x41 || pxa2 == 0x41 || pxa1 == 0x43 || pxa2 == 0x43 ||
			(!((e->flags)&NPC_IGNORE44) && (pxa1 == 0x44 || pxa2 == 0x44))) {
		e->x_speed = 0;
		e->x_next &= ~0x1FF;
		e->x_next -= pixel_to_sub(min(pixel_x - (pixel_x & ~0xF), 3));
		return TRUE;
	}
	return FALSE;
}

uint8_t collide_stage_floor(Entity *e) {
	uint16_t pixel_x1, pixel_x2, pixel_x3, pixel_y;
	uint8_t pxa1, pxa2, pxa3;
#ifdef CS_NATIVE_ASM_HOTSPOTS
	if(cs_floor_clear_asm(e)) return FALSE;
#endif
	pixel_x1 = sub_to_pixel(e->x_next) - e->hit_box.left + 1;
	pixel_x2 = sub_to_pixel(e->x_next) + e->hit_box.right - 1;
	pixel_x3 = sub_to_pixel(e->x_next);
	pixel_y = sub_to_pixel(e->y_next) + e->hit_box.bottom;
	pxa1 = stage_get_block_type(pixel_to_block(pixel_x1), pixel_to_block(pixel_y));
	pxa2 = stage_get_block_type(pixel_to_block(pixel_x2), pixel_to_block(pixel_y));
	pxa3 = stage_get_block_type(pixel_to_block(pixel_x3), pixel_to_block(pixel_y + 2));
	if(pxa1 == 0x41 || pxa2 == 0x41 || pxa1 == 0x43 || pxa2 == 0x43 ||
			(!((e->flags)&NPC_IGNORE44) && (pxa1 == 0x44 || pxa2 == 0x44))) {
		if(e == &player && e->y_speed > 0xFF) sound_play(SND_THUD, 2);
		e->y_speed = 0;
		e->y_next = pixel_to_sub((pixel_y&~0xF) - e->hit_box.bottom);
		return TRUE;
	}
	if(!e->enableSlopes) return FALSE;
	uint8_t result = FALSE;
	if((pxa1&0x10) && (pxa1&0xF) >= 4 && (pxa1&0xF) < 6 &&
			(pixel_y&15) >= heightmap[pxa1&1][pixel_x1&15]) {
		if(e == &player && e->y_speed > 0xFF) sound_play(SND_THUD, 2);
		e->y_next = pixel_to_sub((pixel_y&0xFFF0) + 1 +
				heightmap[pxa1&1][pixel_x1&15] - e->hit_box.bottom);
		e->y_speed = 0;
		result = TRUE;
	}
	if((pxa2&0x10) && (pxa2&0xF) >= 6 && (pxa2&0xF) < 8 &&
			(pixel_y&15) >= (uint16_t)(0xF - heightmap[pxa2&1][pixel_x2&15])) {
		if(e == &player && e->y_speed > 0xFF) sound_play(SND_THUD, 2);
		e->y_next = pixel_to_sub((pixel_y&0xFFF0) + 0xF + 1 -
				heightmap[pxa2&1][pixel_x2&15] - e->hit_box.bottom);
		e->y_speed = 0;
		result = TRUE;
	}
	// Extra check in the center
	if(!result && (pxa3 & 0x10)) {
		if((pxa3 & 0xF) >= 4 && ((pixel_y + 2) & 15) >= heightmap[pxa3&3][pixel_x3&15]) {
			if(e == &player && e->y_speed > 0xFF) sound_play(SND_THUD, 2);
			e->y_next = e->y;
			e->y_speed = 0;
			result = TRUE;
		}
	}
	return result;
}

uint8_t collide_stage_slope_grounded(Entity *e) {
	uint16_t pixel_x1, pixel_x2, pixel_x3, pixel_y, queried_row;
	uint8_t pxa1, pxa2, pxa3;
	uint8_t result = FALSE;
	pixel_x1 = sub_to_pixel(e->x_next) - e->hit_box.left + 1;
	pixel_x2 = sub_to_pixel(e->x_next) + e->hit_box.right - 1;
	pixel_x3 = sub_to_pixel(e->x_next);
	// If we are on flat ground and run up to a slope
	pixel_y = sub_to_pixel(e->y_next) + e->hit_box.bottom - 1;
	queried_row = pixel_to_block(pixel_y);
	pxa1 = stage_get_block_type(pixel_to_block(pixel_x1), pixel_to_block(pixel_y));
	pxa2 = pixel_to_block(pixel_x1) == pixel_to_block(pixel_x2) ? pxa1 :
		stage_get_block_type(pixel_to_block(pixel_x2), pixel_to_block(pixel_y));
	if((pxa1&0x10) && (pxa1&0xF) >= 4 && (pxa1&0xF) < 6 &&
			(pixel_y&15) >= heightmap[pxa1&3][pixel_x1&15]) {
		e->y_next = pixel_to_sub((pixel_y&0xFFF0) + 1 +
				heightmap[pxa1&3][pixel_x1&15] - e->hit_box.bottom);
		e->y_speed = 0;
		result = TRUE;
	}
	if((pxa2&0x10) && (pxa2&0xF) >= 6 && (pxa2&0xF) < 8 &&
			(pixel_y&15) >= heightmap[pxa2&3][pixel_x2&15]) {
		e->y_next = pixel_to_sub((pixel_y&0xFFF0) + 1 +
				heightmap[pxa2&3][pixel_x2&15] - e->hit_box.bottom);
		e->y_speed = 0;
		result = TRUE;
	}
	if(result) return TRUE;
	// If we're already on a slope
	/* Neither slope accepted above, so y_next is unchanged. The second
	 * probe is exactly two pixels lower; retain live attributes when that
	 * stays in the same map row. Nothing survives this collision call. */
	pixel_y += 2;
	if(queried_row != pixel_to_block(pixel_y)) {
		pxa1 = stage_get_block_type(pixel_to_block(pixel_x1), pixel_to_block(pixel_y));
		pxa2 = pixel_to_block(pixel_x1) == pixel_to_block(pixel_x2) ? pxa1 :
			stage_get_block_type(pixel_to_block(pixel_x2), pixel_to_block(pixel_y));
	}
	if(pixel_to_block(pixel_y + 2) == pixel_to_block(pixel_y) &&
	   pixel_to_block(pixel_x3) == pixel_to_block(pixel_x1)) pxa3 = pxa1;
	else if(pixel_to_block(pixel_y + 2) == pixel_to_block(pixel_y) &&
	        pixel_to_block(pixel_x3) == pixel_to_block(pixel_x2)) pxa3 = pxa2;
	else pxa3 = stage_get_block_type(pixel_to_block(pixel_x3), pixel_to_block(pixel_y + 2));
	if((pxa1&0x10) && (pxa1&0xF) >= 4 && (pxa1&0xF) < 6 &&
			(pixel_y&15) >= heightmap[pxa1&3][pixel_x1&15]) {
		e->y_next = pixel_to_sub((pixel_y&0xFFF0) + 1 +
				heightmap[pxa1&3][pixel_x1&15] - e->hit_box.bottom);
		e->y_speed = 0;
		result = TRUE;
	}
	if((pxa2&0x10) && (pxa2&0xF) >= 6 && (pxa2&0xF) < 8 &&
			(pixel_y&15) >= heightmap[pxa2&3][pixel_x2&15]) {
		e->y_next = pixel_to_sub((pixel_y&0xFFF0) + 1 +
				heightmap[pxa2&3][pixel_x2&15] - e->hit_box.bottom);
		e->y_speed = 0;
		result = TRUE;
	}
	// Extra check in the center
	if(!result && (pxa3 & 0x10)) {
		if((pxa3 & 0xF) >= 4 && ((pixel_y + 2) & 15) >= heightmap[pxa3&3][pixel_x3&15]) {
			e->y_next = e->y;
			e->y_speed = 0;
			result = TRUE;
		}
	}
	return result;
}

#ifdef CS_NATIVE_ASM_HOTSPOTS
/* port/native/collide_hotspots.S provides collide_stage_floor_grounded and
 * uses this C version for positions outside the range it handles. */
_Static_assert(CS_AT(Entity,x_next,41) && CS_AT(Entity,y_next,45) && CS_AT(Entity,y_speed,59) &&
    CS_AT(Entity,enableSlopes,65) && CS_AT(Entity,hit_box,68) && CS_AT(bounding_box,right,2) &&
    CS_AT(bounding_box,bottom,3) && NPC_IGNORE44==2 && sizeof(stageWidth)==2 && sizeof(stageHeight)==2 &&
    sizeof(stageTable[0])==2 && sizeof(stageBlocks[0])==1 && sizeof(stagePXA)==4 && sizeof(heightmap)==64 &&
    sizeof(((Entity *)0)->y_speed)==2,"floor collision assembly layout");
/* The assembly remembers, per entity address, the last check that found flat
 * ground and changed nothing. While the entity's next position, hit box,
 * flags and slope setting and the map generation are the same, that check
 * would run identically, so its result is returned at once. */
uint8_t cs_floor_cache[180] __attribute__((section(".mos.far.bss.floorcache")));
_Static_assert(sizeof(stage_map_generation)==2 && sizeof(((Entity *)0)->flags)==2,"floor cache key");
uint8_t collide_stage_floor_grounded_c(Entity *e) {
#else
uint8_t collide_stage_floor_grounded(Entity *e) {
#endif
	uint8_t result = FALSE;
	// First see if we are still standing on a flat block
	/* Retain the original full-width coordinate expressions and stage-query
	 * argument conversions. Identical cells have the same live PXA value;
	 * no map state is cached across this call. */
	uint16_t block_x1 = pixel_to_block(sub_to_pixel(e->x_next) - e->hit_box.left);
	uint16_t block_y = pixel_to_block(sub_to_pixel(e->y_next) + e->hit_box.bottom + 1);
	uint8_t pxa1 = stage_get_block_type(block_x1, block_y);
	uint16_t block_x2 = pixel_to_block(sub_to_pixel(e->x_next) + e->hit_box.right);
	uint8_t pxa2 = block_x1 == block_x2 ? pxa1 : stage_get_block_type(block_x2, block_y);
	if(pxa1 == 0x41 || pxa2 == 0x41 || pxa1 == 0x43 || pxa2 == 0x43 ||
		(!((e->flags)&NPC_IGNORE44) && (pxa1 == 0x44 || pxa2 == 0x44))) {
		// After going up a slope and returning to flat land, we are one or
		// two pixels too low. This causes the player to ignore new upward slopes
		// which is bad, so this is a dumb hack to push us back up if we are
		// a bit too low
		if(((sub_to_pixel(e->y_next) + e->hit_box.bottom) & 15) < 4) {
			e->y_next = pixel_to_sub(((sub_to_pixel(e->y_next) + e->hit_box.bottom)&~0xF) -
				e->hit_box.bottom);
		}
		result = TRUE;
	}
	if(e->enableSlopes && collide_stage_slope_grounded(e)) {
		result = TRUE;
	}
	return result;
}

uint8_t collide_stage_ceiling(Entity *e) {
	uint16_t pixel_x1, pixel_x2, pixel_y;
	uint8_t pxa1, pxa2;
#ifdef CS_NATIVE_ASM_HOTSPOTS
	if(cs_ceiling_clear_asm(e)) return FALSE;
#endif
	pixel_x1 = sub_to_pixel(e->x_next) - e->hit_box.left + 2;
	pixel_x2 = sub_to_pixel(e->x_next) + e->hit_box.right - 2;
	// Without the +1 here, quote will clip to the left/right of ceiling tiles
	pixel_y = sub_to_pixel(e->y_next) - e->hit_box.top + 1;
	pxa1 = stage_get_block_type(pixel_to_block(pixel_x1), pixel_to_block(pixel_y));
	pxa2 = stage_get_block_type(pixel_to_block(pixel_x2), pixel_to_block(pixel_y));
	uint8_t result = FALSE;
	if(pxa1 == 0x41 || pxa2 == 0x41 || pxa1 == 0x43 || pxa2 == 0x43 ||
			(!((e->flags)&NPC_IGNORE44) && (pxa1 == 0x44 || pxa2 == 0x44))) {
		e->y_next = pixel_to_sub((pixel_y&~0xF) + e->hit_box.top + 15) + 0x100;
		result = TRUE;
	} else {
		if((pxa1&0x10) && (pxa1&0xF) >= 0 && (pxa1&0xF) < 2 &&
				(pixel_y&15) <= (uint16_t)(0xF - heightmap[pxa1&1][pixel_x1&15])) {
			e->y_next = pixel_to_sub((pixel_y&~0xF) + 0xF -
					heightmap[pxa1&1][pixel_x1&15] + (e->hit_box.top - 1)) + 0x100;
			result = TRUE;
		}
		if((pxa2&0x10) && (pxa2&0xF) >= 2 && (pxa2&0xF) < 4 &&
				(pixel_y&15) <= heightmap[pxa2&1][pixel_x2&15]) {
			e->y_next = pixel_to_sub((pixel_y&~0xF) +
					heightmap[pxa2&1][pixel_x2&15] + (e->hit_box.top - 1)) + 0x100;
			result = TRUE;
		}
	}
	if(result) {
		if(e == &player) {
			e->jump_time = 0;
			if(!playerNoBump && e->y_speed < -SPEED_10(0x200)) {
				sound_play(SND_BONK_HEAD, 2);
				effect_create_misc(EFF_BONKL, (e->x >> CSF) - 4, (e->y >> CSF) - 6, FALSE);
				effect_create_misc(EFF_BONKR, (e->x >> CSF) + 4, (e->y >> CSF) - 6, FALSE);
				if(shoot_cooldown) {
					playerNoBump = TRUE;
				} else {
					e->y_speed = min(-e->y_speed >> 1, e->underwater ? SPEED_8(0x80) : SPEED_8(0xFF));
				}
			} else if(!shoot_cooldown || !joy_down(BUTTON_DOWN)) {
				e->y_speed = 0;
			}
		} else if(e->y_speed < -SPEED_10(0x200)) {
			e->y_speed = min(-e->y_speed >> 1, e->underwater ? SPEED_8(0x80) : SPEED_8(0xFF));
		} else {
			e->y_speed = 0;
		}
	} else if(e == &player) {
		playerNoBump = FALSE;
	}
	return result;
}


#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The whole test below in assembly (entity_hotspots.S, layout asserted at
 * entity_react_to_collision): the compiled C does its 32-bit shifts in
 * about 2k clocks per harmful actor touching range of the player. */
uint8_t cs_entity_overlap_asm(const Entity *a, const Entity *b);
#endif
uint8_t entity_overlapping(Entity *a, Entity *b) {
#ifdef CS_NATIVE_ASM_HOTSPOTS
    if(sizeof(int)==2) return cs_entity_overlap_asm(a, b);
#endif
    int16_t ax, bx, ay, by;
    int16_t a_width_ofs_1, a_width_ofs_2;
    int16_t b_width_ofs_1, b_width_ofs_2;

    // 1. Convert positions to 16-bit pixel coordinates first
    ax = sub_to_pixel(a->x);
    bx = sub_to_pixel(b->x);

    // 2. Resolve Hitbox X offsets based on direction
    //    Ideally, 'dir' should be 0 or 1 so we can use it as an array index 
    //    to avoid branching, but 'if' is better than ternary here.
    if (a->dir) {
        a_width_ofs_1 = a->hit_box.left;
        a_width_ofs_2 = a->hit_box.right;
    } else {
        a_width_ofs_1 = a->hit_box.right;
        a_width_ofs_2 = a->hit_box.left;
    }

    if (b->dir) {
        b_width_ofs_1 = b->hit_box.left;
        b_width_ofs_2 = b->hit_box.right;
    } else {
        b_width_ofs_1 = b->hit_box.right;
        b_width_ofs_2 = b->hit_box.left;
    }

    // 3. Early Exit on X Axis
    // Logic: (ax1 < bx2) && (ax2 > bx1)
    if ( (ax - a_width_ofs_1) >= (bx + b_width_ofs_2) ) return 0;
    if ( (ax + a_width_ofs_2) <= (bx - b_width_ofs_1) ) return 0;

    // 4. Calculate Y only if X overlapped
    ay = sub_to_pixel(a->y);
    by = sub_to_pixel(b->y);

    if ( (ay - a->hit_box.top) >= (by + b->hit_box.bottom) ) return 0;
    if ( (ay + a->hit_box.bottom) <= (by - b->hit_box.top) ) return 0;

    return 1;
}

#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The overlap test below as an assembly leaf (entity_hotspots.S): the C
 * computes all eight 32-bit pixel values first, and almost every call (the
 * prisons' solid blocks, about 5k clocks each) fails the test. */
uint8_t cs_entity_touch_asm(const Entity *a, const Entity *b);
_Static_assert(__builtin_offsetof(Entity,x)==0x21 && __builtin_offsetof(Entity,y)==0x25 &&
    __builtin_offsetof(Entity,x_next)==0x29 && __builtin_offsetof(Entity,y_next)==0x2d &&
    __builtin_offsetof(Entity,dir)==0x3d && __builtin_offsetof(Entity,hit_box)==0x44 &&
    sizeof(((Entity *)0)->x)==4 && sizeof(((Entity *)0)->dir)==1 && CSF==9,"entity touch assembly layout");
#endif
bounding_box entity_react_to_collision(Entity *a, Entity *b) {
	bounding_box result = { 0, 0, 0, 0 };
#ifdef CS_NATIVE_ASM_HOTSPOTS
	if(!cs_entity_touch_asm(a, b)) return result;
#endif
	int16_t ax1 = sub_to_pixel(a->x_next) - (a->dir ? a->hit_box.right : a->hit_box.left),
		ax2 = sub_to_pixel(a->x_next) + (a->dir ? a->hit_box.left : a->hit_box.right),
		ay1 = sub_to_pixel(a->y_next) - a->hit_box.top,
		ay2 = sub_to_pixel(a->y_next) + a->hit_box.bottom,
		bx1 = sub_to_pixel(b->x) - (b->dir ? b->hit_box.right : b->hit_box.left),
		bx2 = sub_to_pixel(b->x) + (b->dir ? b->hit_box.left : b->hit_box.right),
		by1 = sub_to_pixel(b->y) - b->hit_box.top,
		by2 = sub_to_pixel(b->y) + b->hit_box.bottom;
	if(!(ax1 < bx2 && ax2 > bx1 && ay1 < by2 && ay2 > by1)) return result;
	// This is an attempt to fix falling into platforms that are moving up
	if(abs(a->y_speed - b->y_speed) < SPEED_12(0x600)) {
		// Wall reaction
		ax1 = sub_to_pixel(a->x_next) - a->hit_box.left + 1;
		ax2 = sub_to_pixel(a->x_next) + a->hit_box.right - 1;
		ay1 = sub_to_pixel(a->y_next) - a->hit_box.top + 2;
		ay2 = sub_to_pixel(a->y_next) + a->hit_box.bottom - 3;
		if(ay1 < by2 && ay2 > by1) {
			int16_t move1 = pixel_to_sub(bx2 - ax1);
			int16_t move2 = pixel_to_sub(bx1 - ax2);
			if(abs(move1) < abs(move2)) {
				result.left = 1;
				a->x_next += move1;
				if(a->x_speed < 0) a->x_speed = 0;
			} else {
				result.right = 1;
				a->x_next += move2;
				if(a->x_speed > 0) a->x_speed = 0;
			}
		}
		// Floor reaction
		ax1 = sub_to_pixel(a->x_next) - a->hit_box.left + 2;
		ax2 = sub_to_pixel(a->x_next) + a->hit_box.right - 2;
		ay1 = sub_to_pixel(a->y_next) - a->hit_box.top;
		ay2 = sub_to_pixel(a->y_next) + a->hit_box.bottom;
		if(ax1 < bx2 && ax2 > bx1) {
			int16_t move1 = pixel_to_sub(by2 - ay1);
			int16_t move2 = pixel_to_sub(by1 - ay2) + pixel_to_sub(1);
			if(abs(move1) < abs(move2)) {
				result.top = 1;
				a->y_next += move1;
				if(a->y_speed < 0) a->y_speed = 0;
			} else {
				result.bottom = 1;
				a->y_next += move2;
				if(a->y_speed > 0) a->y_speed = 0;
				a->grounded = TRUE;
			}
		}
	} else { // This is 100% copy paste but wall/floor reversed
		// Floor reaction
		ax1 = sub_to_pixel(a->x_next) - a->hit_box.left + 2;
		ax2 = sub_to_pixel(a->x_next) + a->hit_box.right - 2;
		ay1 = sub_to_pixel(a->y_next) - a->hit_box.top;
		ay2 = sub_to_pixel(a->y_next) + a->hit_box.bottom;
		if(ax1 < bx2 && ax2 > bx1) {
			int16_t move1 = pixel_to_sub(by2 - ay1);
			int16_t move2 = pixel_to_sub(by1 - ay2) + pixel_to_sub(1);
			if(abs(move1) < abs(move2)) {
				result.top = 1;
				a->y_next += move1;
				if(a->y_speed < 0) a->y_speed = 0;
			} else {
				result.bottom = 1;
				a->y_next += move2;
				if(a->y_speed > 0) a->y_speed = 0;
				a->grounded = TRUE;
			}
		}
		// Wall reaction
		ax1 = sub_to_pixel(a->x_next) - a->hit_box.left + 1;
		ax2 = sub_to_pixel(a->x_next) + a->hit_box.right - 1;
		ay1 = sub_to_pixel(a->y_next) - a->hit_box.top + 2;
		ay2 = sub_to_pixel(a->y_next) + a->hit_box.bottom - 3;
		if(ay1 < by2 && ay2 > by1) {
			int16_t move1 = pixel_to_sub(bx2 - ax1);
			int16_t move2 = pixel_to_sub(bx1 - ax2);
			if(abs(move1) < abs(move2)) {
				result.left = 1;
				a->x_next += move1;
				if(a->x_speed < 0) a->x_speed = 0;
			} else {
				result.right = 1;
				a->x_next += move2;
				if(a->x_speed > 0) a->x_speed = 0;
			}
		}
	}
	return result;
}

Entity *entity_find_by_id(uint16_t id) {
	Entity *e = next_with_id(entityList, id);
	return e ? e : next_with_id(inactiveList, id);
}

Entity *entity_find_by_event(uint16_t event) {
	Entity *e = next_with_event(entityList, event);
	return e ? e : next_with_event(inactiveList, event);
}

Entity *entity_find_by_type(uint16_t type) {
	return next_with_type(entityList, type);
}

uint16_t entities_count_by_type(uint16_t type) {
    Entity *e;
    uint16_t count=0;
    if(type==OBJ_DOCTOR_SHOT_TRAIL) return active_doctor_trails;
    for(e=next_with_type(entityList,type);e;e=next_with_type(e->next,type)) ++count;
    return count;
}

void entities_clear_by_event(uint16_t event) {
    Entity *e = next_with_event(entityList, event);
    while(e) {
        if((e->flags&NPC_DISABLEONFLAG)) system_set_flag(e->id, TRUE);
        e = next_with_event(entity_delete(e), event);
    }
    e = next_with_event(inactiveList, event);
    while(e) {
        if((e->flags&NPC_DISABLEONFLAG)) system_set_flag(e->id, TRUE);
        e = next_with_event(entity_delete_inactive(e), event);
    }
}

void entities_clear_by_type(uint16_t type) {
    Entity *e = next_with_type(entityList, type);
    while(e) {
        if((e->flags&NPC_DISABLEONFLAG)) system_set_flag(e->id, TRUE);
        e = next_with_type(entity_delete(e), type);
    }
    e = next_with_type(inactiveList, type);
    while(e) {
        if((e->flags&NPC_DISABLEONFLAG)) system_set_flag(e->id, TRUE);
        e = next_with_type(entity_delete_inactive(e), type);
    }
}

void entity_drop_powerup(Entity *e) {
	uint8_t chance = ((random() & 0x3FF) % 10) >> 1;
	// CSE2: Spawn individual XP items with random velocity (trajectory handled by onspawn_energy)
	if(chance >= 2 && e->experience > 0) { // Weapon Energy
		uint8_t count = e->experience;
		while (count)
		{
			int sub_exp;

			if (count >= 20)
			{
				count -= 20;
				sub_exp = 20;
			}
			else if (count >= 5)
			{
				count -= 5;
				sub_exp = 5;
			}
			else if (count >= 1)
			{
				count -= 1;
				sub_exp = 1;
			}

			Entity *exp = entity_create(e->x, e->y, OBJ_XP,
				sub_exp > 6 ? NPC_OPTION2 : 0);
			if(!exp) break; // Fixed SNES entity pool is full.
            exp->experience = sub_exp;
			CS_PRESENT_POLL();

		}
	} else if(chance == 1 && (player_has_weapon(WEAPON_MISSILE) ||
		player_has_weapon(WEAPON_SUPERMISSILE))) { // Missiles
		if(e->experience > 6) {
            Entity *missile = entity_create(e->x, e->y, 86, NPC_OPTION1 | NPC_OPTION2);
            if(missile) missile->experience = 3;
		} else {
            Entity *missile = entity_create(e->x, e->y, 86, NPC_OPTION1);
            if(missile) missile->experience = 1;
		}
	} else { // Heart
		if(e->experience > 6) {
			Entity *heart = entity_create(e->x, e->y, 87, NPC_OPTION1 | NPC_OPTION2);
			if(heart) heart->experience = 6;
		} else {
			Entity *heart = entity_create(e->x, e->y, 87, NPC_OPTION1);
			if(heart) heart->experience = 2;
		}
	}
}

void entity_default(Entity *e, uint16_t type, uint16_t flags) {
	// Depending on the NPC type, apply default values
	e->type = type;
	e->enableSlopes = TRUE;
	e->shakeWhenHit = TRUE;
	e->tiloc = NOTILOC;
	e->sheet = NOSHEET;
	if(type < NPC_COUNT) {
		e->flags = npc_flags(type);
		e->health = npc_hp(type);
		e->attack = npc_attack(type);
		e->experience = npc_xp(type);
		e->deathSound = npc_diesfx(type);
		e->hurtSound = npc_hurtsfx(type);
		npc_hitbox(&e->hit_box, type);
		npc_displaybox(&e->display_box, type);
	} else {
		e->health = 1;
		e->hit_box = (bounding_box) { 8, 8, 8, 8 };
		e->display_box = (bounding_box) { 8, 8, 8, 8 };
	}
    e->flags |= flags;
}

uint8_t get_sprite_count(uint16_t type)
{
    const AnimationFrame *frame = get_animation_frame(type);
    return frame ? frame->numSprite : 0;
}

/* A pool slot still holds what its last entity left. For a water droplet, which
 * comes and goes about once per update, that is a droplet again once the fields
 * that change in its life are reset. Returns 0 when the slot held another. */
static uint8_t renew_droplet(Entity *e, int32_t x, int32_t y) {
	if(e->type != OBJ_WATER_DROPLET || e->id || e->event || e->flags != npc_flags(OBJ_WATER_DROPLET) ||
	   e->vramindex != sheets[SHEET_DROP].index) return FALSE;
	e->state = e->timer = 0;
	e->x = x;
	e->y = y;
	e->x_speed = e->y_speed = 0;
	e->dir = e->odir = 0;
	e->oframe = 255;
	LIST_PUSH(entityList, e); /* always active */
	return TRUE;
}

Entity *entity_create_ext(int32_t x, int32_t y, uint16_t type, uint16_t flags, uint16_t id, uint16_t event) {
    if(type>=NPC_INFO_COUNT) { cs_video_faults |= CS_VIDEO_ENTITY; return NULL; }
	Entity *e=entity_pool_allocate();
	if(!e) return NULL;
	if(type == OBJ_WATER_DROPLET && !(flags | id | event) && renew_droplet(e, x, y)) return e;

#ifdef CS_NATIVE_ASM_HOTSPOTS
	cs_entity_clear_asm(e); /* the same 170 zero bytes */
#else
	memset(e, 0, sizeof(Entity));
#endif
	e->x = x;
	e->y = y;
	e->id = id;
	e->event = event;

	const AnimationFrame *f = get_animation_frame(type);
	e->sprite_count = f ? f->numSprite : 0;
    if(e->sprite_count > MAX_SPRITES_PER_ENTITY) {
        cs_video_faults |= CS_VIDEO_ENTITY;
        e->sprite_count = 0;
    }
	if(!npc_info[type].sprite_count) e->sprite_count = 0;
	
	entity_default(e, type, flags);

	if(f && npc_info[type].sprite_count) {
		if(npc_info[type].sheet != NOSHEET) {
			SHEET_FIND(e->sheet, npc_info[type].sheet);
			e->vramindex = sheets[e->sheet].index;
			e->framesize = sheets[e->sheet].w * sheets[e->sheet].h;
			uint16_t tile_offset = 0;
			uint8_t i;
			for( i = 0; i < e->sprite_count; i++) {
				e->sprite[i] = (VDPSprite) {
					.size = f->vdpSpritesInf[i]->size,
					.attr = TILE_ATTR(npc_info[type].palette,0,0,0,
							e->vramindex + tile_offset)
				};
				tile_offset += f->vdpSpritesInf[i]->numTile;
			}
			e->oframe = 255;
		} else if(npc_info[type].sprite) {
			e->framesize = f->tileset->numTile;
			TILOC_ADD(e->tiloc, e->framesize);
			if(e->tiloc != NOTILOC) {
				e->vramindex = tiloc_index + e->tiloc * 4;
				uint16_t tile_offset = 0;
				uint8_t i;
				for( i = 0; i < e->sprite_count; i++) {
					e->sprite[i] = (VDPSprite) {
						.size = f->vdpSpritesInf[i]->size,
						.attr = TILE_ATTR(npc_info[type].palette,0,0,0,
								e->vramindex + tile_offset)
					};
					tile_offset += f->vdpSpritesInf[i]->numTile;
				}
				e->oframe = 255;
			}
		}
	}

	/*if(type == OBJ_DOOR)
	{

		const AnimationFrame *f = get_animation_frame(type);
		while(true)	{
			for(uint8_t i = 0; i < sprite_count; i++) {
				printf("Door Size %d: %d\n", i, f->vdpSpritesInf[i]->size);
			}
			VBlankIntrWait();
		}
	}*/

#ifdef CS_NATIVE65816
    cs_native_sprite_entity_init(e);
#endif
	ENTITY_ONSPAWN(e);
	if(e->alwaysActive || entity_on_screen(e)) {
		LIST_PUSH(entityList, e);
	} else {
		LIST_PUSH(inactiveList, e);
		if(e->tiloc != NOTILOC) {
			TILOC_FREE(e->tiloc, e->framesize);
			e->tiloc = NOTILOC;
		}
	}
	return e;
}

void entities_replace(uint16_t event, uint16_t type, uint8_t direction, uint16_t flags) {
    const static int flags_to_keep = (NPC_INTERACTIVE | NPC_EVENTONDEATH
                                      | NPC_DISABLEONFLAG | NPC_ENABLEONFLAG | NPC_OPTION2);
	Entity *e = next_with_event(entityList, event);
	while(e) {
		// Need to re-create the structure, the replaced entity may have a different
		// number of sprites
		int32_t x = e->x;
		int32_t y = e->y;
		flags |= e->flags & flags_to_keep;
		uint16_t id = e->id;
		e = entity_delete(e);
		Entity *new = entity_create_ext(x, y, type, flags, id, event);
		if(new) { new->flags |= flags; new->dir = direction; }
		e = next_with_event(e, event);
	}
	e = next_with_event(inactiveList, event);
	while(e) {
		int32_t x = e->x;
		int32_t y = e->y;
		flags |= e->flags & flags_to_keep;
		uint16_t id = e->id;
		e = entity_delete_inactive(e); // So Balrog doesn't delete every entity in the room
		Entity *new = entity_create_ext(x, y, type, flags, id, event);
		if(new) { new->flags |= flags; new->dir = direction; }
		e = next_with_event(e, event);
	}
}

void entities_set_state(uint16_t event, uint16_t state, uint8_t direction) {
	Entity *e = next_with_event(entityList, event);
	while(e) {
		e->dir = direction;
		e->state = state;
		e = next_with_event(e->next, event);
	}
	e = next_with_event(inactiveList, event);
	while(e) {
		e->dir = direction;
		e->state = state;
		e = next_with_event(e->next, event);
	}
}

static void entity_place(Entity *e, uint16_t x, uint16_t y, uint8_t direction) {
	if(!e) return;
	e->dir = direction;
	e->x = block_to_sub(x) + pixel_to_sub(8);
	e->y = block_to_sub(y) + pixel_to_sub(8);
	e->grounded = FALSE;
}

void entities_move(uint16_t event, uint16_t x, uint16_t y, uint8_t direction) {
	entity_place(next_with_event(entityList, event), x, y, direction);
	entity_place(next_with_event(inactiveList, event), x, y, direction);
}

uint8_t entity_exists(uint16_t type) {
	return next_with_type(entityList, type) != NULL;
}

void entities_draw() {
#ifdef CS_NATIVE65816
    /* A stage is less than 16384 pixels wide: bits 8 to 23 have the pixel. */
    int16_t left=camera.x_shifted,top=camera.y_shifted;
    for(const Entity *e=entityList;e;e=e->next) {
        int16_t x,y;
        if(e->hidden) continue;
        /* Nothing is as big as 256 pixels: farther away, nothing shows. */
        x=((int16_t)(e->x>>8)>>1)-left+e->xoff;
        if((uint16_t)(x+256)>=256+SCREEN_WIDTH+256) continue;
        y=((int16_t)(e->y>>8)>>1)-top;
        if((uint16_t)(y+256)>=256+SCREEN_HEIGHT+256) continue;
        if(e->type>=409 || cs_native_npc_visible[e->type]) cs_native_sprite_entity(e,x,y);
    }
#else

    Entity *e = entityList;
    
    // Start OAM allocation after player (index 0)
    // We rely on vdp.c's internal counter, but we need to ensure it skips 0 if player uses it manually.
    // Actually, vdp_sprites_clear() resets to 0. 
    // If player_draw() is called first and uses index 0 manually, we need to make sure vdp_sprites_add
    // doesn't overwrite it. 
    // Ideally, player should also use vdp_sprites_add or increment the counter.
    // For now, let's assume player uses 0, and we should start allocating from 1.
    // Hack: We can just burn index 0 in vdp_sprites_clear or assume player_draw increments it?
    // manual_oam_set doesn't increment the counter automatically.
    // Let's manually reserve index 0 in vdp_sprites_clear or just start loop at 1?
    // Better: manual_oam_set takes an ID. vdp_sprites_add uses a counter.
    // We should sync them.
    
    // For this specific request, let's calculate positions and draw.
    
    // We need a variable to track the next available OAM slot for entities.
    // Since player uses 0, we start at 1.
    uint8_t entity_oam_id = 1;

    while(e) {
        if(!e->hidden && entity_on_screen(e)) {
            const AnimationFrame *f = get_animation_frame(e->type);
            
            // Calculate screen position relative to camera
            // Camera position is in subpixels (CSF)
            int32_t cam_x = camera.x >> CSF;
            int32_t cam_y = camera.y >> CSF;
            int32_t ent_x = e->x >> CSF;
            int32_t ent_y = e->y >> CSF;
            
            // Offset for screen center (assuming 256x224)
            int16_t screen_x = (int16_t)(ent_x - cam_x + (256/2));
            int16_t screen_y = (int16_t)(ent_y - cam_y + (224/2));
            
            // Adjust for display box / visual center if needed
            // e->display_box is often used for culling, but here we center.
            // Usually Cave Story sprites are drawn relative to center-bottom or center.
            // Let's align center: subtract 8 or 16 depending on size?
            // Using the logic from the commented out block in entities_update:
            // int16_t bx = (e->x>>CSF) - camera.x_shifted - e->display_box.left + e->xoff;
            // camera.x_shifted is roughly camera.x >> CSF - SCREEN_HALF_W.
            
            int16_t bx = screen_x - 8 + e->xoff; // -8 to center 16px sprite
            int16_t by = screen_y - 8;           // -8 to center 16px sprite
            
            // Handle direction offset
            if(e->dir) {
                // If flipped, sometimes position needs adjustment?
                // bx = screen_x + e->display_box.left + e->xoff ...
                // Let's stick to simple centering for now.
            }

            // Iterate sprites in the metasprite
            uint16_t tile_offset = 0;
            for(uint8_t i = 0; i < e->sprite_count; i++) {
                if (entity_oam_id >= 128) break;

                // Basic 16x16 sprite assumption
                uint16_t tile = e->vramindex + tile_offset;
                if(e->sheet != NOSHEET) {
                     tile += frameOffset[e->sheet][e->frame];
                }
                
                // Add sub-sprite offset from AnimationFrame if available
                // f->vdpSpritesInf[i]->x / y
                int16_t final_x = bx;
                int16_t final_y = by;
                
                if (f && i < f->numSprite) {
                    // Adjust position based on frame definition
                    if (e->dir) {
                        // Flipped X layout logic... simplified here:
                        final_x -= (f->vdpSpritesInf[i]->x); // Approximate flip
                    } else {
                        final_x += f->vdpSpritesInf[i]->x;
                    }
                    final_y += f->vdpSpritesInf[i]->y;
                    
                    // Add tile offset
                    tile_offset += f->vdpSpritesInf[i]->numTile;
                }

                // Call Manual OAM Set
                // Priority 2 (below player), Palette from NPC info
                // Size 1 (16x16)
                manual_oam_set(entity_oam_id++, 
                               final_x, 
                               final_y, 
                               2,               // Priority
                               e->dir,          // HFlip (1=Right usually)
                               0,               // VFlip
                               tile, 
                               npc_info[e->type].palette, 
                               1);              // Size (Large)
            }
        }
        e = e->next;
    }

#endif
}
void generic_npc_states(Entity *e) {
	switch(e->state) {
		case 0:		// stand
		{
			e->frame = 0;
			e->x_speed = 0;
			e->y_speed = 0;
			if(e->type != OBJ_KAZUMA) {
				RANDBLINK(e, 3, 200);
			}
		}
		break;
		case 3:		// walking
		case 4:
		{
			static const uint8_t f[] = { 1, 0, 2, 0 };
			if(++e->animtime >= 32) e->animtime = 0;
			e->frame = f[e->animtime >> 3];
			MOVE_X(SPEED_10(0x200));
		}
		break;
		case 5:		// face away
		{
			e->frame = e->type == OBJ_KAZUMA ? 3 : 4;
			e->x_speed = 0;
		}
		break;
		case 8:		// walk (alternate state used by OBJ_NPC_JACK)
		{
			if (e->type == OBJ_JACK) {
				e->state = 4;
				e->frame = 1;
			}
		}
		break;
	}
}
