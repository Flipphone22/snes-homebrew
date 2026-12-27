// The SA-1's start and the few things C cannot say.
.section .text.__mos_native_reset,"ax",@progbits
.globl __mos_native_reset
__mos_native_reset:
  sei
  clc
  xce
  rep #48
  cld
  ldx #2047             // the hardware stack: the end of I-RAM
  txs
  lda #mos_ptr32_lo16(0)
  tcd
  sep #32
  lda #3                // $00:6000-7FFF is $40:6000-7FFF: the compiler counts on it
  sta >0x002225
  lda #128
  sta >0x002227         // write to BW-RAM
  lda #255
  sta >0x00222A         // and I-RAM
  lda #128
  sta >0x002230         // DMA from ROM to I-RAM: segs.S
  lda #0
  sta >0x002250         // multiply
  sta >0x00220A         // no interrupts
  lda #64
  pha
  plb
  rep #32
  lda #mos_ptr32_lo16(32768)
  sta __rc0             // the software stack: the end of the window
  lda #mos_ptr32_lo16(0)
  sta __rc30
  jmp >__mos_native_start

.section .text.__mos_native_fatal,"ax",@progbits
.globl __mos_native_fatal
__mos_native_fatal:
  sei
.Lhalt:
  stp
  bra .Lhalt

.section .text.__mos_native_start,"0x20000006",@progbits
.globl __mos_native_start
__mos_native_start:
  jsl __mos_native_zero_globals_table_v1
  jsl __mos_native_initialize_memory
  jsl main
.globl __mos_native_exit
__mos_native_exit:
  stp
  bra __mos_native_exit

// void I_Fatal(const char*): the compiler must not see that it stays here
.section .text.I_Fatal,"0x20000006",@progbits
.globl I_Fatal
I_Fatal:
  jsl fatal_report
  stp
  bra I_Fatal

// What the linker fragments want acknowledged
.globl __mos_native_zero_globals_v1, __mos_native_copy_globals_v1, __mos_native_dbr7e_abi_v1
.globl __mos_native_dma7_abi_v1, __mos_native_sram_usable
.set __mos_native_zero_globals_v1, 1
.set __mos_native_copy_globals_v1, 1
.set __mos_native_dbr7e_abi_v1, 1
.set __mos_native_dma7_abi_v1, 1

.section .mos.dbr.bss.sram_usable,"aw",@nobits
__mos_native_sram_usable:
  .zero 2
.section .native_sram_backup.seed,"aw",@nobits
.globl __mos_native_sram_backup_seed
__mos_native_sram_backup_seed:
