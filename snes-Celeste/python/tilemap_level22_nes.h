// NES tilemap data for layer 'level22'
// Generated from baseCelesteTileMap.json

#ifndef TILEMAP_LEVEL22_NES_H
#define TILEMAP_LEVEL22_NES_H

// Tilemap dimensions: 16x16 tiles (NES 8x8)
#define TILEMAP_LEVEL22_WIDTH 16
#define TILEMAP_LEVEL22_HEIGHT 16

// Using shared GID mapping (see gid_to_tile_shared.h)
#include "gid_to_tile_shared.h"
// Using shared compression dictionary (see compression_dict_shared.h)
#include "compression_dict_shared.h"

// Compressed tilemap data for layer 'level22'
// Format: 0x00-0x7F = literal GID, 0x80-0xBF = RLE, 0xC0-0xFF = dict sequence
__attribute__((section(".prg_rom_1"))) const unsigned char tilemap_level22_compressed[] = {
    0x82, 0x34, 0x35, 0x30, 0x82, 0x32, 0x38, 0x5a, 0xc0, 0x00, 0x5a, 0x30, 0x32, 0xc0, 0xc0, 0x36,
    0x82, 0x34, 0x35, 0x5a, 0xc0, 0x00, 0x5a, 0x30, 0x32, 0xc0, 0xc0, 0xc0, 0xc0, 0x00, 0x5b, 0xc0,
    0x00, 0x5a, 0x36, 0x34, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0x00, 0x5b, 0xc0, 0xc0, 0xc0, 0xc0,
    0xc0, 0xd5, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xd5, 0x00, 0xf3, 0xc0, 0x11, 0xc0, 0xc0, 0xc0, 0x11,
    0x1d, 0xc1, 0xf3, 0xc1, 0xc1, 0xd5, 0xc0, 0x27, 0x12, 0xc1, 0xc1, 0x0b, 0xc4, 0xc6, 0xe0, 0x11,
    0x1c, 0xf3, 0xc1, 0x0d, 0xd2, 0xc7, 0xc0, 0xc0, 0xc1, 0xc1, 0xc1, 0xc4, 0xc1, 0xc4, 0xc0, 0xd3,
    0xcd, 0x09, 0x0d, 0xd2, 0xc0, 0xcb, 0x0e, 0x00, 0x5c, 0x5d, 0x0f, 0xc1, 0xc4, 0xc5, 0xdb, 0xc0,
    0x09, 0xe5, 0x01, 0xe5, 0xf5, 0xc0, 0x11, 0x0b, 0xc4, 0xc0, 0x0a, 0xde, 0x06, 0xfe, 0xd8, 0x31,
    0x33, 0x33, 0xc7, 0xc0, 0x00, 0xe5, 0xce, 0xc2, 0x03, 0x01, 0x30, 0x32, 0x32, 0x83, 0x33, 0x37,
    0xcc, 0xd4, 0xc2, 0xc8, 0x30, 0x85, 0x32, 0x38, 0xcc, 0xc2, 0xc2, 0xea, 0x30, 0x32, 0x32
};

#define TILEMAP_LEVEL22_COMPRESSED_SIZE 159
#define TILEMAP_LEVEL22_COUNT 256

// Background palette data for layer 'level22' (NES 6-bit format)
// 4 background palettes, each with 4 colors: [color0=black, color1, color2, color3]
// Used by tiles in all_background_gids (far_background, solid, pointy, and icy)
__attribute__((section(".prg_rom_1"))) const unsigned char palette_background_level22[4][4] = {
    // Background Palette 0
    { 0x0d, 0x37, 0x21, 0x00 },
    // Background Palette 1
    { 0x0d, 0x37, 0x1b, 0x1a },
    // Background Palette 2
    { 0x0d, 0x17, 0x28, 0x0c },
    // Background Palette 3
    { 0x0d, 0x0d, 0x0d, 0x0d }
};

#define PALETTE_BACKGROUND_LEVEL22_COUNT 3

