MEMORY { ram (rw) : ORIGIN = 0x360, LENGTH = 0x640   high (rw) : ORIGIN = 0xF800, LENGTH = 0x200 }
SECTIONS { .text : { *(.text.start) *(.text*) *(.rodata*) } > ram   .far : { *(.far) } > high }
EFFECTS = 0x8B0;
JINGLE = 0xFA80;
JINGLE_LO = JINGLE & 255;
JINGLE_HI = JINGLE >> 8;
SONG_HI = SONG >> 8;
ASSERT(SIZEOF(.text) <= 0x550, "the driver is too big")
ASSERT(SIZEOF(.far) <= 0x180, "the driver's second part is too big")
