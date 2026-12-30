// CHR data stored in PRG-ROM for CHR-RAM initialization.
// Compiled without LTO so bank section attributes are respected.
#ifndef __NES__
#define __NES__
#endif

// The sprites' tiles, in the groups listed in nes_sprite_tiles.h
__attribute__((section(".prg_rom_5")))
const unsigned char game_chr_data[] = {
#include "../../python/sprite_chr_combined.inc"
};
