#pragma once
#include <stdint.h>
#include <stdbool.h>

#ifndef ORE_VALUE_MULTIPLIER
#define ORE_VALUE_MULTIPLIER 1
#endif
#if ORE_VALUE_MULTIPLIER != 1 && ORE_VALUE_MULTIPLIER != 50
#error Unsupported ore value multiplier
#endif

#define WORLD_W 16
#define WORLD_H 640
#define WORLD_CELLS (WORLD_W * WORLD_H)
// Bank-7F WRAM: tile IDs, then remaining health (0=unhit). Ladder cells instead
// store bit 7 set, remaining health in bits 4-5 (0=unhit), placement length-1
// in bits 2-3, and offset within that placement in bits 0-1.
#define DAMAGE_BASE WORLD_CELLS
#define SURFACE 6
#define SHOP_X 12
#define SHOP_W 2
#define MAX_PACK 32
#define MAX_DROPS 4
#define SHOP_ITEMS 11
#define SHOP_JET_BOOSTER 10
#define ORE_COUNT 18
#define STATION_COUNT 4
#define TERRAIN_FIRST 128
#define TERRAIN_LAST 143
#define CORE_ROW 612
#define CORE_X 8
#define SEAM_1_ROW 176
#define SEAM_2_ROW 336
#define SEAM_3_ROW 496
#define LAMP_FUEL_TICKS 90
#define JET_FUEL_TICKS 10
#define STARTING_FUEL 160
#define DRILL_HITS_PER_FUEL 3
#define CORE_ANIMATION_TICKS 60
enum { FX_HIT=1, FX_BREAK, FX_BLOCKED };
typedef struct { uint16_t y; uint8_t x,timer,kind; } MiningFeedback;
extern MiningFeedback mining_feedback;
extern uint8_t core_animation;
#define KEY_B 0x8000
#define KEY_Y 0x4000
#define KEY_SELECT 0x2000
#define KEY_START 0x1000
#define KEY_UP 0x0800
#define KEY_DOWN 0x0400
#define KEY_LEFT 0x0200
#define KEY_RIGHT 0x0100
#define KEY_A 0x0080
#define KEY_X 0x0040
#define KEY_L 0x0020
#define KEY_R 0x0010

enum { TITLE, PLAY, SHOP, BUILD, PAUSE, DEAD, WIN, HELP };
enum { DIRT=2, STONE=3, AIR=16, TUNNEL=18, BOULDER=20,
       SEAM_1=27, SEAM_2=28, SEAM_3=29, CORE=30, LIFT_TOP=45, LIFT=46,
       LIFT_END=47, TORCH=48, LADDER=49, STATION=112, BEDROCK=254 };
typedef struct { uint8_t id,hardness,required; uint16_t value,min_depth,max_depth; const char *name; } Ore;
typedef struct { int16_t x,y; uint8_t count,items[MAX_PACK]; } Drop;
typedef struct __attribute__((packed)) {
    int16_t x,y,vy,fall_y;
    uint16_t fuel,max_fuel,depth,ticks,seed;
    uint32_t money;
    uint8_t state,facing,grounded,pick,lamp,tank,drill,slots,count;
    uint8_t items[MAX_PACK],stock[3],selected,shop_item,pause_item;
    uint8_t mine_timer,mine_hp,mine_max,mine_x,dead_timer,flash;
    uint16_t mine_y;
    uint8_t message_timer,message_id,last_ore,sound,dirty;
    uint8_t stations,return_station;
    uint8_t jet_booster;
    uint8_t core_recovered;
} Game;
extern Game g;
/* Actual per-tick powered actions; bits match the machine audio protocol. */
extern uint8_t game_machine_flags;
extern Drop drops[MAX_DROPS];
extern const Ore ores[19];
extern const char *const shop_names[SHOP_ITEMS];
extern const char *const shop_desc[SHOP_ITEMS];
extern const char *const messages[];
extern const uint16_t station_rows[4];
bool game_activate_station(uint8_t station);

uint8_t world_read(uint16_t index);
void world_write(uint16_t index,uint8_t tile);
void game_new(uint16_t seed);
void game_tick(uint16_t held,uint16_t pressed);
uint8_t tile_at(int16_t x,int16_t y);
void tile_set(int16_t x,int16_t y,uint8_t tile);
bool tile_solid(uint8_t tile);
uint8_t terrain_kind(uint8_t tile);
const Ore *ore_info(uint8_t tile);
uint32_t shop_cost(uint8_t item);
bool shop_at_limit(uint8_t item);
uint32_t pack_sale_value(void);
bool shop_buy(uint8_t item);
bool game_at_shop(void);
int8_t game_station_nearby(void);
bool game_mine(int16_t x,int16_t y);
bool game_mining_target(int16_t *x,int16_t *y);
bool game_build(uint8_t item);
void game_die(void);
void game_retreat(void);
uint32_t pack_value(void);
void game_message(uint8_t id);
