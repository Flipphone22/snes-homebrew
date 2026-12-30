// sqrtf, rounded to nearest: digit by digit in integers
typedef unsigned long u32;
float sqrtf(float f)
{
	union { float f; u32 u; } x = { f };
	if (!(x.u << 1)) return f;
	if (x.u >> 31) { x.u = 0x7fc00000u; return x.f; }
	int e = (int)(x.u >> 23);
	u32 m = x.u & 0x7fffffu, root = 0, rest = 0;
	if (e) m |= 0x800000u;
	else for (e = 1; !(m & 0x800000u); e--) m <<= 1;
	if (!(e & 1)) m <<= 1; // the exponent (e - 127) becomes even
	e = (e + 127) >> 1;
	m <<= 7; // two bits before the point
	for (int i = 0; i < 25; i++)
	{
		rest = rest << 2 | m >> 30;
		m <<= 2;
		u32 t = root << 2 | 1;
		root <<= 1;
		if (rest >= t) rest -= t, root |= 1;
	}
	// 25 bits; never a tie
	root = (root + 1) >> 1;
	x.u = ((u32)(e - 1) << 23) + root;
	return x.f;
}
