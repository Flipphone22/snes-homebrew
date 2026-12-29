; Pokemon mini: cartridge header, start-up, the frame interrupt, and the
; helpers that the translated C code (f8ToS1c88.py) calls.
;
; Calling convention, as translated from SDCC's f8 code: the first argument
; is in A (8 bits) or HL (16 bits), the others on the stack above the 3-byte
; return address; results come back in A, HL, or HL (low) and BA (high).
; Y is the callers' frame pointer and must survive; everything else may change.

	.globl _main
	.globl _pokemini_frame
	.globl __t0, __t1, __t2, __tw, __tv
	.globl __call_hl, __sllw_hl_a
	.globl __mulint, __muluschar, __mullong
	.globl __divuint, __moduint, __divsint, __modsint
	.globl __divuchar, __moduchar, __divslong, __divulong, __modslong, __modulong
	.globl __divschar, __divuschar, __divsuchar, __modschar, __moduschar, __modsuchar
	.globl __mulschar, __mulsuchar
	.globl ___memcpy

ZERO_PAGE = 0x19                ; N: [N+nn] reaches 0x1900-0x19FF (see Makefile.pokemini)
STACK_TOP = 0x2000
IRQ_PENDING_1 = 0x2027
SHUT_DOWN = 0x48                ; the BIOS's routine

; ------------------------------------------------------------ header

	.area HEADER
	.ascii "MN"
	JMP start                   ; 0x2102: reset
	.org 0x2108
	RETI                        ; PRC copy complete
	.org 0x210E
	RETI                        ; PRC frame
	.org 0x2114
	RETI                        ; timer 2
	.org 0x211A
	RETI
	.org 0x2120
	JMP frame_interrupt         ; timer 1, 60 times a second
	.org 0x2126
	RETI
	.org 0x212C
	RETI                        ; timer 3
	.org 0x2132
	RETI
	.org 0x2138
	RETI                        ; 32 Hz
	.org 0x213E
	RETI
	.org 0x2144
	RETI
	.org 0x214A
	RETI
	.org 0x2150
	RETI                        ; infrared
	.org 0x2156
	RETI                        ; shock sensor
	.org 0x215C
	CINT #SHUT_DOWN             ; power key: the console stays on unless the game does this
	RETI
	.org 0x2162
	RETI
	.org 0x2168
	RETI
	.org 0x216E
	RETI
	.org 0x2174
	RETI
	.org 0x217A
	RETI
	.org 0x2180
	RETI
	.org 0x2186
	RETI
	.org 0x218C
	RETI
	.org 0x2192
	RETI
	.org 0x2198
	RETI
	.org 0x219E
	RETI                        ; cartridge
	.org 0x21A4
	.ascii "NINTENDO"
	.ascii "MCEL"               ; game code
	; then the title, from pokemini_title.s

; ------------------------------------------------------------ start-up

	.area CODE
start:
	MOV F, #0xC0                ; interrupts off, binary arithmetic
	MOV SP, #STACK_TOP
	MOV N, #ZERO_PAGE
	MOV I, #0
	MOV XI, #0
	MOV YI, #0
	MOV X, #s_DATA              ; zero the variables
	MOV HL, #l_DATA
clear_data:
	CMP HL, #0
	JZ copy_data
	MOV [X], #0
	INC X
	DEC HL
	JMP clear_data
copy_data:                      ; and copy the initialised ones
	MOV X, #s_INITIALIZED
	MOV Y, #s_INITIALIZER
	MOV HL, #l_INITIALIZER
copy_loop:
	CMP HL, #0
	JZ static_init
	MOV [X], [Y]
	INC X
	INC Y
	DEC HL
	JMP copy_loop
static_init:
	CALL __gsinit
	AND F, #0x3F                ; interrupts on; console_init starts the timer
	JMP _main

	.area GSINIT
__gsinit:
	.area GSFINAL
	RET

; ------------------------------------------------------------ frame interrupt

	.area CODE
