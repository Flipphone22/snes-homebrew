/* Project IRQ vector; reset and fatal handlers remain SDK-owned. */
.section .text.__mos_native_fatal_audio_irq,"ax",@progbits
.globl cs_audio_irq_vector
cs_audio_irq_vector:
  jmp >cs_audio_irq_handler
.section .vectors.cavestory,"a",@progbits
.rept 7
  .short __mos_native_fatal
.endr
  .short cs_audio_irq_vector
.rept 6
  .short __mos_native_fatal
.endr
  .short __mos_native_reset
  .short __mos_native_fatal
