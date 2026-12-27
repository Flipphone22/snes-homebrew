#pragma once
/* A normal zombie uses type 0, a devil uses type 1. A pack stores its live
 * member mask in type's high nibble. Members occupy the four distinct tiles
 * around the entity centre; their HP remains independent. */
extern uint8_t pack_entities,pack_motion_mask,pack_hit_member,pack_defer_split;
extern uint16_t population_alive;
extern uint8_t pack_cursor;
#ifdef PACK_RULES_IMPL
static void pack_settle(void);
static uint8_t pack_size(uint8_t mask);
static uint8_t pack_spawn(uint8_t i,uint8_t amount);
static uint8_t pack_fits(uint8_t i,int x,int y);
static uint8_t pack_contact(uint8_t i,uint8_t target);
static uint8_t pack_terrain(uint8_t mask,int x,int y,uint8_t props);
static void game_hit_enemy_one(uint8_t i,uint8_t damage,uint8_t owner,int8_t dx,int8_t dy,uint8_t power);
static void pack_claim(uint8_t i);
static void pack_release(uint8_t i);
static void pack_move(uint8_t i,uint16_t x,uint16_t y);
static uint8_t pack_point(uint8_t i,int x,int y);
static uint8_t pack_rail_test(uint8_t shot,uint8_t i,uint8_t member);
static void pack_rail_clear(uint8_t shot);
static void pack_damage(uint8_t i,uint8_t damage,uint8_t owner,int8_t dx,int8_t dy,uint8_t power);
static void pack_blast(uint8_t i,uint16_t x,uint16_t y,uint8_t radius,uint8_t damage,uint8_t owner);
static uint16_t game_population(void);
#endif
#ifdef SNES
uint8_t native_crowd_fits_one(void),native_fits_one(void);
void native_crowd_claim_one(void),native_crowd_release_one(void);
void native_pack_claim(void),native_pack_release(void);
uint8_t native_pack_fits(void);
uint8_t game_pack_fits_impl(void),game_pack_terrain_impl(void);
void game_pack_claim_impl(void),game_pack_release_impl(void),game_pack_commit_impl(void);
void game_pack_damage_impl(void),game_pack_blast_impl(void);
void game_pack_rail_clear_impl(void);
uint8_t game_pack_contact_impl(void);
uint8_t game_pack_rail_test_impl(void);
#endif