frame_interrupt:
	PUSH BA
	PUSH HL
	PUSH X
	PUSH Y
	MOV BA, [__t0]              ; the translated code's scratch bytes
	PUSH BA
	MOV BA, [__t2]
	PUSH BA
	MOV BA, [__tw]
	PUSH BA
	MOV BA, [__tv]
	PUSH BA
	MOV A, #0x08                ; acknowledge (timer 1, upper half)
	MOV [IRQ_PENDING_1], A
	CALL _pokemini_frame
	POP BA
	MOV [__tv], BA
	POP BA
	MOV [__tw], BA
	POP BA
	MOV [__t2], BA
	POP BA
	MOV [__t0], BA
	POP Y
	POP X
	POP HL
	POP BA
	RETI

; ------------------------------------------------------------ helpers

__call_hl:
	JMP HL

; memcpy(HL, [SP+3], [SP+5]), returning HL
___memcpy:
	PUSH Y
	MOV X, HL
	MOV Y, [SP+5]
	MOV BA, [SP+7]
memcpy_loop:
	CMP BA, #0
	JZ memcpy_done
	MOV [X], [Y]
	INC X
	INC Y
	DEC BA
	JMP memcpy_loop
memcpy_done:
	POP Y
	RET

; HL <<= A, A kept
__sllw_hl_a:
	PUSH A
	CMP A, #8
	JC sllw_bits
	MOV H, L                    ; a whole byte at once
	MOV L, #0
	SUB A, #8
sllw_bits:
	CMP A, #0
	JZ sllw_done
sllw_loop:
	ADD HL, HL
	DEC A
	JNZ sllw_loop
sllw_done:
	POP A
	CMP HL, #0
	RET

; HL = HL * [SP+3] (16 bits)
__mulint:
	MOV [__tw], HL
	MOV BA, [SP+3]
	MOV [__t0], B               ; high byte of the second
	MOV L, [__tw]
	MUL L, A                    ; low * low
	MOV X, HL
	MOV L, [__tw+1]
	MUL L, A                    ; high * low
	MOV B, L
	MOV A, [__t0]
	MOV L, [__tw]
	MUL L, A                    ; low * high
	MOV A, L
	ADD A, B
	MOV B, A
	MOV HL, X
	MOV A, H
	ADD A, B
	MOV H, A
	RET

; HL = (signed) A * (unsigned) [SP+3]
__muluschar:
	MOV [__t0], A
	MOV BA, [SP+3]
	MOV [__t1], A               ; the unsigned one
	MOV L, A
	MOV A, [__t0]
	MUL L, A
	TST A, #0x80
	JZ muluschar_done
	MOV A, H                    ; A was negative: take 256 * the other off
	SUB A, [__t1]
	MOV H, A
muluschar_done:
	RET

; HL (low), BA (high) = [SP+3] * [SP+7], 32 bits
__mullong:
	MOV X, SP
	MOV A, [X+3]
	MOV L, [X+7]
	MUL L, A                    ; a0 * b0
	MOV [__r0], HL
	MOV A, [X+4]
	MOV L, [X+8]
	MUL L, A                    ; a1 * b1
	MOV [__r2], HL
	MOV A, [X+3]
	MOV L, [X+8]
	MUL L, A                    ; a0 * b1
	CALL add_at_1
	MOV A, [X+4]
	MOV L, [X+7]
	MUL L, A                    ; a1 * b0
	CALL add_at_1
	MOV A, [X+3]
	MOV L, [X+9]
	MUL L, A                    ; a0 * b2
	CALL add_at_2
	MOV A, [X+5]
	MOV L, [X+7]
	MUL L, A                    ; a2 * b0
	CALL add_at_2
	MOV A, [X+3]
	MOV L, [X+10]
	MUL L, A                    ; a0 * b3
	CALL add_at_3
	MOV A, [X+6]
	MOV L, [X+7]
	MUL L, A                    ; a3 * b0
	CALL add_at_3
	MOV A, [X+4]
	MOV L, [X+9]
	MUL L, A                    ; a1 * b2
	CALL add_at_3
	MOV A, [X+5]
	MOV L, [X+8]
	MUL L, A                    ; a2 * b1
	CALL add_at_3
	MOV HL, [__r0]
	MOV BA, [__r2]
	RET
; The PokeMini emulator leaves the incoming carry out of the carry of ADC and
; SBC, so no carry from either is relied on here.
add_at_1:
	MOV BA, [__r1]
	ADD BA, HL
	MOV [__r1], BA
	MOV A, [__r3]
	ADC A, #0
	MOV [__r3], A
	RET
add_at_2:
	MOV BA, [__r2]
	ADD BA, HL
	MOV [__r2], BA
	RET
add_at_3:
	MOV B, L
	MOV A, [__r3]
	ADD A, B
	MOV [__r3], A
	RET

; HL = HL / BA, BA = HL % BA, unsigned
divide16:
	CMP B, #0
	JNZ divide16_long
	CMP A, #0
	JZ divide16_long
	MOV [__t0], L               ; a divisor below 256: two hardware divisions
	MOV L, H
	MOV H, #0
	DIV HL, A                   ; L = the quotient's high byte, H = the remainder
	MOV B, L
	MOV L, [__t0]
	DIV HL, A                   ; L = the quotient's low byte, H = the remainder
	MOV A, H
	MOV H, B
	MOV B, #0
	RET
divide16_long:
	MOV X, BA
	MOV BA, #0
	MOV [__t0], #16
divide16_loop:
	ADD HL, HL
	ROLC A
	ROLC B
	JC divide16_take            ; past 16 bits: certainly larger
	SUB BA, X
	JNC divide16_one
	ADD BA, X
	JMP divide16_next
divide16_take:
	SUB BA, X
divide16_one:
	INC L
divide16_next:
	DEC [__t0]
	JNZ divide16_loop
	RET

__divuint:
	MOV BA, [SP+3]
	CALL divide16
	RET

__moduint:
	MOV BA, [SP+3]
	CALL divide16
	MOV HL, BA
	RET

; Signed: the quotient is negative when the signs differ, the remainder takes
; the sign of the dividend.
signed16:
	MOV BA, [SP+6]              ; the divisor (this is called from the helpers)
	MOV [__t1], #0
	CMP HL, #0
	JP signed16_positive
	MOV [__t1], #3              ; bit 0: negate the quotient, bit 1: the remainder
	MOV X, BA
	MOV BA, #0
	SUB BA, HL
	MOV HL, BA
	MOV BA, X
signed16_positive:
	CMP BA, #0
	JP signed16_divide
	XOR [__t1], #1
	MOV X, HL
	MOV HL, #0
	SUB HL, BA
	MOV BA, HL
	MOV HL, X
signed16_divide:
	CALL divide16
	RET

__divsint:
	CALL signed16
	TST [__t1], #1
	JZ divsint_done
	MOV BA, #0
	SUB BA, HL
	MOV HL, BA
divsint_done:
	RET

__modsint:
	CALL signed16
	MOV HL, BA
	TST [__t1], #2
	JZ modsint_done
	MOV BA, #0
	SUB BA, HL
	MOV HL, BA
modsint_done:
	RET

; HL = A / [SP+3], HL = A % [SP+3]
__divuchar:
	MOV L, A
	MOV H, #0
	MOV BA, [SP+3]
	DIV HL, A
	MOV H, #0
	RET

__moduchar:
	MOV L, A
	MOV H, #0
	MOV BA, [SP+3]
	DIV HL, A
	MOV L, H
	MOV H, #0
	RET

; 32-bit division, rare, so simple: the arguments are copied to __r (the
; dividend, which becomes the quotient) and __d (the divisor); the remainder
; is left in __m. Results come back in HL (low) and BA (high).
load32:                         ; from [SP+6] and [SP+10], as called by the helpers
	MOV HL, [SP+6]
	MOV [__r0], HL
	MOV HL, [SP+8]
	MOV [__r2], HL
	MOV HL, [SP+10]
	MOV [__d0], HL
	MOV HL, [SP+12]
	MOV [__d2], HL
	MOV [__t1], #0
	RET

; Makes both positive; __t1 bit 0: negate the quotient, bit 1: the remainder.
signs32:
	MOV A, [__r3]
	TST A, #0x80
	JZ signs32_dividend
	MOV [__t1], #3
	MOV X, #__r0
	CALL negate32
signs32_dividend:
	MOV A, [__d3]
	TST A, #0x80
	JZ signs32_divisor
	XOR [__t1], #1
	MOV X, #__d0
	CALL negate32
