#ifndef DATA_BANKS_H
#define DATA_BANKS_H

// Which ROM bank each block of data goes in, for consoles whose
// compiler wants that said on every array.
//
// FAR_DATA goes on pointers to that data: it is empty unless the console
// needs a longer kind of pointer to reach it.

#if defined(__PCE__)
#define ROOM_TILES_BANK __attribute__((section(".rom_bank5")))
#define ROOM_INFO_BANK
#define SOUND_BANK __attribute__((section(".rom_bank6")))
#elif defined(__SNES_COMMON__)
// Read only by DMA, from a bank of their own.
#define ROOM_TILES_BANK __attribute__((section(".graphics")))
#define ROOM_INFO_BANK __attribute__((section(".graphics")))
#define SOUND_BANK
#elif defined(__LYNX__)
// Not in memory: these stay on the cartridge, and their addresses are places on it.
#define ROOM_TILES_BANK __attribute__((section(".cartridge")))
#define ROOM_INFO_BANK __attribute__((section(".cartridge")))
#define SOUND_BANK
#elif defined(__ATARI7800__)
// In a bank of their own, which the program cannot see while it runs.
#define ROOM_TILES_BANK __attribute__((section(".cartridge")))
#define ROOM_INFO_BANK __attribute__((section(".cartridge")))
#define SOUND_BANK
#elif defined(__ATARI5200__)
// Each in a bank of its own, which is there only while it is read.
#define ROOM_TILES_BANK __attribute__((section(".bank3")))
#define ROOM_INFO_BANK __attribute__((section(".bank3")))
#define SOUND_BANK __attribute__((section(".bank1")))
#define ATARI_TILE_DATA __attribute__((section(".bank2")))
#define ATARI_SPRITE_DATA __attribute__((section(".bank2")))
#elif defined(__ATARI8__)
// The same, in the smaller banks of the 400, 800, XL and XE.
#define ROOM_TILES_BANK __attribute__((section(".bank5")))
#define ROOM_INFO_BANK __attribute__((section(".bank5")))
#define SOUND_BANK __attribute__((section(".bank6")))
#define ATARI_TILE_DATA __attribute__((section(".bank3")))
#define ATARI_SPRITE_DATA __attribute__((section(".bank4")))
#elif defined(__NES_COMMON__)
// Each in a bank of its own, which is there only while it is read.
#define ROOM_TILES_BANK __attribute__((section(".bank3")))
#define ROOM_INFO_BANK __attribute__((section(".bank3")))
#define SOUND_BANK __attribute__((section(".bank1")))
#elif defined(__SUPERVISION__)
// Each in a bank of its own, which is there only while it is read.
#define ROOM_TILES_BANK __attribute__((section(".bank3")))
#define ROOM_INFO_BANK __attribute__((section(".bank3")))
#define SOUND_BANK __attribute__((section(".bank1")))
#define SUPERVISION_TILE_DATA __attribute__((section(".bank2")))
#define SUPERVISION_SPRITE_DATA __attribute__((section(".bank2")))
#elif defined(__C64__)
// The rest of the game is copied to the RAM.
#define ROOM_TILES_BANK __attribute__((section(".bank4")))
#define ROOM_INFO_BANK __attribute__((section(".bank4")))
#define SOUND_BANK
#elif defined(__AVR__)
// Read from the flash where the program is, which is not in the processor's memory.
#define FAR_DATA __flash
#define ROOM_TILES_BANK FAR_DATA
#define ROOM_INFO_BANK FAR_DATA
#define SOUND_BANK FAR_DATA
#elif defined(__WONDERSWAN__)
#define FAR_DATA __far
#define ROOM_TILES_BANK FAR_DATA
#define ROOM_INFO_BANK FAR_DATA
#define SOUND_BANK FAR_DATA
#else
#define ROOM_TILES_BANK
#define ROOM_INFO_BANK
#define SOUND_BANK
#endif

#ifndef FAR_DATA
#define FAR_DATA
#endif

#endif // DATA_BANKS_H
