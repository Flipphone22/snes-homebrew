// Runs instead of the game (build.sh TEST=mathtest): sa1/math.S against genmath.py's vectors
#include <stdint.h>
#include "protocol.h"
#include "m_fixed.h"
#include "vectors.h"
#include <string.h>

uint32_t __mos_snes_mul16x16_v1(uint16_t a, uint16_t b);
extern uint32_t test_div8(uint16_t a, uint16_t b); // the quotient low, the rest high

static void text(const char* s) { while (*s) DEBUG_PORT(0) = *s++; }
static void hex(uint32_t v)
{
	for (int8_t i = 0; i < 8; i++, v <<= 4)
	{
		uint8_t d = (uint8_t)(v >> 24) >> 4;
		DEBUG_PORT(0) = d < 10 ? '0' + d : 'a' - 10 + d;
	}
	DEBUG_PORT(0) = ' ';
}

int16_t sa1_side(int16_t a, int16_t b, int16_t c, int16_t d);

static uint16_t bad;
static void check(const char* name, uint32_t a, uint32_t b, uint32_t got, uint32_t want)
{
	if (got == want || bad++ > 20)
		return;
	text(name); hex(a); hex(b); hex(got); hex(want); text("\n");
}

static uint8_t ram[200], want[200];
static void blocks(void)
{
	const uint8_t* rom = (const uint8_t*)0xC1FFF0; // across a bank's end
	for (uint8_t k = 0; k < 7; k++)
		for (uint8_t n = 0; n < 40; n++)
		{
			for (uint8_t i = 0; i < 200; i++)
				((volatile uint8_t*)ram)[i] = ((volatile uint8_t*)want)[i] = i ^ 0x5a;
			volatile uint8_t vn = n, vk = k;
			if (k == 0) { memcpy(ram + 9, rom, vn); for (uint8_t i = 0; i < n; i++) ((volatile uint8_t*)want)[9 + i] = ((const volatile uint8_t*)rom)[i]; }
			else if (k == 1) { memset(ram + 9, 0x33, vn); for (uint8_t i = 0; i < n; i++) ((volatile uint8_t*)want)[9 + i] = 0x33; }
			else { uint8_t to = 60, from = 48 + vk * 4; memmove(ram + to, ram + from, vn); for (uint8_t i = 0; i < n; i++) ((volatile uint8_t*)want)[to + i] = (from + i) ^ 0x5a; }
			for (uint8_t i = 0; i < 200; i++)
				check("block ", (uint32_t)k << 16 | n, i, ((volatile uint8_t*)ram)[i], ((volatile uint8_t*)want)[i]);
		}
}

int main(void)
{
	blocks();
	for (uint16_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); i++)
	{
		const uint32_t* v = vectors[i];
		volatile uint32_t va = v[0], vb = v[1];
		uint32_t a = va, b = vb;
		uint16_t less = a, more = b;
		if (less > more) { less = b; more = a; }
		if (less < more) check("slope ", less, more, sa1_slope(less, more), v[17]);
		check("frec ", a, b, FixedReciprocal(a), v[16]);
		check("side ", a, b, (uint16_t)sa1_side(a, a >> 16, b, b >> 16), v[15]);
		check("FixedMul ", a, b, FixedMul(a, b), v[2]);
		check("FixedMul3216 ", a, b, FixedMul3216(a, b), v[3]);
		check("mul16 ", a, b, (uint16_t)((uint16_t)a * (uint16_t)b), v[4]);
		check("mul32 ", a, b, a * b, v[5]);
		check("mulu ", a, b, __mos_snes_mul16x16_v1(a, b), v[6]);
		uint8_t d = (uint8_t)b ? (uint8_t)b : 1;
		check("div8 ", a, d, test_div8(a, d), v[7] | v[8] << 16);
		if (a != 0x80000000) check("FixedDiv ", a, b, FixedDiv(a, b), v[14]);
		if (b == 0) b = 1;
		check("udiv ", a, b, a / b, v[9]);
		check("umod ", a, b, a % b, v[10]);
		check("sdiv ", a, b, (int32_t)a / (int32_t)b, v[11]);
		if ((uint16_t)b)
		{
			check("udiv16 ", a, b, (uint16_t)((uint16_t)a / (uint16_t)b), v[12]);
			check("recip ", a, b, FixedReciprocalSmall(b), v[13]);
		}
	}
	text(bad ? "FAILED\n" : "maths: all right\n");
	for (;;)
		DEBUG_PORT(3) = 0;
}

void fatal_report(const char* s) { text(s); }
