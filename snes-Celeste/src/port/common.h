#ifndef PORT_COMMON_H
#define PORT_COMMON_H

// Shared by every console except the SNES and NES.
//
// common.c implements the port_ functions that only need "draw this sprite",
// "change this tile" and "print this character". Each console's own file
// implements the console_ functions below, plus input, camera and start-up.

#include "port.h"
#include "../assets/data_banks.h"

// Sprites keep their PICO-8 numbers. These extra ones are shapes and text
// that the original draws without sprites.
enum {
    SPRITE_HAIR_BIG = 128,
    SPRITE_HAIR_SMALL,
    SPRITE_SNOW_SMALL,
    SPRITE_SNOW_BIG,
    SPRITE_SCORE_10,
    SPRITE_SCORE_00,
    SPRITE_SPARK,
#if OLD_SITE
    SPRITE_BADELINE, // the player's seven sprites in her colours
    SPRITE_BADELINE_HAIR_BIG = SPRITE_BADELINE + 7,
    SPRITE_BADELINE_HAIR_SMALL,
#endif
    SPRITE_COUNT
};

#if OLD_SITE
// Background tiles made by python/oldSite.py, in numbers the cartridge does not use.
#define TILE_TOKEN_1 74u
#define TILE_TOKEN_2 75u
#define TILE_TOKEN_3 77u
#define TILE_TOKEN_4 88u // the second one mirrored
#define TILE_TOKEN_COLLECTED_1 82u
#define TILE_TOKEN_COLLECTED_2 83u
#define TILE_TOKEN_COLLECTED_3 84u
#define TILE_TOKEN_COLLECTED_4 85u
#define TILE_TOKEN_ALL_COLLECTED 21u
#define TILE_DREAM_1 73u // inside a dream block, with stars in three places
#define TILE_DREAM_2 78u
#define TILE_DREAM_3 79u

// Black inside dream blocks, which hides the sky. No other background tile has this colour.
#define COLOUR_DREAM_BLACK 15u

#define ROOM_WITH_ORB 22u
#define ROOM_WITH_TELEPHONE 31u
#endif

#define SPRITE_FLIP_X 0x01u
#define SPRITE_FLIP_Y 0x02u

#define ROOM_CELLS 256u

typedef enum {
    FLASH_OFF = 0,
    FLASH_WHITE,
    FLASH_PURPLE,
    FLASH_BLUE,
    FLASH_BLACK
} TitleFlash;

// The PICO-8 colour of each flash.
#define TITLE_FLASH_COLOUR(flash) \
    ((flash) == FLASH_WHITE ? 7u : (flash) == FLASH_PURPLE ? 2u : (flash) == FLASH_BLUE ? 1u : 0u)

// -1, 0 or 1: how far across the screen is moved while it shakes.
#define SHAKE_OFFSET() \
    ((GLOBAL_ActiveLevel.shakeFrames == 0u) ? 0 : ((GLOBAL_ActiveLevel.shakeFrames & 1u) ? 1 : -1))

// Madeline's own sprites, PLAYER_SPRITE_IDLE to PLAYER_SPRITE_UP, as numbered on the PICO-8.
#define IS_PLAYER_SPRITE(sprite) ((sprite) >= PICO8_SPRITE(PLAYER_SPRITE_IDLE) && (sprite) <= PICO8_SPRITE(PLAYER_SPRITE_UP))

// The background tile shown in each cell of the 16 x 16 room, 0 for empty.
extern uint8_t roomCells[ROOM_CELLS];

// Positions are in game pixels: the room is 128 x 128 on every console.
// Sprites are at -7 to 127, with 256 added to the negative ones to fit in a byte.
void console_init(void);
void console_waitFrame(void);
void console_beginSprites(void);
void console_drawSprite(uint8_t sprite, uint8_t x, uint8_t y, uint8_t flip);
void console_endSprites(void);
void console_showRoom(bool title);
void console_updateCell(uint8_t cell);
void console_drawChar(uint8_t column, uint8_t row, uint8_t character); // character 0 shows the room again
void console_setHairColour(uint8_t pico8Colour);
void console_setTitleFlash(TitleFlash flash);
void console_copyRoomData(void *destination, const void FAR_DATA *source, uint16_t size);

#endif // PORT_COMMON_H
