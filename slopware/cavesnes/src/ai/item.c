#include "ai_common.h"

#define left_gravity	underwater

void onspawn_energy(Entity *e) {
	if(!(e->flags & NPC_OPTION2)) {
		// Small energy
		e->display_box = (bounding_box) { 4,4,4,4 };
	} else {
		// Big energy
		SHEET_FIND(e->sheet, SHEET_ENERGYL);
		e->vramindex = sheets[e->sheet].index;
		e->framesize = 4;
		e->sprite[0].size = SPRITE_SIZE(2, 2);
		e->display_box = (bounding_box) { 8,8,8,8 };
	}
	e->left_gravity = (stageID == STAGE_WATERWAY_BOSS || stageID == STAGE_OUTER_WALL);
	// CSE2 ActNpc001: xm = Random(-0x200, 0x200), ym = Random(-0x400, 0)
	e->x_speed = (int16_t)((random() % 0x401) - 0x200);  // -0x200 to 0x200
	e->y_speed = (int16_t)((random() % 0x401) - 0x400);  // -0x400 to 0
	e->dir = (random() & 1) ? 0 : 2; // CSE2: Random(0,1) for animation direction
	e->alwaysActive = TRUE;
}

/* ex, ey: the energy's position in pixels. */
static uint8_t collide_player(uint16_t ex, uint16_t ey, uint8_t reach) {
	uint16_t px = player.x >> CSF;
	uint16_t py = player.y >> CSF;
	uint16_t box = 7 + reach;
	return px > ex - box && px < ex + box && py > ey - box && py < ey + box;
}
#define ENERGY_WALL(block) ((block) == 0x41 || (block) == 0x43)

static __attribute__((noinline)) void energy_update(Entity *e) {
	if(++e->animtime >= 3) {
		e->animtime = 0;
		if(++e->frame > 5) e->frame = 0;
	}
	/* Whole pixels fit 16 bits: the map is looked up with these, not e->x. */
	int16_t x = sub_to_pixel(e->x), y = sub_to_pixel(e->y);
	uint16_t timer = ++e->timer;
	if((timer & 1) && collide_player(x, y, e->display_box.left)) {
		Weapon *w = &playerWeapon[currentWeapon];
		if(w->type != WEAPON_SPUR && w->level == 3 && 
				w->energy + e->experience > weapon_info[w->type].experience[w->level-1]) {
			w->energy = weapon_info[w->type].experience[w->level-1];
		} else {
			w->energy += e->experience;
		}
		if(w->level < 3 && w->energy >= weapon_info[w->type].experience[w->level-1]) {
			sound_play(SND_LEVEL_UP, 5);
			entity_create(player.x, player.y, 
						cfg_language == LANG_JA ? OBJ_LEVELUP_JA : OBJ_LEVELUP, 0);
			w->energy -= weapon_info[w->type].experience[w->level-1];
			w->level++;
			sheets_refresh_weapon(w);

		} else {
			sound_play(SND_GET_XP, 5);
			player.damage_time = 30;
			player.damage_value += e->experience;
		}
		e->state = STATE_DELETE;
	} else {
		if(timer > 550) {
			e->state = STATE_DELETE;
			return;
		} else if(timer > 500) {
			e->hidden = (timer & 3) > 1;
		}

		int16_t x_speed = e->x_speed, y_speed = e->y_speed;
		if(e->left_gravity) {
			x_speed -= 6;
			if(stage_get_block_type((x - 4) >> 4, y >> 4) == 0x41) x_speed = 0xFF;
		} else {
			// CSE2 ActNpc001: gravity FIRST
			if(y_speed < 0x5FF) y_speed += 0x2A;

			// CSE2: speed caps at ±0x5FF
			if(x_speed > 0x5FF) x_speed = 0x5FF;
			if(x_speed < -0x5FF) x_speed = -0x5FF;
			if(y_speed > 0x5FF) y_speed = 0x5FF;
			if(y_speed < -0x5FF) y_speed = -0x5FF;

			// CSE2: floor bounce (flag & 8 = one-shot collision event)
			uint8_t top = e->display_box.top, touching = FALSE;
			uint8_t block_below = stage_get_block_type(x >> 4, (y + top) >> 4);
			uint8_t block_above = stage_get_block_type(x >> 4, (y - top) >> 4);
			if(ENERGY_WALL(block_below)) {
				touching = TRUE;
				// CSE2: bounce only when falling (ym >= 0), not while already bouncing up.
				//       flag & 8 in CSE2 is a one-shot edge event set by the collision engine.
				if(y_speed >= 0) {
					// CSE2: ym = -0x280, xm = 2*xm/3
					y_speed = -0x280;
					x_speed = 2 * x_speed / 3;
					sound_play(SND_XP_BOUNCE, 0);
				}
			} else if(block_below & BLOCK_SLOPE) {
				uint8_t index = block_below & 0xF;
				touching = TRUE;
				if(index >= 4) {
					int8_t overlap = ((y + 4) & 15) - heightmap[index & 3][x & 15];
					if(overlap >= 0) {
						e->y -= pixel_to_sub(overlap);
						y -= overlap;
						// CSE2: bounce only when falling (ym >= 0)
						if(y_speed >= 0) {
							y_speed = -0x280;
							x_speed = 2 * x_speed / 3;
							sound_play(SND_XP_BOUNCE, 0);
						}
					}
				}
			} else if(ENERGY_WALL(block_above)) {
				// CSE2: ceiling bounce only if moving up (ym < 0)
				if(y_speed < 0) y_speed = -y_speed;
			}

			// Sample each wall once; preserve CSE2 direction-sensitive bounce.
			uint8_t left = stage_get_block_type((x - 4) >> 4, (y - 1) >> 4);
			uint8_t right = stage_get_block_type((x + 4) >> 4, (y - 1) >> 4);
			if(ENERGY_WALL(left)) {
				touching = TRUE;
				if(x_speed < 0) x_speed = -x_speed;
			}
			if(ENERGY_WALL(right)) {
				touching = TRUE;
				if(x_speed > 0) x_speed = -x_speed;
			}
			if(!touching) e->timer2 = 0;
			else if(++e->timer2 > 2) e->y -= 1 << CSF;
		}
		e->x_speed = x_speed;
		e->y_speed = y_speed;

		// CSE2: movement LAST
		e->x += x_speed;
		e->y += y_speed;
	}
}

