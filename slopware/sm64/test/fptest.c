#define int32 int
#include "fptest.h"
static void hex(unsigned int v, int digits)
{
	while (digits--)
		DEBUG_PORT(0) = "0123456789abcdef"[v >> (4 * digits) & 15];
}
int main(void)
{
	for (int n = 0; ; n++)
		for (int k = 0; k < NOPS; k++)
		{
			unsigned int h = 0;
			for (int i = 0; i < 256; i++)
			{
				float a = pick(rnd() >> 5, 1.0f), b = pick(rnd() >> 5, a);
				unsigned int r = op(k, a, b);
#ifdef SHOW
				fu x, y; x.f = a; y.f = b;
				if (n * NOPS + k == SHOW) { hex(x.u, 8); DEBUG_PORT(0) = 32; hex(y.u, 8); DEBUG_PORT(0) = 32; hex(r, 8); DEBUG_PORT(0) = 10; }
#endif
				h = (h << 5 | h >> 27) ^ r;
			}
			hex(n * NOPS + k, 4); DEBUG_PORT(0) = ' '; hex(h, 8); DEBUG_PORT(0) = '\n';
		}
}