signs32_divisor:
	RET

divide32:
	MOV HL, #0
	MOV [__m0], HL
	MOV [__m2], HL
	MOV [__t0], #32
divide32_loop:
	SHL [__r0]
	ROLC [__r1]
	ROLC [__r2]
	ROLC [__r3]
	ROLC [__m0]
	ROLC [__m1]
	ROLC [__m2]
	ROLC [__m3]
	JC divide32_take            ; past 32 bits: certainly larger
	MOV HL, [__m2]              ; remainder < divisor?
	MOV BA, [__d2]
	CMP HL, BA
	JNZ divide32_compared
	MOV HL, [__m0]
	MOV BA, [__d0]
	CMP HL, BA
divide32_compared:
	JC divide32_next
divide32_take:
	MOV HL, [__m0]
	MOV BA, [__d0]
	SUB HL, BA
	MOV [__m0], HL
	MOV HL, [__m2]
	MOV BA, [__d2]
	SBC HL, BA
	MOV [__m2], HL
	OR [__r0], #1
divide32_next:
	DEC [__t0]
	JNZ divide32_loop
	RET

quotient32:
	TST [__t1], #1
	JZ quotient32_positive
	MOV X, #__r0
	CALL negate32
quotient32_positive:
	MOV HL, [__r0]
	MOV BA, [__r2]
	RET

remainder32:
	TST [__t1], #2
	JZ remainder32_positive
	MOV X, #__m0
	CALL negate32
remainder32_positive:
	MOV HL, [__m0]
	MOV BA, [__m2]
	RET

__divulong:
	CALL load32
	CALL divide32
	JMP quotient32

__modulong:
	CALL load32
	CALL divide32
	JMP remainder32

__divslong:
	CALL load32
	CALL signs32
	CALL divide32
	JMP quotient32

__modslong:
	CALL load32
	CALL signs32
	CALL divide32
	JMP remainder32

; The byte helpers: A and the byte at [SP+3], widened to 16 bits for the
; helpers above; "us" has the first signed and the second unsigned, "su" the
; other way round.
widen_ss:                       ; HL = (signed) A, BA = (signed) [SP+6]
	EX BA, A
	MOV HL, BA
	MOV BA, [SP+6]
	EX BA, A
	RET
widen_us:
	EX BA, A
	MOV HL, BA
	MOV BA, [SP+6]
	MOV B, #0
	RET
widen_su:
	MOV L, A
	MOV H, #0
	MOV BA, [SP+6]
	EX BA, A
	RET

__divschar:
	CALL widen_ss
	JMP char_divide
__divuschar:
	CALL widen_us
	JMP char_divide
__divsuchar:
	CALL widen_su
char_divide:
	PUSH BA
	CALL __divsint
	POP BA
	RET

__modschar:
	CALL widen_ss
	JMP char_modulo
__moduschar:
	CALL widen_us
	JMP char_modulo
__modsuchar:
	CALL widen_su
char_modulo:
	PUSH BA
	CALL __modsint
	POP BA
	RET

__mulschar:
	CALL widen_ss
	JMP char_multiply
__mulsuchar:
	CALL widen_su
char_multiply:
	PUSH BA
	CALL __mulint
	POP BA
	RET

; [X..X+3] = -[X..X+3]
negate32:
	MOV BA, [X]
	MOV HL, #0
	SUB HL, BA
	MOV [X], HL
	INC X
	INC X
	MOV BA, [X]
	MOV HL, #0
	SBC HL, BA
	MOV [X], HL
	RET

; ------------------------------------------------------------ zero page

	.area ZEROPAGE
__t0:	.ds 1
__t1:	.ds 1
__t2:	.ds 1
__t3:	.ds 1
__tw:	.ds 2
__tv:	.ds 2
__r0:	.ds 1
__r1:	.ds 1
__r2:	.ds 1
__r3:	.ds 1
__d0:	.ds 1
__d1:	.ds 1
__d2:	.ds 1
__d3:	.ds 1
__m0:	.ds 1
__m1:	.ds 1
__m2:	.ds 1
__m3:	.ds 1
