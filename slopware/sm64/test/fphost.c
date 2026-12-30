#include <stdio.h>
#include <stdlib.h>
#define int32 int
#include "fptest.h"
int main(int c, char** v)
{
	int blocks = atoi(v[1]), show = c > 2 ? atoi(v[2]) : -1;
	for (int n = 0; n < blocks; n++)
		for (int k = 0; k < NOPS; k++)
		{
			unsigned h = 0;
			for (int i = 0; i < 256; i++)
			{
				float a = pick(rnd() >> 5, 1.0f), b = pick(rnd() >> 5, a);
				unsigned r = op(k, a, b);
				h = (h << 5 | h >> 27) ^ r;
				if (n * NOPS + k == show) { fu x, y; x.f = a; y.f = b; printf("%08x %08x %08x\n", x.u, y.u, r); }
			}
			if (show < 0) printf("%d %08x\n", n * NOPS + k, h);
		}
}
