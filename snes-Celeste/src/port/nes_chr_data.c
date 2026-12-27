// CHR data stored in PRG-ROM for CHR-RAM initialization.
// Compiled without LTO so bank section attributes are respected.
#ifndef __NES__
#define __NES__
#endif

// Game CHR data (8KB) - stored in PRG bank 5
__attribute__((section(".prg_rom_5")))
const unsigned char game_chr_data[8192] = {
#include "../../python/sprite_chr_combined.inc"
};
