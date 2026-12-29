/* NES, on an MMC3 cartridge of 128K with 8K of RAM. The program sees 16K at
 * 0x8000, one of the banks below, and the last 16K at 0xC000, always there.
 * Bank 0 has part of the program, 1 the sound, 2 the graphics and 3 the
 * rooms; the last bank has the rest of the program.
 *
 * The bank number is in the addresses above their 16 bits, which the
 * processor does not see. */

__rc0 = 0x00;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
    sprites : ORIGIN = 0x0200, LENGTH = 0x100 /* sent to the video chip whole */
    console_ram : ORIGIN = 0x0300, LENGTH = 0x500 /* the soft stack */
    ram : ORIGIN = 0x6000, LENGTH = 0x2000 /* on the cartridge */

    header : ORIGIN = 0x02000000, LENGTH = 16
    bank0 : ORIGIN = 0x01008000, LENGTH = 0x4000
    bank1 : ORIGIN = 0x01018000, LENGTH = 0x4000
    bank2 : ORIGIN = 0x01028000, LENGTH = 0x4000
    bank3 : ORIGIN = 0x01038000, LENGTH = 0x4000
    bank4 : ORIGIN = 0x01048000, LENGTH = 0x4000
    bank5 : ORIGIN = 0x01058000, LENGTH = 0x4000
    bank6 : ORIGIN = 0x01068000, LENGTH = 0x4000
    fixed : ORIGIN = 0xC000, LENGTH = 0x4000 - 22
    reset : ORIGIN = 0xFFEA, LENGTH = 16
    vectors : ORIGIN = 0xFFFA, LENGTH = 6
}

REGION_ALIAS("c_readonly", fixed)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .header : { KEEP(*(.header)) } > header
    .sprites (NOLOAD) : { *(.sprites) } > sprites
    .fixed : { KEEP(*(.fixed .fixed.*)) } > fixed

    /* The player and the objects, which run only while the program's bank is there. */
    .bank0 : {
        *(.bank0 .bank0.*)
        *(.text.processObject .text.playerUpdate .text.playerInit .text.main)
    } > bank0
    .bank1 : {
        *(.bank1 .bank1.*)
        /* The sound engine, from pico8_sound.c and nes_common.c, which runs only here. */
        *(.text.sound_update* .text.startTrack* .text.stopTrack* .text.startPattern* .text.stopMusic*)
        *(.text.nextPattern* .text.quartersOf* .text.readVoice* .text.nextNote* .text.showVoices*)
        *(.text.console_setTone* .text.console_setNoise* .rodata.readVoice.* .rodata.showVoices.*)
        *(.rodata.notePeriods* .rodata.waveDuty* .rodata.channelVolume*)
    } > bank1
    .bank2 : { *(.bank2 .bank2.*) } > bank2
    .bank3 : { *(.bank3 .bank3.*) } > bank3

    INCLUDE c.ld

    .reset : { KEEP(*(.reset)) } > reset
    .vectors : { SHORT(nes_frameStart) SHORT(nes_reset) SHORT(nes_ignore) } > vectors
}

__stack = ORIGIN(console_ram) + LENGTH(console_ram);

OUTPUT_FORMAT {
    FULL(header)
    FULL(bank0) FULL(bank1) FULL(bank2) FULL(bank3) FULL(bank4) FULL(bank5) FULL(bank6)
    FULL(fixed) FULL(reset) FULL(vectors)
}
