.section .text.start,"ax",@progbits
.global _start
_start:
 clrp
 mov x,#$ef
 mov sp,x
 mov $00,#$f0
 mov $01,#$fd
 jmp main
