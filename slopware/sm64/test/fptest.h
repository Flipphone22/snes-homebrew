// The same on the SA-1 and on the PC: hashes over the results of the float operations
typedef union { float f; unsigned int32 u; } fu;
static unsigned int32 seed = 0x12345678u;
static unsigned int32 rnd(void)
{
	seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
	return seed;
}
static float pick(int32 kind, float near)
{
	fu r;
	r.u = rnd();
	switch (kind & 7)
	{
		case 0: break;                                                       // anything
		case 1: r.u = (r.u & 0x807fffffu) | (118 + (rnd() & 31)) << 23; break; // the game's range
		case 2: r.f = near; r.u ^= (rnd() & 0x80000003u); break;              // almost the same
		case 3: r.f = near; r.u += (rnd() & 0x03800000u) - 0x01800000u; break; // same digits, other exponent
		case 4: r.u = (r.u & 0x80ff0000u) | (rnd() & 0x3f000000u) | 0x3f000000u >> (rnd() & 1); break; // few digits
		case 5: r.f = (float)(int32)(short)r.u; break;
		case 6: r.u &= 0x80ffffffu >> (rnd() & 7); r.u |= seed & 0x80000000u; break; // tiny, 0
		default: r.u = (r.u & 0x807fffffu) | (100 + (rnd() & 63)) << 23; break;
	}
	if ((r.u & 0x7f800000u) == 0x7f800000u)
		r.u ^= 0x40000000u;
	return r.f;
}
#define NOPS 14
float sqrtf(float);
static unsigned int32 op(int32 k, float a, float b)
{
	fu r;
	switch (k)
	{
		case 0: r.f = a + b; break;
		case 1: r.f = a - b; break;
		case 2: r.f = a * b; break;
		case 3: r.f = a / b; break;
		case 4: return (a < b) + 2 * (a > b) + 4 * (a <= b) + 8 * (a >= b);
		case 5: return (a == b) + 2 * (a != b);
		case 6: return (unsigned int32)(int32)a;
		case 7: { fu t; t.f = a; r.f = (float)(int32)(t.u >> (t.u & 15) << (t.u >> 27)); break; }
		case 9: r.f = a; r.u &= 0x7fffffffu; r.f = sqrtf(r.f); break;
		case 10: case 11: case 12: case 13: { fu t, w; t.f = a; w.f = b; int32 s = w.u >> 27; t.u >>= t.u >> 28; w.u = w.u << 5 >> s | 1;
			return k == 10 ? t.u * w.u : k == 11 ? (int32)t.u / (int32)w.u + 3 * ((int32)t.u % (int32)w.u) : k == 12 ? t.u / w.u + 3 * (t.u % w.u) : (unsigned int32)((int32)(short)t.u * (short)w.u) + t.u % 10 + t.u / 10; }
		default: { fu t; t.f = a; r.f = (float)(unsigned int32)t.u; break; }
	}
	if ((r.u & 0x7fffffffu) > 0x7f800000u)
		r.u = 0x7fc00000u;
	return r.u;
}
