@ ST018 start-up, mailbox bursts and the little of libgcc and libc the engine needs. ARMv3 only.
        .arch   armv3
        .arm
        .section .vectors, "ax"
        .global _start
_start: b       reset
        b       trap                    @ undefined
        b       trap                    @ swi
        b       trap                    @ prefetch abort
        b       trap                    @ data abort
        b       trap
        b       trap                    @ irq
        b       trap                    @ fiq

trap:   mov     r0, #0x40000000
1:      ldrb    r1, [r0, #0x20]
        tst     r1, #1
        bne     1b
        mov     r1, #0x26               @ CMD_TRAP
        strb    r1, [r0]
2:      b       2b

reset:  ldr     sp, =__stack_top
        ldr     r0, =__data_start
        ldr     r1, =__data_end
        ldr     r2, =__data_load
1:      cmp     r0, r1
        ldrcc   r3, [r2], #4
        strcc   r3, [r0], #4
        bcc     1b
        ldr     r1, =__bss_end
        mov     r3, #0
2:      cmp     r0, r1
        strcc   r3, [r0], #4
        bcc     2b
        ldr     r3, =0xA5A5A5A5         @ the stack's high-water mark
3:      cmp     r0, sp
        strcc   r3, [r0], #4
        bcc     3b
        bl      main
4:      b       4b
        .ltorg

        .text
@ void tx_burst(const uint8_t* p, uint32_t n): 16 cycles a byte once the SNES reads
        .global tx_burst
tx_burst:
        mov     ip, #0x40000000
1:      ldrb    r2, [r0], #1
2:      ldrb    r3, [ip, #0x20]
        tst     r3, #1
        bne     2b
        strb    r2, [ip]
        subs    r1, r1, #1
        bne     1b
        mov     pc, lr

@ void rx_burst(uint8_t* p, uint32_t n)
        .global rx_burst
rx_burst:
        mov     ip, #0x40000000
1:      ldrb    r3, [ip, #0x20]
        tst     r3, #8
        beq     1b
        ldrb    r2, [ip, #0x10]
        strb    r2, [r0], #1
        subs    r1, r1, #1
        bne     1b
        mov     pc, lr

@ void fetch(uint32_t offset, uint8_t* dst, uint32_t n), n 1 to 36
@ The SNES takes the last two bytes 36 clocks apart and answers with one every 42.
        .macro  send reg
9:      ldrb    r4, [ip, #0x20]
        tst     r4, #1
        bne     9b
        strb    \reg, [ip]
        .endm
        .macro  receive
8:      ldrb    r3, [ip, #0x20]
        tst     r3, #8
        beq     8b
        ldrb    r3, [ip, #0x10]
        .endm
        .global fetch
fetch:  stmfd   sp!, {r4, r5}
        mov     ip, #0x40000000
        add     r3, r2, r2
        add     r3, r3, #0x30           @ CMD_FETCHN
        add     r0, r0, r2
        sub     r0, r0, #36
        mov     r5, r0, asr #16
        add     r5, r5, #0xC1
        send    r3
        mov     r3, r0, lsr #8
        send    r5
        send    r3
        send    r0
        ldmfd   sp!, {r4, r5}
1:      receive
        strb    r3, [r1], #1
        subs    r2, r2, #1
        bne     1b
        mov     pc, lr

@ Division
        .global __aeabi_uidiv, __aeabi_uidivmod, __aeabi_idiv, __aeabi_idivmod
__aeabi_uidiv:
__aeabi_uidivmod:
        mov     r2, #0
        cmp     r1, #0
        beq     3f
        mov     r3, #1
        cmp     r1, r0, lsr #16
        movls   r1, r1, lsl #16
        movls   r3, r3, lsl #16
        cmp     r1, r0, lsr #8
        movls   r1, r1, lsl #8
        movls   r3, r3, lsl #8
        cmp     r1, r0, lsr #4
        movls   r1, r1, lsl #4
        movls   r3, r3, lsl #4
        cmp     r1, r0, lsr #2
        movls   r1, r1, lsl #2
        movls   r3, r3, lsl #2
        cmp     r1, r0, lsr #1
        movls   r1, r1, lsl #1
        movls   r3, r3, lsl #1
2:      cmp     r0, r1
        subcs   r0, r0, r1
        addcs   r2, r2, r3
        mov     r1, r1, lsr #1
        movs    r3, r3, lsr #1
        bne     2b
3:      mov     r1, r0
        mov     r0, r2
        mov     pc, lr

__aeabi_idiv:
__aeabi_idivmod:
        stmfd   sp!, {r4, lr}
        eor     r4, r0, r1
        mov     r4, r4, lsr #1          @ bit 30: quotient's sign
        tst     r0, #0x80000000
        orrne   r4, r4, #0x80000000     @ bit 31: remainder's sign
        biceq   r4, r4, #0x80000000
        rsbne   r0, r0, #0
        cmp     r1, #0
        rsblt   r1, r1, #0
        bl      __aeabi_uidivmod
        tst     r4, #0x40000000
        rsbne   r0, r0, #0
        cmp     r4, #0
        rsblt   r1, r1, #0
        ldmfd   sp!, {r4, pc}
