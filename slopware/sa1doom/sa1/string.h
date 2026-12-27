// The compiler's own forms: with 32-bit ints a call to the runtime's memset would not match it.
#pragma once
#include <stddef.h>
#define memcpy  __builtin_memcpy
#define memmove __builtin_memmove
#define memset  __builtin_memset
static inline int memcmp(const void* a, const void* b, size_t n)
{
	const unsigned char* p = a;
	const unsigned char* q = b;
	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}