#ifdef CS_NATIVE_ASM_HOTSPOTS
/* The usual update, a crystal in the open: port/native/collide_hotspots.S. */
extern uint8_t cs_energy_fall_asm(Entity *e);
void ai_energy(Entity *e) {
	if(!cs_energy_fall_asm(e)) energy_update(e);
}
#else
void ai_energy(Entity *e) {
	energy_update(e);
}
#endif

void onspawn_powerup(Entity *e) {
	if(e->flags & NPC_OPTION1) {
		e->alwaysActive = TRUE;
		e->frame = (e->flags & NPC_OPTION2) ? 2 : 0;
	} else {
		e->x_mark = sub_to_block(e->x);
		e->y_mark = sub_to_block(e->y);
		e->hidden = TRUE;
	}
}

void ai_missile(Entity *e) {
	if(e->flags & NPC_OPTION1) {
		if(++e->animtime > 2) {
			e->animtime = 0;
			e->frame ^= 1;
		}
		if(stageID == STAGE_WATERWAY_BOSS || stageID == STAGE_OUTER_WALL) {
			e->x_speed -= 6;
			entity_step_x(e);
		}
		if(e->timer > 550) {
			e->state = STATE_DELETE;
			return;
		} else if(e->timer > 500) {
			e->hidden = (e->timer & 2);
		}
	} else if(!e->state) {
		// Hide the sprite when under a breakable block
		// Reduces unnecessary lag in sand zone
		if(stage_get_block_type(e->x_mark, e->y_mark) != 0x43) {
			e->hidden = FALSE;
			e->state++;
		}
	}
	// Increases missile ammo, plays sound and deletes itself
	if((++e->timer & 1) && entity_overlapping(&player, e)) {
		// Find missile or super missile
		Weapon *w = player_find_weapon(WEAPON_MISSILE);
		if(!w) w = player_find_weapon(WEAPON_SUPERMISSILE);
		// If we found either increase ammo
		if(w) {
			// OPTION2 is large pickup
			w->ammo += e->experience;
			if(w->ammo >= w->maxammo) w->ammo = w->maxammo;
		}
		sound_play(SND_GET_MISSILE, 5);
		e->state = STATE_DELETE;
	}
}

void ai_heart(Entity *e) {
	if(e->flags & NPC_OPTION1) {
		if(++e->animtime > 2) {
			e->animtime = 0;
			e->frame ^= 1;
		}
		if(stageID == STAGE_WATERWAY_BOSS || stageID == STAGE_OUTER_WALL) {
			e->x_speed -= 6;
			entity_step_x(e);
		}
		if(e->timer > 550) {
			e->state = STATE_DELETE;
			return;
		} else if(e->timer > 500) {
			e->hidden = (e->timer & 2);
		}
	} else if(!e->state) {
		// Hide the sprite when under a breakable block
		// Reduces unnecessary lag in sand zone
		if(stage_get_block_type(e->x_mark, e->y_mark) != 0x43) {
			e->hidden = FALSE;
			e->state++;
		}
	}
	// Increases health, plays sound and deletes itself
	if((++e->timer & 1) && entity_overlapping(&player, e)) {
        player.health += e->experience;
		// Don't go over max health
		if(player.health >= playerMaxHealth) player.health = playerMaxHealth;
		sound_play(SND_HEALTH_REFILL, 5);
		e->state = STATE_DELETE;
	}
}

void onspawn_hiddenPowerup(Entity *e) {
	e->flags |= NPC_SHOOTABLE;
}

void ai_hiddenPowerup(Entity *e) {
	if(e->health < 990) {
		effect_create_smoke(sub_to_pixel(e->x), sub_to_pixel(e->y));
		sound_play(SND_EXPL_SMALL, 5);
		if(e->flags & NPC_OPTION2) {
			Entity *missile = entity_create(e->x, e->y, OBJ_MISSILE, e->flags & ~(NPC_OPTION2|NPC_SHOOTABLE));
            if(missile) missile->experience = 2;
		} else {
			Entity *heart = entity_create(e->x, e->y, OBJ_HEART, e->flags & ~(NPC_SHOOTABLE));
            if(heart) heart->experience = 2;
		}
		e->state = STATE_DELETE;
	}
}
