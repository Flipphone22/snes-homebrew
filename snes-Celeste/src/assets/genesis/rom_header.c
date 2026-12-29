// The first thing in the ROM after the interrupt vectors.
#include <genesis.h>

__attribute__((externally_visible))
const ROMHeader rom_header = {
    "SEGA MEGA DRIVE ",
    "(C)     2026.DEC",
#ifdef OLD_SITE
    "CELESTE OLD SITE                                ",
    "CELESTE OLD SITE                                ",
#else
    "CELESTE                                         ",
    "CELESTE                                         ",
#endif
    "GM 00000000-00",
    0x0000, // checksum, filled in by the build
    "J               ",
    0x00000000,
    0x0003FFFF,
    0xE0FF0000,
    0xE0FFFFFF,
    "  ",
    0x0000,
    0x00000000,
    0x00000000,
    "            ",
    "                                        ",
    "JUE             "
};
