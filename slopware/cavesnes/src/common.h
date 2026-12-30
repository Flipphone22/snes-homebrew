#ifndef COMMON_H
#define COMMON_H

#include <stdint.h> 
#include <stdbool.h>
#include <stddef.h>
#include "platform_api.h"

#define FALSE   0
#define TRUE    1

// SGDK Compatibility typedefs
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

// PVSneslib to snesXC function compatibility stubs
void consoleNocashMessage(const char *format, ...); // For iprintf
#ifdef CS_NATIVE65816
/* Debug-port text only. On the native build the formatter costs about
 * 150,000 master clocks a call (a dropped frame for the once-a-second FPS
 * line) and 4 KiB of a full ROM, so the calls compile to nothing. */
#define iprintf(...) ((void)0)
#else
#define iprintf consoleNocashMessage
#endif

// PVSneslib constants
#define BG_16COLORS 16
#define BG_MODE1 1

// Graphics functions (now implemented in vdp.c with SNES-native code)
// These forward declarations allow code to use them without including vdp.h
void dmaCopyVram(const void *src, uint16_t dest, uint16_t size);
void bgSetEnable(uint8_t bg);
void setMode(uint8_t mode, uint8_t bgSize);
void bgInitTileSet(uint8_t bg, const uint8_t *tiles, const uint8_t *palette, uint8_t tileoffset, uint16_t tilesize, uint16_t palsize, uint16_t colors, uint16_t vramAddr);
void setPaletteColor(uint8_t index, uint16_t color);
uint16_t random(void);

// Input functions (now implemented in joy.c)
uint16_t padsCurrent(uint8_t port);

// Stub functions for compatibility
#ifndef z80_request
#define z80_request() do {} while(0)
#endif
#ifndef z80_release
#define z80_release() do {} while(0)
#endif
void sheets_load_stage(uint16_t id, uint8_t arg1, uint8_t arg2);
void DMA_flushQueue(void);

// Functions now implemented in vdp.c
void spcProcess(void); // Process SPC700 audio
void oamUpdate(void); // Update OAM
void oamSet(uint8_t id, int16_t x, int16_t y, uint8_t priority, uint8_t hFlip, uint8_t vFlip, uint16_t gfxOffset, uint8_t paletteOffset); // Set OAM sprite
void spcPlaySound(uint8_t sound); // Play sound via SPC700

//GBATODO
#define SYS_hardReset() //__asm__("move   #0x2700,%sr\n\t" \
                        //        "move.l (0),%a7\n\t"     \
                        //        "jmp    _hard_reset")

//GBATODO
#define enable_ints //__asm__("move #0x2500,%sr")
#define disable_ints // __asm__("move #0x2700,%sr")


//#define PROFILE_BG
#ifdef PROFILE_BG
#define PF_BGCOLOR(c) ({ \
	*((volatile uint32_t*) 0xC00004) = 0xC0000000; \
    *((volatile uint16_t*) 0xC00000) = c; \
})
#else
#define PF_BGCOLOR(c) do {} while(0)
#endif

// Screen size
#define SCREEN_WIDTH 256
#define SCREEN_HALF_W SCREEN_WIDTH / 2

// On PAL the screen height is 16 pixels more, so these can't be constants
#define SCREEN_HEIGHT 224
#define SCREEN_HALF_H 224 / 2
//extern uint8_t FPS;

// The original Cave Story is 50 FPS, and an MD can either run at 50 or 60 FPS
// depending on region. To try and keep the speed of the game (mostly) the same,
// a table for time and speed are used. On PAL, the values just match the index,
// and on NTSC they are roughly index*5/6 for speed and index*6/5 for time respectively.
static const uint16_t *time_tab;
static const int16_t *speed_tab;

extern const uint16_t time_tab_ntsc[0x400];
extern const int16_t speed_tab_ntsc[0x400];
extern const uint16_t time_tab_pal[0x400];
extern const int16_t speed_tab_pal[0x400];

// Default is a bit slow due to branching, but compensates in case x is too large
// Negative values are invalid. Always use -SPEED(x) instead of SPEED(-x)
/*#define TIME(x) (((x) < 0x400) ? (time_tab[x]) : (time_tab[(x) >> 2] << 2))
#define SPEED(x) (((x) < 0x400) ? (speed_tab[x]) : (speed_tab[(x) >> 2] << 2))

// These are like the above without the branching, when you know what the
// range of possible values of X will be
// 0x000-0x3FF
#define TIME_8(x) (time_tab[x])
#define SPEED_8(x) (speed_tab[x])
#define TIME_10(x) TIME_8(x)
#define SPEED_10(x) SPEED_8(x)
// 0x000-0xFFF, 4 frames/units of inaccuracy
#define TIME_12(x) (time_tab[(x) >> 2] << 2)
#define SPEED_12(x) (speed_tab[(x) >> 2] << 2)*/
#define TIME(x) (x)
#define SPEED(x)  (x)

// These are like the above without the branching, when you know what the
// range of possible values of X will be
// 0x000-0x3FF
#define TIME_8(x)  (x)
#define SPEED_8(x)  (x)
#define TIME_10(x)  (x)
#define SPEED_10(x)  (x)
// 0x000-0xFFF, 4 frames/units of inaccuracy
#define TIME_12(x)  (x)
#define SPEED_12(x)  (x)

// Div/mod tables to help math when displaying digits
extern const uint8_t div10[0x400];
extern const uint8_t mod10[0x400];

// Direction
enum CSDIR { DIR_LEFT, DIR_UP, DIR_RIGHT, DIR_DOWN, DIR_CENTER };
enum MDDIR { LEFT, RIGHT, UP, DOWN, CENTER };

