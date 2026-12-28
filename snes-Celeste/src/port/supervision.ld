/* Watara Supervision, on a 128K cartridge: eight banks of 16K. The one chosen
 * by bits 5 to 7 of 0x2026 is at 0x8000, and the last is always at 0xC000.
 * Bank 0 has part of the program, 1 the sound, 2 the graphics and 3 the
 * rooms; the last bank has the rest of the program.
 *
 * As in llvm-mos's own supervision link.ld, the bank number is in the
 * addresses above their 16 bits, which the processor does not see. */

__rc0 = 0x00;
INCLUDE imag-regs.ld

MEMORY {
    zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
    ram : ORIGIN = 0x0200, LENGTH = 0x1E00

    bank0 : ORIGIN = 0x01008000, LENGTH = 0x4000
    bank1 : ORIGIN = 0x01018000, LENGTH = 0x4000
    bank2 : ORIGIN = 0x01028000, LENGTH = 0x4000
    bank3 : ORIGIN = 0x01038000, LENGTH = 0x4000
    bank4 : ORIGIN = 0x01048000, LENGTH = 0x4000
    bank5 : ORIGIN = 0x01058000, LENGTH = 0x4000
    bank6 : ORIGIN = 0x01068000, LENGTH = 0x4000
    fixed : ORIGIN = 0xC000, LENGTH = 0x4000 - 6
    vectors : ORIGIN = 0xFFFA, LENGTH = 6
}

REGION_ALIAS("c_readonly", fixed)
REGION_ALIAS("c_writeable", ram)

SECTIONS {
    .fixed : { KEEP(*(.fixed .fixed.*)) } > fixed

    /* The player and the objects, which run only while the program's bank is there. */
    .bank0 : {
        *(.bank0 .bank0.*)
        *(.text.processObject .text.playerUpdate .text.playerInit)
    } > bank0
    .bank1 : {
        *(.bank1 .bank1.*)
        /* The sound engine, from pico8_sound.c and supervision.c, which runs only here. */
        *(.text.sound_update* .text.startTrack* .text.stopTrack* .text.startPattern* .text.stopMusic*)
        *(.text.nextPattern* .text.quartersOf* .text.readVoice* .text.nextNote* .text.showVoices*)
        *(.text.console_setTone* .text.console_setNoise* .rodata.readVoice.* .rodata.showVoices.*)
        *(.rodata.noteDividers* .rodata.toneDuty*)
    } > bank1
    .bank2 : { *(.bank2 .bank2.*) } > bank2
    .bank3 : { *(.bank3 .bank3.*) } > bank3

    INCLUDE c.ld

    .vectors : { SHORT(sv_frameStart) SHORT(_start) SHORT(irq) } > vectors
}

__stack = 0x2000;

OUTPUT_FORMAT {
    FULL(bank0) FULL(bank1) FULL(bank2) FULL(bank3) FULL(bank4) FULL(bank5) FULL(bank6)
    FULL(fixed) FULL(vectors)
}
