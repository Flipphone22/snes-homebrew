// The cartridge's data, for the SA-1 where it is; on the PC in an image of it
#pragma once
#include "rommap.h"
#ifdef ON_PC
extern unsigned char gRom[];
void pc_block(int n);
extern unsigned char gBwram[];
#define ROM(a) ((const void *) ((a) >= 0xC00000 ? gRom + ((a) - 0xC00000) : gBwram + ((a) - 0x400000)))
#else
#define ROM(a) ((const void *) (a))
#endif
