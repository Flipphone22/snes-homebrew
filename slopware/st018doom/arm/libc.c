// What GCC and the engine call; built with -fno-tree-loop-distribute-patterns.
#include <stddef.h>
#include <stdint.h>

void* memcpy(void* restrict dst, const void* restrict src, size_t n)
{
	uint8_t* d = dst;
	const uint8_t* s = src;
	if (!(((uintptr_t)d | (uintptr_t)s) & 3))
		for (; n >= 4; n -= 4, d += 4, s += 4)
			*(uint32_t*)d = *(const uint32_t*)s;
	while (n--)
		*d++ = *s++;
	return dst;
}

void* memset(void* dst, int c, size_t n)
{
	uint8_t* d = dst;
	for (; n && ((uintptr_t)d & 3); n--)
		*d++ = c;
	uint32_t w = (uint8_t)c;
	w |= w << 8;
	w |= w << 16;
	for (; n >= 4; n -= 4, d += 4)
		*(uint32_t*)d = w;
	while (n--)
		*d++ = c;
	return dst;
}

int memcmp(const void* a, const void* b, size_t n)
{
	const uint8_t *p = a, *q = b;
	if (!(((uintptr_t)p | (uintptr_t)q) & 3))
		for (; n >= 4 && *(const uint32_t*)p == *(const uint32_t*)q; n -= 4)
			p += 4, q += 4;
	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}

int __clzsi2(uint32_t x)
{
	int n = 0;
	if (!x)
		return 32;
	if (!(x >> 16)) { n += 16; x <<= 16; }
	if (!(x >> 24)) { n += 8;  x <<= 8; }
	if (!(x >> 28)) { n += 4;  x <<= 4; }
	if (!(x >> 30)) { n += 2;  x <<= 2; }
	return n + !(x >> 31);
}

// The quotient only: the engine never takes a 64 bit remainder.
int64_t __aeabi_ldivmod(int64_t n, int64_t d)
{
	uint64_t a = n < 0 ? -(uint64_t)n : (uint64_t)n;
	uint64_t b = d < 0 ? -(uint64_t)d : (uint64_t)d;
	uint64_t q = 0, bit = 1;
	if (!b)
		return 0;
	while (b < a && !(b >> 63))
	{
		b <<= 1;
		bit <<= 1;
	}
	for (; bit; bit >>= 1, b >>= 1)
		if (a >= b)
		{
			a -= b;
			q |= bit;
		}
	return (n ^ d) < 0 ? -(int64_t)q : (int64_t)q;
}