// Sprite palette data for layer 'level22' (NES 6-bit format)
// 4 sprite palettes, each with 4 colors: [color0, color1, color2, color3]
// Used by non-background tiles
// Palette 3 is reserved for player sprites
__attribute__((section(".prg_rom_1"))) const unsigned char palette_sprite_level22[4][4] = {
    // Sprite Palette 0
    { 0x0d, 0x15, 0x36, 0x1b },
    // Sprite Palette 1
    { 0x0d, 0x28, 0x15, 0x0c },
    // Sprite Palette 2
    { 0x0d, 0x27, 0x31, 0x00 },
    // Sprite Palette 3 (Player)
    { 0x0d, 0x15, 0x36, 0x1b }
};

#define PALETTE_SPRITE_LEVEL22_COUNT 4

// Collision data for layer 'level22' (RLE count,value pairs)
__attribute__((section(".prg_rom_27"))) const unsigned char collision_level22_nes_rle[] = {
    0x0a, 0x01, 0x03, 0x00, 0x03, 0x01, 0x04, 0x00, 0x06, 0x01, 0x03, 0x00, 0x03, 0x01, 0x09, 0x00,
    0x01, 0x01, 0x03, 0x00, 0x03, 0x01, 0x0d, 0x00, 0x01, 0x01, 0x78, 0x00, 0x06, 0x01, 0x09, 0x00,
    0x05, 0x01, 0x01, 0x00, 0x01, 0x01, 0x01, 0x00, 0x03, 0x01, 0x05, 0x00, 0x12, 0x01, 0x01, 0x00,
    0x13, 0x01, 0x01, 0x00, 0x04, 0x01
};

#define COLLISION_LEVEL22_NES_RLE_SIZE 54
#define COLLISION_LEVEL22_NES_BANK 27

// Object data for layer 'level22'
__attribute__((section(".prg_rom_1"))) const unsigned char object_level22[] = {
    96, 8, 9,
    97, 9, 9,
};

#define OBJECT_LEVEL22_COUNT 2

// Object sprite data for layer 'level22'
// Each object sprite is 16x16 (4 8x8 tiles = 64 bytes)
// Format: [tile_index, palette_index, tl_tile, tr_tile, bl_tile, br_tile, ...]
__attribute__((section(".prg_rom_1"))) const unsigned char object_sprite_level22[] = {
    // Format: [tile_index, palette_index, tl_tile, tr_tile, bl_tile, br_tile]
    1, 3, 1, 2, 3, 4,
    2, 3, 5, 6, 7, 8,
    3, 3, 9, 10, 11, 12,
    4, 3, 13, 14, 15, 16,
    5, 3, 17, 18, 19, 20,
    6, 3, 21, 22, 23, 24,
    7, 3, 25, 26, 27, 28,
    9, 2, 33, 34, 35, 36,
    10, 2, 37, 38, 37, 38,
    11, 2, 39, 40, 0, 0,
    12, 2, 41, 42, 0, 0,
    13, 2, 43, 44, 45, 46,
    14, 2, 47, 48, 49, 50,
    15, 2, 51, 52, 53, 54,
    23, 1, 101, 102, 103, 104,
    29, 0, 115, 116, 117, 118,
    30, 0, 119, 120, 121, 122,
    31, 0, 123, 124, 125, 126,
    45, 2, 77, 78, 79, 80,
    46, 2, 81, 82, 83, 84,
    47, 2, 85, 0, 86, 87,
    64, 1, 131, 197, 198, 134,
    96, 1, 240, 241, 242, 242,
    97, 1, 241, 243, 242, 242,
};

#define OBJECT_SPRITE_LEVEL22_COUNT 24

// Object palette data for layer 'level22' (NES 6-bit format)
// 3 object palettes, each with 4 colors: [color0, color1, color2, color3]
// Note: Palette 3 is reserved for the player
__attribute__((section(".prg_rom_1"))) const unsigned char palette_object_level22[3][4] = {
    // Object Palette 0
    { 0x0d, 0x15, 0x36, 0x1b },
    // Object Palette 1
    { 0x0d, 0x28, 0x15, 0x0c },
    // Object Palette 2
    { 0x0d, 0x27, 0x31, 0x00 }
};

#define PALETTE_OBJECT_LEVEL22_COUNT 3

// Player start location for layer 'level22'
#define SPAWN_X_LEVEL22 2
#define SPAWN_Y_LEVEL22 13

#endif // TILEMAP_LEVEL22_NES_H
