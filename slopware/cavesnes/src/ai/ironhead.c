#include "ai_common.h"

#define ARENA_TOP				2
#define ARENA_BOTTOM			13

#define IRONH_SPAWN_FISHIES		100
#define IRONH_SWIM				250
#define IRONH_DEFEATED			1000

#define player_hit	curly_target_time
#define dir2		jump_time

void onspawn_ironhead(Entity *e) {
	e->alwaysActive = TRUE;
	e->attack = 10;
	e->health = 400;
	e->hit_box = (bounding_box) { 20, 8, 20, 8 };
	e->display_box = (bounding_box) { 28, 12, 28, 12 };
	e->hurtSound = SND_ENEMY_HURT_COOL;
	e->state = IRONH_SPAWN_FISHIES;
	// Match CSE2: start by coming from left (CSE2 direct=2 -> dir2=1)
	e->dir2 = 1;
	// Keep track if player gets hurt
	player_hit = FALSE;
}

void ondeath_ironhead(Entity *e) {
	e->state = IRONH_DEFEATED;
	tsc_call_event(1000);
	bossEntity = NULL;
}

void ai_ironhead(Entity *e) {
	if(!player_hit && playerIFrames) player_hit = TRUE;
	switch(e->state) {
		case IRONH_SPAWN_FISHIES:
		{
			e->dir = 1;
			e->timer = 0;
			e->state++;
		} /* fallthrough */
		case IRONH_SPAWN_FISHIES+1:		// wave of fishies comes in
		{
			if (++e->timer > 50) {
				e->timer = 0;
				e->state = IRONH_SWIM;
			}
			if ((e->timer & 3) == 1) {	// CSE2: act_wait % 4 == 0, spawn every 4 frames
				entity_create(pixel_to_sub((15 + (random() & 3)) << 4),	// CSE2: x=15-18 tiles
						  	pixel_to_sub((2 + (random() & 11)) << 4),	// CSE2: y=2-13 tiles
						  	OBJ_IRONH_FISHY, 0);
			}
		}
		break;
		case IRONH_SWIM:		// swimming attack
		{
			e->state++;
			if (e->dir2) {	// coming up on player from left
				e->x = 0x1e000;
				e->y = player.y;
			} else {	// returning from right side of screen
				e->x = 0x5a000;
				e->y = pixel_to_sub((5 + (random() & 7)) << 4);
			}
			
			e->x_mark = e->x;
			e->y_mark = e->y;
			
			e->y_speed = -SPEED_10(0x200) + SPEED_10(random() & 0x3FF);
			e->x_speed = -SPEED_10(0x200) + SPEED_10(random() & 0x3FF);
			
			e->flags |= NPC_SHOOTABLE;
		} /* fallthrough */
		case IRONH_SWIM+1:
		{
			ANIMATE(e, 8, 4,3,2,3,4,1,0,1);
			if (e->dir2) {
				e->x_mark += SPEED_12(0x400);
			} else {
				e->x_mark -= SPEED_10(0x200);
				e->y_mark += (e->y_mark < player.y) ? SPEED_10(0x200): -SPEED_10(0x200);
			}
			
			e->x_speed += (e->x > e->x_mark) ? -8 : 8;
			e->y_speed += (e->y > e->y_mark) ? -8 : 8;
			
			LIMIT_Y(SPEED_10(0x200));
			
			if (e->dir2) {
				if (e->x > 0x5a000) {
					e->dir2 = 0;
					e->state = IRONH_SPAWN_FISHIES;
				}
			} else {
				if (e->x < 0x22000) {
					e->dir2 = 1;
					e->state = IRONH_SPAWN_FISHIES;
				}
			}
			
			if (!e->dir2) {
				// fire bullets at player when retreating
				switch(++e->timer) {
					case 300:
					case 310:
					case 320:
					{
						Entity *shot = entity_create(e->x, e->y, OBJ_IRONH_SHOT, 0);
						shot->x_speed = -3 + ((random() & 3) << CSF);
						shot->y_speed = -3 + ((random() & 7) << CSF);
						sound_play(SND_EM_FIRE, 5);
					}
					break;
				}
			}
		}
		break;
		case IRONH_DEFEATED:
		{
			sound_play(SND_EXPL_SMALL, 8);
			e->state = IRONH_DEFEATED+1;
			e->flags &= ~NPC_SHOOTABLE;
			e->frame = 5;
			e->attack = 0;
			e->x_mark = e->x;
			e->y_mark = e->y;
			e->x_speed = e->y_speed = 0;
			e->timer = 0;
			// I believe the screen should flash here since objects get deleted
			SCREEN_FLASH(3);
			// CSE2: spawn 32 smoke particles on defeat
			for(uint8_t i=0;i<32;i++) {
				effect_create_smoke((e->x>>CSF) - 32 + (random() & 63), (e->y>>CSF) - 16 + (random() & 31));
			}
			entities_clear_by_type(OBJ_IRONH_FISHY);
			entities_clear_by_type(OBJ_IRONH_BRICK);
			entities_clear_by_type(OBJ_BRICK_SPAWNER);
			camera_shake(20);
		} /* fallthrough */
		case IRONH_DEFEATED+1:			// retreat back to left...
		{
			e->x_mark -= (1<<CSF);
			
			e->x = e->x_mark - 1 + ((random() & 1) << CSF);
			e->y = e->y_mark - 1 + ((random() & 1) << CSF);
			
			if((++e->timer & 3) == 0) {
				effect_create_smoke((e->x>>CSF) - 32 + (random() & 63), (e->y>>CSF) - 16 + (random() & 31));
			}
		}
		break;
	}
	
	entity_step(e);
}

#ifdef CS_NATIVE_ASM_HOTSPOTS
/* port/native/entity_hotspots.S: the usual update of a fish or brick. 0: it is
 * another case, and the C below runs. */
extern uint8_t cs_ironh_fishy_asm(Entity *e);
extern uint8_t cs_ironh_brick_asm(Entity *e);
_Static_assert(__builtin_offsetof(Entity,animtime)==84&&__builtin_offsetof(Entity,sprite)==90&&
    __builtin_offsetof(VDPSprite,y)==0&&__builtin_offsetof(VDPSprite,x)==8&&
    __builtin_offsetof(cameraStruct,x)==0&&__builtin_offsetof(cameraStruct,x_shifted)==24,"fish and brick assembly layout");
static __attribute__((noinline)) void fishy_c(Entity *e);
static __attribute__((noinline)) void brick_c(Entity *e);
void ai_ironh_fishy(Entity *e) {if(!cs_ironh_fishy_asm(e))fishy_c(e);}
void ai_ironh_brick(Entity *e) {if(!cs_ironh_brick_asm(e))brick_c(e);}
static void fishy_c(Entity *e) {
#else
void ai_ironh_fishy(Entity *e) {
#endif
	entity_plan_step(e);
	switch(e->state) {
		case 0:
		{
			e->state = 10;
			e->animtime = 0;
			e->y_speed = -SPEED_10(0x200) + SPEED_10(random() & 0x3FF);
			e->x_speed = SPEED_12(0x800);
		} /* fallthrough */
		case 10:			// harmless fishy
		{
			ANIMATE(e, 3, 0,1);	// CSE2: ani_wait > 2 (every 3 frames)
			if (e->x_speed < 0) {
				e->attack = 3;
				e->state = 20;
				/* ANIMATE(e,1,2,3) indexes its two frames by animtime, which
				   is still 0..5 from the slower cycle: one frame read past the
				   table (missing art on the native build). CSE2 continues
				   from frame 2. */
				e->animtime = 0;
			}
		}
		break;
		case 20:			// puffer fish
		{
			ANIMATE(e, 1, 2,3);	// CSE2: ani_wait > 0 (every 1 frame)
		}
		break;
	}
	
	if (e->y_speed < 0 && collide_stage_ceiling(e)) e->y_speed = SPEED_10(0x200);
	if (e->y_speed > 0 && collide_stage_floor(e)) e->y_speed = -SPEED_10(0x200);
	e->x_speed -= SPEED_8(0x0c);
	entity_take_step(e);
	
	if (e->x_speed < 0 && e->x < camera.x - pixel_to_sub(SCREEN_HALF_W)) 
			e->state = STATE_DELETE;
}

void ai_ironh_shot(Entity *e) {
	if (!e->state) {
		e->dir = 1;
		if (++e->timer > 20) {
			e->state = 1;
			e->x_speed = e->y_speed = 0;
			e->timer2 = 0;
		}
	} else {
		e->x_speed += SPEED(0x20);
	}
	
	ANIMATE(e, 1, 0,1,2);	// CSE2: ani_wait > 0 (every 1 frame)
	
	if (++e->timer2 > 100 && !entity_on_screen(e)) {
		e->state = STATE_DELETE;
	}
	
	if ((e->timer2 & 3)==1) sound_play(SND_IRONH_SHOT_FLY, 3);
	
	entity_step(e);
}


void ai_brick_spawner(Entity *e) {
	if (!e->state) {
		e->state = 1;
		e->timer = TIME_8(30) + TIME_8(random() & 127);
	}
	
	if (!e->timer) {	// time to spawn a block
		e->state = 0;
		Entity *brick = entity_create(e->x, e->y - pixel_to_sub(16) + pixel_to_sub((random() & 31)), 
				OBJ_IRONH_BRICK, 0);
		brick->dir = e->dir;
	} else e->timer--;
}

#ifdef CS_NATIVE_ASM_HOTSPOTS
static void brick_c(Entity *e) {
#else
void ai_ironh_brick(Entity *e) {
#endif
	if (!e->state) {
		uint8_t r = mod10[random() & 15];
		if (r) {
			e->frame = e->oframe = 255;
			e->vramindex = sheets[e->sheet].index + 16 + (r & 3) * 4;
			e->sprite[0].size = SPRITE_SIZE(2, 2);
			e->sprite[0].attr = TILE_ATTR(PAL2,0,0,0,e->vramindex);
			e->hit_box = e->display_box = (bounding_box) { 8, 8, 8, 8 };
			e->sheet = NOSHEET;
#ifdef CS_NATIVE65816
			/* The native renderer has no raw VRAM tiles; it draws brick r&3 of
			   the source sheet's four small bricks (SPR_IronhBlkSmall). */
			e->animtime = r & 3;
#endif
		} else {
			e->hit_box = e->display_box = (bounding_box) { 16, 16, 16, 16 };
		}
		
		e->x_speed = SPEED_8(0xFF) + SPEED_8(random() & 0xFF);
		e->x_speed *= e->dir ? 2 : -2;
		
		e->y_speed = -SPEED_10(0x200) + SPEED_10(random() & 0x3FF);
		e->state = 1;
	}
	
	// bounce off the walls
	if (e->y_speed < 0 && e->y <= (16<<CSF)) {
		//effect(e->CenterX(), e->y, EFFECT_BONKPLUS);
		e->y_speed = -e->y_speed;
	}
	
	if (e->y_speed > 0 && (e->y + pixel_to_sub(e->hit_box.bottom) >= pixel_to_sub(239))) {
		//effect(e->CenterX(), e->Bottom(), EFFECT_BONKPLUS);
		e->y_speed = -e->y_speed;
	}
	
	
	if ((e->x_speed < 0 && (e->x < -0x2000)) ||
		(e->x > pixel_to_sub(stageWidth * 16))) {
		e->state = STATE_DELETE;
	}
	entity_step(e);
	
	// Have to manually add the small one
	if(e->frame == 255) {
		sprite_pos(e->sprite[0],
				(e->x>>CSF) - (camera.x>>CSF) + SCREEN_HALF_W - e->display_box.left,
				(e->y>>CSF) - (camera.y>>CSF) + SCREEN_HALF_H - e->display_box.top);
	vdp_sprite_add(&e->sprite[0]);
	}
}

void ai_ikachan_spawner(Entity *e) {
	switch(e->state) {
		case 0:
		{
			// oops player got hurt--no ikachans for you!
			// the deletion of the object causes the flag matching it's id2 to be set,
			// which is how the scripts know not to give the alien medal.
			if (player_hit)
				e->state = STATE_DELETE;
		}
		break;
		
		case 10:	// yay spawn ikachans!
		{
			e->timer++;
			if ((e->timer & 3) == 1) {
				entity_create(e->x, e->y + pixel_to_sub(-1 + (((random() & 15) << 4))), OBJ_IKACHAN, 0);
			}
		}
		break;
	}
}

void ai_ikachan(Entity *e) {
	switch(e->state) {
		case 0:
		{
			e->state = 1;
			e->timer = 3 + (random() & 15);
		} /* fallthrough */
		case 1:		// he pushes ahead
		{
			if (--e->timer == 0) {
				e->state = 2;
				e->timer = 10 + (random() & 31);
				e->frame = 1;
				e->x_speed = 0x600;
			}
		}
		break;
		
		case 2:		// after a short time his tentacles look less whooshed-back
		{
			if (--e->timer == 0) {
				e->state = 3;
				e->timer = 10 + (random() & 31);
				e->frame = 2;
				e->y_speed = -0x100 + (random() & 0x1FF);
			}
		}
		break;
		
		case 3:		// gliding
		{
			if (--e->timer == 0) {
				e->state = 1;
				e->timer = 1;
				e->frame = 0;
			}
			
			e->x_speed -= 0x10;
		}
		break;
	}
	
	entity_step(e);
	
	if (e->x > pixel_to_sub(720)) e->state = STATE_DELETE;
}
