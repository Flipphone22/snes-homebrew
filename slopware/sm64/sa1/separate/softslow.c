// The rare cases of softfp.S, in integers: denormals, infinities, results out of range
typedef unsigned long u32;
typedef long s32;

#define SIGN 0x80000000u
#define INF 0x7f800000u
#define QNAN 0xffc00000u // what x86 makes

// m: up to 2^31 with sticky bits, times 2^(e - 127 - 30)
static u32 pack(u32 sign, s32 e, u32 m)
{
	if (!m)
		return sign;
	while (!(m & 0x40000000u))
		m <<= 1, e--;
	if (e >= 255)
		return sign | INF;
	if (e <= 0)
	{
		for (; e < 1; e++)
			m = m >> 1 | (m & 1);
		e = 0; // the hidden bit may come back by rounding
	}
	else
		m &= 0x3fffffffu;
	u32 r = ((u32)e << 23) + (m >> 7), rest = m & 127;
	if (rest > 64 || (rest == 64 && (r & 1)))
		r++;
	return sign | r;
}

static u32 unpack(u32 a, s32* e)
{
	u32 m = a & 0x7fffffu;
	*e = a >> 23 & 255;
	if (*e)
		m |= 0x800000u;
	else
		*e = 1;
	while (m && !(m & 0x800000u))
		m <<= 1, --*e;
	return m;
}

#define ISNAN(a) (((a) & ~SIGN) > INF)
#define ISINF(a) (((a) & ~SIGN) == INF)
#define ISZERO(a) (!((a) & ~SIGN))

u32 slow_mulsf3(u32 a, u32 b)
{
	u32 sign = (a ^ b) & SIGN;
	s32 ea, eb;
	if (ISNAN(a)) return a | 0x400000u;
	if (ISNAN(b)) return b | 0x400000u;
	if (ISINF(a) || ISINF(b))
		return ISZERO(a) || ISZERO(b) ? QNAN : sign | INF;
	u32 ma = unpack(a, &ea), mb = unpack(b, &eb), m = 0;
	if (!ma || !mb)
		return sign;
	for (int i = 0; i < 24; i++, mb >>= 1) // ma * mb >> 23, sticky
	{
		m = m >> 1 | (m & 1);
		if (mb & 1)
			m += ma << 6;
	}
	return pack(sign, ea + eb - 127 + 1, m);
}

u32 slow_divsf3(u32 a, u32 b)
{
	u32 sign = (a ^ b) & SIGN;
	s32 ea, eb;
	if (ISNAN(a)) return a | 0x400000u;
	if (ISNAN(b)) return b | 0x400000u;
	if (ISINF(a)) return ISINF(b) ? QNAN : sign | INF;
	if (ISINF(b)) return sign;
	if (ISZERO(b)) return ISZERO(a) ? QNAN : sign | INF;
	u32 ma = unpack(a, &ea), mb = unpack(b, &eb), m = 0;
	if (!ma)
		return sign;
	for (int i = 0; i < 31; i++)
	{
		m <<= 1;
		if (ma >= mb)
			ma -= mb, m |= 1;
		ma <<= 1;
	}
	return pack(sign, ea - eb + 127, m | (ma != 0));
}

u32 slow_addsf3(u32 a, u32 b)
{
	s32 ea, eb;
	if (ISNAN(a)) return a | 0x400000u;
	if (ISNAN(b)) return b | 0x400000u;
	if (ISINF(a)) return ISINF(b) && a != b ? QNAN : a;
	if (ISINF(b)) return b;
	if ((a & ~SIGN) < (b & ~SIGN))
	{
		u32 t = a;
		a = b;
		b = t;
	}
	if (ISZERO(a))
		return a & b;
	u32 ma = unpack(a, &ea) << 6, mb = unpack(b, &eb) << 6;
	if (!mb)
		return a;
	if (ea - eb > 31)
		mb = 1;
	else
		for (; eb < ea; eb++)
			mb = mb >> 1 | (mb & 1);
	ma = (a ^ b) & SIGN ? ma - mb : ma + mb;
	if (!ma)
		return 0;
	return pack(a & SIGN, ea + 1, ma);
}

s32 slow_fixsfsi(u32 a)
{
	s32 e = (s32)(a >> 23 & 255) - 150;
	u32 m = (a & 0x7fffffu) | 0x800000u;
	if (e >= 8)
		return (s32)SIGN; // as the N64 and x86 have it
	m = e >= 0 ? m << e : m >> -e;
	return a & SIGN ? -(s32)m : (s32)m;
}
