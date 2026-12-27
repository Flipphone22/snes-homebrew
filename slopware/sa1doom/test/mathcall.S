.section .text.test_div8,"0x20000006",@progbits
.globl test_div8
test_div8:
  jsl __mos_snes_div8_v1
  rtl
