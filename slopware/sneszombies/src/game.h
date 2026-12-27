#pragma once
#include <stdint.h>
#define MAP_W 32
#define MAP_H 24
#define WORLD_W 512
#define WORLD_H 384
#define CELLS (MAP_W*MAP_H)
#define NO_CELL 65535u
#define ENEMIES 96
#define BULLETS 24
#define FX 24
#define MAP_COUNT 18
#define UPGRADE_COUNT 58
#define UP 0x0800
#define DOWN 0x0400
#define LEFT 0x0200
#define RIGHT 0x0100
#define B 0x8000
#define Y 0x4000
#define A 0x0080
#define X 0x0040
#define L 0x0020
#define R 0x0010
#define START 0x1000
#define SELECT 0x2000
enum { TITLE, PLAY, PAUSE, OVER, OPTIONS, CONTROLS, UPGRADE_LIST, ROOMS };
enum { SOLO, COOP, VERSUS };
enum { FLOOR, STONE, BARREL, WALL, MINE, MEDKIT, AMMO, CHARGE };
enum { PISTOL, UZI, SHOTGUN, BARRELS, GRENADE, WALLS, MINES, ROCKET, CHARGES, RAIL, WEAPONS, FRAGMENT };
enum { F_FAST=1,F_RAPID=2,F_DOUBLE_DAMAGE=4,F_QUAD_DAMAGE=8,F_DOUBLE_AMMO=16,F_QUAD_AMMO=32,F_LONG=64,F_INFINITE=128,F_WIDE=256,F_WIDER=512,F_BIG=1024,F_BIGGER=2048,F_CLUSTER=4096,F_UNLOCK=8192 };
typedef struct { uint8_t difficulty,speed,devils,objects,friendly,sound,target,skin[2],bindings[2][3]; } Settings;
typedef struct { uint8_t multiplier,weapon; uint16_t flag; } Upgrade;
typedef struct { uint16_t x,y; uint8_t dir,hp,weapon,cool,inv,revive,frags; uint16_t ammo[WEAPONS]; uint8_t charge,diag; int8_t kx,ky; uint8_t stun; } Player;
typedef struct { uint16_t x,y; uint8_t hp,type,cool; int8_t kx,ky; uint8_t stun,flash; } Enemy;
typedef struct { int16_t x,y; int8_t dx,dy; uint8_t life,kind,owner,age,damage; } Bullet;
typedef struct { uint16_t x,y; int8_t dx,dy; uint8_t life,kind; } Effect;
typedef struct {
 uint32_t score;
 uint16_t tick,kills,combo,peak,combo_time,seed;
 uint16_t prev[2];
 uint8_t scene,mode,map,menu,wave;
 uint16_t remaining;
 uint8_t spawn_timer,intermission,unlocked,dirty,sound;
 uint16_t camera_x,camera_y;
 uint8_t cells[CELLS],health[CELLS],blood[CELLS/8];
 Player p[2]; Enemy e[ENEMIES]; Bullet b[BULLETS]; Effect fx[FX];
 Settings settings;
 uint16_t flags[WEAPONS];
 uint8_t rail_hits[BULLETS][ENEMIES/8];
 uint8_t upgrade_cursor,last_upgrade,notice_timer,notice_type,notice_weapon,multikill,multikill_time;
 uint8_t return_scene,list_scroll,control_player,save_dirty,best_wave,winner;
 uint32_t highscore;
 uint16_t best_combo;
 uint8_t blood_more[CELLS/4];
} Game;
extern Game g;
extern uint8_t flow_dirty;
extern uint16_t round_elapsed;
extern uint8_t shake_ticks,devil_source,run_round;
uint8_t game_enemy_health(uint8_t type,uint8_t wave);
uint8_t game_enemy_damage(uint8_t projectile);
extern const char *const weapon_names[WEAPONS];
extern const char *const map_names[MAP_COUNT];
extern const uint8_t unlock_at[WEAPONS];
void game_init(void);
void game_start(void);
void game_step(uint16_t p1,uint16_t p2);
void game_blast(uint16_t x,uint16_t y,uint8_t owner);
uint16_t game_cell(int16_t x,int16_t y);
void game_hit_enemy(uint8_t i,uint8_t damage,uint8_t owner,int8_t dx,int8_t dy,uint8_t power);
void game_camera(void);
void game_load_map(void);
void game_progression(uint16_t multiplier);
uint16_t game_capacity(uint8_t weapon);
uint8_t game_fire_delay(uint8_t weapon);
uint8_t game_combo_duration(uint16_t multiplier);
void game_record(void);
uint8_t game_blood_level(uint16_t cell);
uint16_t game_wave_quota(uint8_t wave);
uint16_t game_wave_cap(uint8_t wave);
const char *game_upgrade_name(uint8_t index);
extern const Upgrade upgrade_rules[UPGRADE_COUNT];
extern const char *const character_names[4];
extern const uint8_t character_palettes[4];
extern const Settings default_settings;
extern const uint16_t face_buttons[4];
extern const uint8_t match_targets[4];
#ifdef NATIVE_C
void game_terrain_reset(void);
#endif
