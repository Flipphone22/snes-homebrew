/* Program ROM, data ROM (on an 8 bit bus) and RAM of the ST018. */
ENTRY(_start)
MEMORY
{
  PROG (rx)  : ORIGIN = 0x00000000, LENGTH = 128K
  DATA (r)   : ORIGIN = 0xA0000000, LENGTH = 32K
  RAM  (rwx) : ORIGIN = 0xE0000000, LENGTH = 16K
}
SECTIONS
{
  .text : { KEEP(*(.vectors)) *(.text .text.*) *tables.o(.rodata .rodata.*) *libc.o(.rodata*)
            *platform.o(.rodata .rodata.*) *g_game.o(.rodata .rodata.*) . = ALIGN(4); } > PROG
  .rodata : { *(.rodata .rodata.*) . = ALIGN(4); } > DATA
  .data : { __data_start = .; *(.data .data.*) . = ALIGN(4); __data_end = .; } > RAM AT > PROG
  __data_load = LOADADDR(.data);
  .bss : { *(.bss .bss.* COMMON) . = ALIGN(8); __bss_end = .; } > RAM
  __stack_top = ORIGIN(RAM) + LENGTH(RAM);
  /DISCARD/ : { *(.ARM.exidx* .ARM.attributes .comment) }
}