static inline uint8_t mddir(uint8_t dir) {
	switch(dir) {
		case DIR_LEFT: 		return LEFT;
		case DIR_UP: 		return UP;
		case DIR_RIGHT: 	return RIGHT;
		case DIR_DOWN: 		return DOWN;
		case DIR_CENTER: 	return CENTER;
		default: 			return LEFT;
	}
}

// Angles
#define A_RIGHT	0x00
#define A_DOWN	0x40
#define A_LEFT	0x80
#define A_UP	0xC0

// Sine & cosine lookup tables
extern const int16_t sin[0x100];
extern const int16_t cos[0x100];
// Above tables but every value multiplied by 1.5, quick reference:
// <<1 == *3, <<2 == *6, <<3 == *12, <<4 == *24, <<5 == *48
extern const int16_t sin2[0x100];
extern const int16_t cos2[0x100];

// Unit conversions
// Bit shifting "CSF" is how NXEngine converts units. I kind of like it better than my way
#define CSF 9

// sub - fixed point unit (1/512x1/512)
// pixel - single dot on screen (1x1)
// tile - genesis VDP tile (8x8)
// block - Cave Story tile (16x16)
#define sub_to_pixel(x)   (((int32_t)(x))>>9)
#define sub_to_tile(x)    ((x)>>12)
#define sub_to_block(x)   ((x)>>13)

#define pixel_to_sub(x)   (((int32_t)(x))*512L)
#define pixel_to_tile(x)  ((x)>>3)
#define pixel_to_block(x) ((x)>>4)

#define tile_to_sub(x)    (((int32_t)(x))*4096L)
#define tile_to_pixel(x)  ((x)<<3)
#define tile_to_block(x)  ((x)>>1)

#define block_to_sub(x)   (((int32_t)(x))*8192L)
#define block_to_pixel(x) ((x)<<4)
#define block_to_tile(x)  ((x)<<1)

#define floor(x) ((x)&~0x1FF)
#define round(x) (((x)+0x100)&~0x1FF)
#define ceil(x)  (((x)+0x1FF)&~0x1FF)

#define min(X, Y)   (((X) < (Y))?(X):(Y))
#define max(X, Y)   (((X) > (Y))?(X):(Y))
#define abs(X)      (((X) < 0)?-(X):(X))

// Bounding box used for collision and relative area to display sprites
typedef struct {
	uint8_t left;
	uint8_t top;
	uint8_t right;
	uint8_t bottom;
} bounding_box;
// Used for player bullets to reduce cpu load
typedef struct {
	uint16_t x1;
	uint16_t y1;
	uint16_t x2;
	uint16_t y2;
} extent_box;

typedef struct Entity Entity;
typedef struct Weapon Weapon;
typedef struct Bullet Bullet;

typedef void (*EntityMethod)(Entity*);
typedef void (*WeaponFunc)(Weapon*);
typedef void (*BulletFunc)(Bullet*);
typedef void (*ActionFunc)(uint8_t page);

// SGDK / Rescomp Types
typedef struct {
    uint16_t value;
} VDPPlan;
#pragma pack(push, 2)
typedef struct {
    //uint16_t compression;
    uint16_t numTile;
    uint32_t *tiles;
} TileSet;

typedef struct {
    //uint16_t index;
    //uint16_t length;
    uint16_t *data;
} Palette;
#pragma pack(pop)
#ifndef CS_VDP_SPRITE_DEFINED
typedef struct {
    int16_t y;

            uint8_t size;
            uint8_t link;

        uint16_t size_link;

    uint16_t attr;
    int16_t x;
} VDPSprite;
#define CS_VDP_SPRITE_DEFINED 1
#endif

typedef struct {
    int16_t y;          // respect VDP sprite field order
    uint16_t size;
    int16_t x;
    uint16_t numTile;
} VDPSpriteInf;

#pragma pack(push, 2)
typedef struct {
    uint16_t numSprite;
	VDPSpriteInf **vdpSpritesInf;
    //uint32_t UNUSED_collision;
    TileSet *tileset;
    int16_t w;
    int16_t h;
    //uint16_t timer;
} AnimationFrame;

typedef struct {
    uint16_t numFrame;
    AnimationFrame **frames;
    uint16_t length;
    uint8_t *sequence;
    //int16_t loop;
} Animation;

// Get tiles from SpriteDefinition
//#define SPR_TILES(spr, a, f) ((spr)->sprite_data + \
 //32 * ((((spr)->animations[0]->frames[0]->w * (spr)->animations[0]->frames[0]->h)/128) * f + (a * )))


typedef struct {
    //Palette *palette;
    uint16_t numAnimation;
    Animation **animations;
	const uint16_t* sprite_data;
    //uint16_t maxNumTile;
    //uint16_t maxNumSprite;
} SpriteDefinition;
#pragma pack(pop)

//#define SPR_TILES(spr, a, f) ((spr)->animations[a]->frames[f]->tileset->tiles)

static inline int16_t* SPR_TILES(const SpriteDefinition* spr, int a, int f)
{
	int base = ((((spr)->animations[0]->frames[0]->w * (spr)->animations[0]->frames[0]->h)/128)); // how many tiles to get to the next frame
	int base2 = 32 * (base * a * spr->animations[0]->numFrame); // how many bytes to get to the next animation
	return (spr)->sprite_data + (32 * base * f) + base2;
}

// VBlank stuff
extern volatile uint8_t vblank;

// Prevents incomplete sprite list from being sent to VDP (flickering)
extern volatile uint8_t ready;

void aftervsync();

#endif // COMMON_H
